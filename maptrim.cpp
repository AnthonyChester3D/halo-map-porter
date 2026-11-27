// Halo Map Porter - trimming a built Xbox map's tag data (maptrim.hpp).
#include <map>
#include <set>
#include "maptrim.hpp"
#include "inflate.hpp"
#include <algorithm>
#include <chrono>
#include <thread>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <functional>
#include <iterator>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace maptrim {
namespace {

struct MlField { int offset, kind, sub; };   // kind: 0 a reference (its path pointer at +4), 1 a block (count +0,
                                             // pointer +4, element struct sub), 2 data (size +0, pointer +12), 3 a pointer
struct MlStruct { unsigned size, first, fields; };
struct MlGroup { unsigned fourcc; int root; };
struct MlMask { unsigned offset, size; };
struct MlHash { unsigned mask_first, masks, id_first, ids; };
#include "map_layouts.inc"

const uint32_t kBase = 0x803A6000u;
const size_t kHeader = 0x800;
const uint32_t kFullTable = 19001, kNodeSize = 20, kTableHeader = 56;

uint32_t get32(const std::string &b, size_t o) {
    if (o + 4 > b.size()) return 0;
    const unsigned char *p = (const unsigned char *)b.data() + o;
    return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
}
uint16_t get16(const std::string &b, size_t o) {
    if (o + 2 > b.size()) return 0;
    const unsigned char *p = (const unsigned char *)b.data() + o;
    return (uint16_t)(p[0] | p[1] << 8);
}
void put32(std::string &b, size_t o, uint32_t v) {
    for (int k = 0; k < 4; k++) b[o + (size_t)k] = (char)(v >> (8 * k));
}
void put16(std::string &b, size_t o, uint16_t v) {
    b[o] = (char)v;
    b[o + 1] = (char)(v >> 8);
}

// Memory the map is loaded into: the tag data, or one structure BSP (each is loaded at its own time, so their
// addresses overlap: one is walked at a time).
struct Space {
    uint32_t addr = 0, size = 0;
    size_t file = 0;
    bool has(uint32_t v) const { return v >= addr && v - addr < size; }
};
struct Slot { size_t pos; uint32_t value; bool bsp; };   // a pointer: where it is in the file, what it holds, whose it is
struct Span { uint32_t start, bytes; size_t slot; bool block; };   // a block or data a BSP's pointer names: where, how big, the pointer
struct Stray { size_t slot; uint32_t value, bytes; size_t bsp; std::string path; };   // a BSP's pointer that misses its BSP

// Every pointer in the tag data and the BSPs.
struct Walk {
    const std::string &d;
    Space tags, bsp;
    bool in_bsp = false;
    std::vector<Slot> slots;
    std::vector<Space> bsps;
    std::unordered_set<uint64_t> seen;
    std::string problem;
    size_t bsp_index = 0;
    std::vector<std::string> trail;            // where the walk is (for saying where a problem is)
    std::vector<std::vector<Span>> spans;      // each BSP's blocks and data
    std::vector<Stray> strays;                 // BSPs' pointers to blocks outside their BSP
    std::unordered_set<uint32_t> tag_starts;   // where the tag data's blocks and data start
    std::unordered_map<uint32_t, int> tag_blocks;   // (and each block's element struct)
    bool problem_in_bsp = false;

    std::string where(const char *field) const {
        std::string w;
        for (auto &t : trail) w += (w.empty() ? "" : ".") + t;
        return *field ? w + (w.empty() ? "" : ".") + field : w;
    }

    explicit Walk(const std::string &data) : d(data) {
        tags.addr = kBase;
        tags.file = get32(d, 0x10);
        tags.size = get32(d, 0x14);
        if (tags.file < kHeader || tags.file + tags.size > d.size()) { problem = "the tag data isn't in the file"; return; }
        walk();
    }
    bool has(uint32_t v) const { return tags.has(v) || (in_bsp && bsp.has(v)); }
    size_t pos(uint32_t v) const { return tags.has(v) ? tags.file + (v - tags.addr) : bsp.file + (v - bsp.addr); }
    uint32_t slot(size_t p) {
        const uint32_t v = get32(d, p);
        if (has(v)) slots.push_back({p, v, in_bsp});
        return v;
    }
    // A table of `n` 12-byte entries, each with a pointer at +4 (the Xbox's vertex and index buffers).
    void table(uint32_t a, uint32_t n) {
        if (!n || !has(a)) return;
        if (!has(a + n * 12 - 1)) { problem = "a vertex table runs past its memory"; return; }
        for (uint32_t i = 0; i < n; i++) slot(pos(a) + i * 12 + 4);
    }
    void walk_struct(uint32_t addr, int s) {
        if (!problem.empty()) return;
        const MlStruct &st = kMlStructs[s];
        if (!has(addr) || !has(addr + st.size - 1)) {
            char t[96];
            snprintf(t, sizeof t, "a struct (%s) at 0x%08X isn't in its memory%s: ", kMlStructNames[s], addr, in_bsp ? " (a BSP's)" : "");
            problem = t + where("");
            return;
        }
        if (!seen.insert((uint64_t)addr << 12 | (uint64_t)s).second) return;
        const size_t p0 = pos(addr);
        for (unsigned i = 0; i < st.fields; i++) {
            const MlField &f = kMlFields[st.first + i];
            const size_t p = p0 + (size_t)f.offset;
            const char *name = kMlFieldNames[st.first + i];
            if (f.kind == 0) slot(p + 4);
            else if (f.kind == 1) {
                const uint32_t n = get32(d, p), v = get32(d, p + 4);
                if (!n) continue;
                const MlStruct &e = kMlStructs[f.sub];
                const uint64_t bytes = (uint64_t)n * e.size;
                if (in_bsp && !has(v) && bytes < 0x1000000) {   // (a BSP's that misses it: put right after the walk)
                    strays.push_back({p + 4, v, (uint32_t)bytes, bsp_index, where(name) + " (" + std::to_string(n) + ")"});
                    continue;
                }
                if (!has(v) || bytes > (uint64_t)(tags.has(v) ? tags.addr + tags.size : bsp.addr + bsp.size) - v) {
                    problem = "a block isn't in its memory: " + where(name);
                    return;
                }
                slots.push_back({p + 4, v, in_bsp});
                if (!in_bsp) { tag_starts.insert(v); tag_blocks[v] = f.sub; }
                else if (bsp.has(v)) spans[bsp_index].push_back({v, (uint32_t)bytes, p + 4, true});
                for (uint32_t k = 0; k < n && problem.empty(); k++) {
                    trail.push_back(std::string(name) + "[" + std::to_string(k) + "]");
                    walk_struct(v + k * e.size, f.sub);
                    trail.pop_back();
                }
            } else if (f.kind == 2) {
                const uint32_t n = get32(d, p), v = get32(d, p + 12);
                if (!n) continue;
                if (in_bsp && !has(v) && n < 0x1000000) {
                    strays.push_back({p + 12, v, n, bsp_index, where(name)});
                    continue;
                }
                slot(p + 12);
                if (!in_bsp) tag_starts.insert(v);
                else if (bsp.has(v)) spans[bsp_index].push_back({v, n, p + 12, false});
            } else slot(p);
        }
    }
    void walk() {
        const size_t to = tags.file;
        const uint32_t tag_array = get32(d, to), count = get32(d, to + 12), parts = get32(d, to + 16);
        for (size_t o : {0, 0x14, 0x1C}) slot(to + o);
        table(get32(d, to + 0x14), parts);   // (each model part's vertices, then indices)
        table(get32(d, to + 0x1C), parts);
        if (!has(tag_array) || !has(tag_array + count * 0x20 - 1)) { problem = "the tag index isn't in the tag data"; return; }
        const size_t ia = pos(tag_array);
        for (uint32_t k = 0; k < count && problem.empty(); k++) {
            const size_t e = ia + (size_t)k * 0x20;
            const uint32_t group = get32(d, e), data = get32(d, e + 0x14);
            slot(e + 0x10);
            slot(e + 0x14);
            if (!has(data)) continue;   // (a BSP's: it's walked below; or a tag that's elsewhere)
            const MlGroup *g = std::find_if(std::begin(kMlGroups), std::end(kMlGroups), [&](const MlGroup &x) { return x.fourcc == group; });
            if (g == std::end(kMlGroups)) { problem = "a tag of a group the app doesn't know"; return; }
            walk_struct(data, g->root);
        }
        if (!problem.empty()) return;
        const size_t sd = scenario();
        if (!sd) { problem = "the map has no scenario"; return; }
        const uint32_t n = get32(d, sd + kMlScenarioBsps), a = get32(d, sd + kMlScenarioBsps + 4);
        for (uint32_t i = 0; n && has(a) && i < n; i++) {
            const size_t e = pos(a) + (size_t)i * 32;
            Space s;
            s.file = get32(d, e);
            s.size = get32(d, e + 4);
            s.addr = get32(d, e + 8);
            if (!s.size) continue;
            if (s.file < kHeader || s.file + s.size > tags.file) { problem = "a BSP isn't before the tag data"; return; }
            if (std::none_of(bsps.begin(), bsps.end(), [&](const Space &b) { return b.file == s.file; })) bsps.push_back(s);
        }
        spans.assign(bsps.size(), {});
        for (size_t i = 0; i < bsps.size(); i++) {
            const Space &b = bsps[i];
            bsp = b;
            bsp_index = i;
            in_bsp = true;
            seen.clear();
            trail = {"structure BSP " + std::to_string(i)};
            walk_struct(b.addr, kMlBspHeader);
            table(get32(d, b.file + 8), get32(d, b.file + 4));     // (each lightmap material's rendered vertices,
            table(get32(d, b.file + 16), get32(d, b.file + 12));   // then its lightmap vertices)
            walk_struct(get32(d, b.file), kMlBsp);
            if (!problem.empty()) { problem_in_bsp = true; return; }
        }
        in_bsp = false;
    }
    size_t scenario() const {   // where the scenario tag's struct is (0: nowhere)
        const uint32_t index = get32(d, tags.file), k = get32(d, tags.file + 4) & 0xFFFF;
        if (!tags.has(index) || k >= get32(d, tags.file + 12)) return 0;
        const uint32_t a = get32(d, tags.file + (index - kBase) + (size_t)k * 0x20 + 0x14);
        return tags.has(a) && tags.has(a + kMlScenarioBsps + 11) ? tags.file + (a - kBase) : 0;
    }
};

// Invader's --optimize (-O) stores identical blocks once, but some of the structs its own code makes (an object's
// predicted resources, a model's markers and their instances, a BSP cluster's predicted resources) never say whose
// memory they're in, so they count as BSP 0's: one of BSP 0's blocks can be stored once with one of those in the tag
// data, or a BSP's cluster predicted resources with another BSP's, and the BSP then points at it as if it were its own:
// its own address plus where the block is in the tag data (or the other BSP). The game follows that past the BSP
// (CANYON CE+ and CRASH SITE: BSP 0's cluster 0's portals, 5 MB past its end, at a model's marker instances in the tag
// data). Each such pointer is found: one outside its BSP, or inside it but starting part way into another of its blocks
// (as none of Invader's own do); where it should point is the block at the same distance into the tag data (or another
// BSP) that starts there (one place only: two, and it isn't known which); and that block is copied into the BSP's unused
// end (the zeros it's padded to 8 KB with) and pointed at, or with no room there, if it's the tag data's, pointed at
// where it is (the tag data's loaded whenever a BSP is).
struct Source { bool found = false; size_t file = 0; uint32_t addr = 0; int places = 0; };
static Source source_of(const Walk &w, size_t bsp, uint32_t value, uint32_t bytes) {
    Source r;
    const uint32_t off = value - w.bsps[bsp].addr;
    const uint32_t t = kBase + off;
    if (bytes && w.tags.has(t) && w.tags.has(t + bytes - 1) && w.tag_starts.count(t)) {
        r.places++;
        r.found = true, r.file = w.tags.file + off, r.addr = t;
    }
    for (size_t j = 0; j < w.bsps.size(); j++) {
        const Space &o = w.bsps[j];
        if (j == bsp || !bytes || off >= o.size || bytes > o.size - off) continue;
        const uint32_t a = o.addr + off;
        if (std::any_of(w.spans[j].begin(), w.spans[j].end(), [&](const Span &s) { return s.block && s.start == a; })) {
            r.places++;
            r.found = true, r.file = o.file + off, r.addr = 0;   // (not loaded with this BSP: it can only be copied)
        }
    }
    return r;
}
static std::vector<Stray> find_strays(const Walk &w) {
    std::vector<Stray> strays = w.strays;
    for (size_t i = 0; i < w.bsps.size(); i++) {
        std::vector<Span> sp;
        for (const Span &s : w.spans[i]) if (s.block) sp.push_back(s);
        std::sort(sp.begin(), sp.end(), [](const Span &a, const Span &b) { return a.start != b.start ? a.start < b.start : a.bytes > b.bytes; });
        uint32_t from = 0, to = 0;   // (the block reaching furthest yet)
        for (const Span &s : sp) {
            if (s.start > from && s.start < to) {
                if (source_of(w, i, s.start, s.bytes).places == 1)
                    strays.push_back({s.slot, s.start, s.bytes, i, "(a block in the BSP part way into another)"});
                continue;
            }
            if ((uint64_t)s.start + s.bytes > to) { from = s.start; to = s.start + s.bytes; }
        }
    }
    return strays;
}
static bool repair_bsps(std::string &d, const Walk &w, int &fixed, std::string &err, uint64_t tag_space) {
    const std::vector<Stray> strays = find_strays(w);
    uint32_t tags_size = w.tags.size, largest = 0;   // (the tag data as copies are added to its end, and the largest BSP)
    for (const Space &b : w.bsps) largest = std::max(largest, b.size);
    std::vector<uint32_t> top(w.bsps.size()), used(w.bsps.size());
    for (size_t i = 0; i < w.bsps.size(); i++) {
        const Space &b = w.bsps[i];
        top[i] = b.addr + b.size;
        uint32_t u = b.addr + kMlStructs[kMlBspHeader].size;
        for (const Span &s : w.spans[i]) u = std::max(u, s.start + s.bytes);
        for (size_t t : {4, 12}) {   // (the vertex and index tables)
            const uint32_t n = get32(d, b.file + t), a = get32(d, b.file + t + 4);
            if (n && b.has(a)) u = std::max(u, a + n * 12);
        }
        used[i] = u;
    }
    for (const Stray &s : strays) {
        const Space &b = w.bsps[s.bsp];
        const Source src = source_of(w, s.bsp, s.value, s.bytes);
        char t[240];
        if (src.places != 1) {
            snprintf(t, sizeof t, "a pointer in structure BSP %zu (0x%08X-0x%08X) to %u bytes at 0x%08X, %s: ", s.bsp, b.addr, b.addr + b.size,
                     s.bytes, s.value, src.places ? "where two blocks could be the one it means" : "and no block where it could mean");
            err = t + s.path;
            return false;
        }
        const uint32_t at = (top[s.bsp] - s.bytes) & ~3u;
        bool room = at >= used[s.bsp] && at < top[s.bsp];
        for (uint32_t k = at; room && k < top[s.bsp]; k++) room = d[b.file + (k - b.addr)] == 0;
        if (room) {
            const std::string block = d.substr(src.file, s.bytes);
            d.replace(b.file + (at - b.addr), s.bytes, block);
            put32(d, s.slot, at);
            top[s.bsp] = at;
        } else if (src.addr) put32(d, s.slot, src.addr);
        else {
            // (another BSP's block, and no room left in this one: a copy at the end of the tag data, which is loaded
            // whenever a BSP is, when the tag memory has room for it beside the largest BSP)
            const uint32_t pad = (16 - tags_size % 16) % 16;
            if ((uint64_t)tags_size + pad + s.bytes + largest > tag_space) {
                snprintf(t, sizeof t, "a pointer in structure BSP %zu to another BSP's block (%u bytes), with no room in it or the tag memory for a copy: ",
                         s.bsp, s.bytes);
                err = t + s.path;
                return false;
            }
            const std::string block = d.substr(src.file, s.bytes);
            d.insert(w.tags.file + tags_size, std::string(pad, '\0') + block);
            put32(d, s.slot, kBase + tags_size + pad);
            tags_size += pad + s.bytes;
            put32(d, 0x14, tags_size);
            put32(d, 8, (uint32_t)d.size());
        }
        fixed++;
    }
    return true;
}

bool read_file(const fs::path &p, std::string &s) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    s.assign((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return true;
}

}   // namespace

// The calls of Halo 1 Unlimited's MCC functions in a script node table (the nodes from `nodes`, `count` of them; the
// table's strings at `strings`): (begin (print "<name>") <arguments, each in a call of the Xbox's own that gives it its type>
// <a stand-in of what it returns>) as Invader compiles it, made <name>'s call: its index (the begin's and its
// function name's), its name, and the arguments' nodes linked to it in their types (each node's value cast to that as
// it's read); the marker, the calls that wrapped the arguments and the stand-in left unlinked. `failed`: ones whose
// nodes weren't as expected (left as they were).
static int h1u_calls(std::string &d, size_t nodes, uint32_t count, size_t strings, uint32_t strings_size, int &failed, int &repaired) {
    struct Fn { const char *name; uint16_t index; std::vector<int> params; int ret; };
    // (the parameters' types: 5 boolean, 6 real, 7 short, 8 long, 10 script, 12 cutscene flag, 14 cutscene title, 23 object list,
    // 37 object)
    static const Fn fns[] = {
        {"bit_test", 422, {8, 7}, 5}, {"bit_toggle", 423, {8, 7, 5}, 8}, {"bitwise_flags_toggle", 424, {8, 8, 5}, 8},
        {"bitwise_and", 425, {8, 8}, 8}, {"bitwise_or", 426, {8, 8}, 8}, {"bitwise_xor", 427, {8, 8}, 8},
        {"bitwise_left_shift", 428, {8, 7}, 8}, {"bitwise_right_shift", 429, {8, 7}, 8},
        {"objects_distance_to_object", 430, {23, 37}, 6}, {"objects_distance_to_flag", 431, {23, 12}, 6},
        {"objects_distance_to_position", 432, {23, 6, 6, 6}, 6}, {"list_count_not_dead", 433, {23}, 7}, {"local_players", 434, {}, 23},
        {"players_on_multiplayer_team", 435, {7}, 23}, {"game_is_authoritative", 436, {}, 5}, {"physics_set_gravity", 437, {6}, 4},
        {"physics_get_gravity", 438, {}, 6}, {"physics_constants_reset", 439, {}, 4}, {"script_started", 440, {10}, 5},
        {"script_finished", 441, {10}, 5},
        // (v1.167: a number in a cutscene title's "%d", and the campaign's own counts of each player's)
        {"cinematic_set_title_number", 442, {14, 7}, 4}, {"player_kills", 443, {7}, 7}, {"player_deaths", 444, {7}, 7},
        {"player_headshots", 445, {7}, 7},
    };
    // (the call each type's argument is wrapped in, its function index on the Xbox, and which of its arguments it is)
    auto wrapper = [](int type, uint16_t &fn, int &pos) {
        switch (type) {
        case 8: fn = 61; pos = 0; return true;    // numeric_countdown_timer_set (long, boolean)
        case 7: fn = 62; pos = 0; return true;    // numeric_countdown_timer_get (short)
        case 5: fn = 27; pos = 0; return true;    // not (boolean)
        case 6: fn = 7; pos = 0; return true;     // + (real)
        case 23: fn = 46; pos = 0; return true;   // list_count (object list)
        case 37: fn = 23; pos = 0; return true;   // unit (object)
        case 12: fn = 52; pos = 1; return true;   // objects_can_see_flag (object list, cutscene flag, real)
        case 10: fn = 19; pos = 1; return true;   // sleep (short, script)
        case 14: fn = 299; pos = 0; return true;  // cinematic_set_title (cutscene title)
        }
        return false;
    };
    auto at = [&](uint32_t id) -> size_t {   // (a node's place, from its id; 0 for none)
        if (id == 0xFFFFFFFFu) return 0;
        const uint32_t i = id & 0xFFFF;
        return i < count ? nodes + (size_t)i * kNodeSize : 0;
    };
    auto id_of = [&](size_t p) { return (uint32_t)get16(d, p) << 16 | (uint32_t)((p - nodes) / kNodeSize); };
    auto str = [&](uint32_t off) -> std::string {
        if (off >= strings_size) return "";
        const char *c = d.data() + strings + off;
        return std::string(c, strnlen(c, strings_size - off));
    };
    int made = 0;
    failed = 0;
    for (uint32_t i = 0; i < count; i++) {
        const size_t b = nodes + (size_t)i * kNodeSize;
        const uint16_t flags = get16(d, b + 6);
        if (flags & 3 || get16(d, b + 2) != 0 || get16(d, b) == 0) continue;   // (a begin's call: not a value, not a script's)
        const size_t name = at(get32(d, b + 16));
        if (!name) continue;
        // (its first: (print "<name>"), a call of print (28) whose argument is the name as a string)
        const size_t marker = at(get32(d, name + 8));
        if (!marker || get16(d, marker + 6) & 1 || get16(d, marker + 2) != 28) continue;
        const size_t pname = at(get32(d, marker + 16)), text = pname ? at(get32(d, pname + 8)) : 0;
        if (!text || (get16(d, text + 6) & 5) != 1 || get16(d, text + 4) != 9) continue;   // (a string's value)
        const std::string fn_name = str(get32(d, text + 12));
        const Fn *f = nullptr;
        for (auto &x : fns) if (fn_name == x.name) f = &x;
        if (!f) continue;
        // (each argument: the wrapping call's argument at its place)
        std::vector<size_t> args, from;   // (each argument, and the node whose next it was)
        size_t cur = at(get32(d, marker + 8));
        bool ok = true;
        for (int type : f->params) {
            uint16_t wfn = 0;
            int pos = 0;
            if (!cur || !wrapper(type, wfn, pos) || get16(d, cur + 6) & 1 || get16(d, cur + 2) != wfn) { ok = false; break; }
            const size_t wname = at(get32(d, cur + 16));
            size_t a = wname ? at(get32(d, wname + 8)) : 0, before = wname;
            for (int k = 0; k < pos && a; k++) before = a, a = at(get32(d, a + 8));
            if (!a) { ok = false; break; }
            args.push_back(a);
            from.push_back(before);
            cur = at(get32(d, cur + 8));
        }
        if (!ok) { failed++; continue; }
        // The call: its index and name; its arguments linked after its name, each of its parameter's type. (A value of
        // no type, as Invader leaves a begin whose type it can't tell: what the function gives, which casts to nothing)
        if (get16(d, b + 4) == 3) put16(d, b + 4, (uint16_t)f->ret);
        put16(d, b + 2, f->index);
        put16(d, name + 2, f->index);
        put32(d, name + 12, get32(d, text + 12));
        // (each argument's old link cut first: a node may be linked to once, as Halo 1 Unlimited checks)
        for (size_t k = 0; k < args.size(); k++) put32(d, from[k] + 8, 0xFFFFFFFFu);
        put32(d, name + 8, args.empty() ? 0xFFFFFFFFu : id_of(args[0]));
        for (size_t k = 0; k < args.size(); k++) {
            put16(d, args[k] + 4, (uint16_t)f->params[k]);
            put32(d, args[k] + 8, k + 1 < args.size() ? id_of(args[k + 1]) : 0xFFFFFFFFu);
        }
        made++;
    }
    // The calls that only gave one its type ((+ <call>), (and <call>), (numeric_countdown_timer_get <call>), with it as
    // their only argument): that call in their place (their node: its index and name; their type and place kept).
    for (uint32_t i = 0; made && i < count; i++) {
        const size_t w = nodes + (size_t)i * kNodeSize;
        const uint16_t wi = get16(d, w + 2);
        if (get16(d, w + 6) & 3 || get16(d, w) == 0 || (wi != 7 && wi != 5 && wi != 62)) continue;
        const size_t wname = at(get32(d, w + 16));
        const size_t c = wname ? at(get32(d, wname + 8)) : 0;
        if (!c || get16(d, c + 6) & 3 || get16(d, c + 2) < 422 || get16(d, c + 2) > 445 || get32(d, c + 8) != 0xFFFFFFFFu) continue;
        put16(d, w + 2, get16(d, c + 2));
        put32(d, w + 16, get32(d, c + 16));
        put32(d, wname + 8, 0xFFFFFFFFu);   // (the call's node let go of: its name is the wrapper's now)
        put16(d, c, 0);
    }
    // A map an earlier maptrim made the calls in (Boxfight's first builds): each argument was left the next of the
    // call that wrapped it too, a node linked twice, which Halo 1 Unlimited takes for damaged scripts (none run). Those
    // links cut, as they're made now.
    repaired = 0;
    for (uint32_t i = 0; i < count; i++) {
        const size_t c = nodes + (size_t)i * kNodeSize;
        const uint16_t fi = get16(d, c + 2);
        if (get16(d, c + 6) & 1 || get16(d, c) == 0 || fi < 422 || fi > 445) continue;
        const size_t name = at(get32(d, c + 16));
        if (!name || get16(d, name + 2) != fi) continue;
        size_t prev = name;
        for (size_t a = at(get32(d, name + 8)), steps = 0; a && steps < 16; prev = a, a = at(get32(d, a + 8)), steps++) {
            const uint32_t ai = (uint32_t)((a - nodes) / kNodeSize);
            for (uint32_t j = 0; j < count; j++) {
                const size_t n = nodes + (size_t)j * kNodeSize;
                if (n == prev || !get16(d, n) || get32(d, n + 8) == 0xFFFFFFFFu || (get32(d, n + 8) & 0xFFFF) != ai) continue;
                put32(d, n + 8, 0xFFFFFFFFu);
                repaired++;
            }
        }
    }
    return made;
}

// A built map's file, unpacked (`packed`: it was compressed).
static bool read_map(const fs::path &map, std::string &d, bool &packed, std::string &error) {
    std::string raw;
    if (!read_file(map, raw) || raw.size() < kHeader || raw.compare(0, 4, "daeh") != 0 || raw.compare(0x7FC, 4, "toof") != 0) {
        error = "couldn't read the map";
        return false;
    }
    const uint32_t length = get32(raw, 8);
    packed = raw.size() < length;
    if (packed) {
        d = raw.substr(0, kHeader);
        std::string body;
        if (!inflate::zlib((const uint8_t *)raw.data() + kHeader, raw.size() - kHeader, body, length - kHeader) ||
            body.size() != length - kHeader) {
            error = "couldn't unpack the map";
            return false;
        }
        d += body;
    } else d = std::move(raw);
    return true;
}

Result trim_scripts(const fs::path &map, uint64_t tag_space, uint32_t spare, bool trim) {
    Result r;
    std::string d;
    bool packed = false;
    if (!read_map(map, d, packed, r.error)) return r;

    // A BSP's pointers that miss it (Invader's --optimize: repair_bsps) put right first; one that can't be fails the map.
    {
        Walk w0(d);
        if (!w0.problem.empty()) {
            r.error = w0.problem;
            if (w0.problem_in_bsp) r.bsp_error = w0.problem;
            return r;
        }
        std::string err;
        if (!repair_bsps(d, w0, r.bsp_fixed, err, tag_space ? tag_space : kXboxTagSpace)) { r.error = r.bsp_error = err; return r; }
    }
    Walk w(d);
    if (!w.problem.empty()) {
        r.error = w.problem;
        if (w.problem_in_bsp || r.bsp_fixed) r.bsp_error = "after its BSPs were put right, " + w.problem;
        return r;
    }
    if (!find_strays(w).empty()) { r.error = r.bsp_error = "a BSP's block still misses it after it was put right: " + find_strays(w)[0].path; return r; }
    const Space tags = w.tags;
    // The BSPs' new addresses: at the top of the Xbox's tag space instead of the one Invader was told.
    const uint32_t lift = tag_space > kXboxTagSpace ? (uint32_t)(tag_space - kXboxTagSpace) : 0;
    for (const Space &b : w.bsps) {
        if (lift && b.addr != kBase + tag_space - b.size) { r.error = "a BSP isn't at the top of the tag space"; return r; }
        r.largest_bsp = std::max(r.largest_bsp, b.size);
    }

    // The table: a data array (its name, then maximum +32, element size +34, ..., in use +44 to +48), then the nodes.
    const size_t sd = w.scenario();
    const uint32_t size = get32(d, sd + kMlScenarioSyntax), table = get32(d, sd + kMlScenarioSyntax + 12);
    const size_t h = tags.has(table) ? w.pos(table) : 0;
    if (!h || size < kTableHeader || !tags.has(table + size - 1) || d.compare(h, 11, "script node") != 0) {
        r.error = "the scenario has no script node table";
        return r;
    }
    const uint32_t max = get16(d, h + 32);
    r.nodes = std::max({get16(d, h + 44), get16(d, h + 46), get16(d, h + 48)});
    // Halo 1 Unlimited's MCC functions, written as (begin "<name>" <wrapped arguments> <stand-in>) for Invader: each
    // made the function's own call (h1u_calls), before the table's trimmed and the map checked.
    {
        const uint32_t ssize = get32(d, sd + kMlScenarioSyntax + 20), sptr = get32(d, sd + kMlScenarioSyntax + 32);
        const size_t sp = ssize && tags.has(sptr) && tags.has(sptr + ssize - 1) ? w.pos(sptr) : 0;
        if (sp) r.h1u_calls = h1u_calls(d, h + kTableHeader, std::min<uint32_t>(r.nodes, max), sp, ssize, r.h1u_failed, r.h1u_repaired);
    }
    r.kept = std::min(kFullTable, r.nodes + spare);
    while ((kFullTable - r.kept) % 8) r.kept++;   // (moves what's after it by a multiple of 32 bytes: it stays aligned)
    uint32_t cut = 0;
    if (trim && max == kFullTable && get16(d, h + 34) == kNodeSize && size == kTableHeader + kNodeSize * kFullTable)
        cut = kNodeSize * (kFullTable - r.kept);
    const uint32_t cut1 = table + size, cut0 = cut1 - cut;   // (the nodes taken out: [cut0, cut1))
    for (size_t i = w.pos(cut0); cut && i < w.pos(cut0) + cut; i++)
        if (d[i]) { r.error = "the script node table's unused nodes aren't empty"; return r; }

    // (a table kept whole that an earlier maptrim gave a smaller maximum (Boxfight's first builds): its own again,
    // as the game checks it against the size)
    const bool max_back = !cut && max != kFullTable && get16(d, h + 34) == kNodeSize && size == kTableHeader + kNodeSize * kFullTable;
    if (!cut && !lift && !r.h1u_calls && !r.h1u_repaired && !max_back && !r.bsp_fixed) {
        r.ok = true;
        r.tag_data = tags.size;
        return r;
    }
    // What's checked afterwards: the tag data and the BSPs as they were.
    std::string before = d.substr(tags.file, tags.size);
    std::vector<std::string> bsp_before;
    for (const Space &b : w.bsps) bsp_before.push_back(lift ? d.substr(b.file, b.size) : std::string());

    auto moved = [&](const Slot &s) -> uint32_t {
        if (tags.has(s.value)) {
            if (s.value >= cut0 && s.value < cut1) return 0;   // (into what's taken out: not expected)
            return s.value >= cut1 ? s.value - cut : s.value;
        }
        return s.value - lift;   // (in its BSP)
    };
    // (the scenario's BSP block, read before its pointer moves)
    const uint32_t bsp_entries = get32(d, sd + kMlScenarioBsps), bsp_block = get32(d, sd + kMlScenarioBsps + 4);
    std::vector<Slot> want;   // every pointer as it should be once the tag data is cut: where it is then, what it holds
    for (const Slot &s : w.slots) {
        const uint32_t v = moved(s);
        if (!v) { r.error = "a pointer into the unused script nodes"; return r; }
        put32(d, s.pos, v);
        const bool after = s.pos >= tags.file && s.pos >= w.pos(cut1);
        want.push_back({after ? s.pos - cut : s.pos, v, s.bsp});
    }
    // The scenario's BSPs' addresses (in its block, entries a BSP is used by)
    if (lift) {
        for (uint32_t i = 0; i < bsp_entries; i++) {
            const size_t e = w.pos(bsp_block) + (size_t)i * 32;
            if (get32(d, e + 4)) put32(d, e + 8, get32(d, e + 8) - lift);
        }
    }
    r.tag_data = tags.size - cut;
    if (lift && r.tag_data + (uint64_t)r.largest_bsp > kXboxTagSpace) {
        r.error = "it doesn't fit the Xbox's tag memory even trimmed";
        return r;
    }
    put32(d, sd + kMlScenarioSyntax, size - cut);
    if (cut) put16(d, h + 32, (uint16_t)r.kept);   // (a table kept whole keeps its maximum: the game checks it against the size)
    else if (max_back) put16(d, h + 32, (uint16_t)kFullTable);
    d.erase(w.pos(cut0), cut);
    put32(d, 0x14, tags.size - cut);
    const size_t end = tags.file + tags.size - cut;
    d.resize(end + (2048 - end % 2048) % 2048, '\0');   // (the file is in whole sectors)
    put32(d, 8, (uint32_t)d.size());
    r.saved = cut;

    // Check: walked again, every pointer is where it should be and holds what it should, and every other byte is as it
    // was (but the table's size and maximum, and the BSPs' addresses in the scenario).
    Walk again(d);
    if (!again.problem.empty()) { r.error = "the trimmed map: " + again.problem; return r; }
    auto key = [](const Slot &s) { return std::make_pair(s.pos, s.value); };
    auto sorted = [&](std::vector<Slot> v) {
        std::vector<std::pair<size_t, uint32_t>> k;
        for (auto &s : v) k.push_back(key(s));
        std::sort(k.begin(), k.end());
        k.erase(std::unique(k.begin(), k.end()), k.end());
        return k;
    };
    if (sorted(want) != sorted(again.slots)) { r.error = "the trimmed map's pointers aren't all where they should be"; return r; }
    std::string expect = before;
    expect.erase(cut0 - kBase, cut);
    std::string got = d.substr(tags.file, r.tag_data);
    for (const Slot &s : want)
        if (s.pos >= tags.file) put32(expect, s.pos - tags.file, get32(got, s.pos - tags.file));
    size_t differ = 0;
    for (size_t i = 0; i < expect.size(); i++) differ += expect[i] != got[i];
    const size_t allowed = 6 + (lift ? 4 * (size_t)get32(d, sd + kMlScenarioBsps) : 0);
    if (expect.size() != got.size() || differ > allowed) { r.error = "the trimmed map's tag data isn't the same"; return r; }
    for (size_t i = 0; i < w.bsps.size() && lift; i++) {
        const Space &b = w.bsps[i];
        std::string x = bsp_before[i];
        for (const Slot &s : want)
            if (s.pos >= b.file && s.pos < b.file + b.size) put32(x, s.pos - b.file, get32(d, s.pos));
        if (d.compare(b.file, b.size, x) != 0) { r.error = "a trimmed map's BSP isn't the same"; return r; }
    }

    std::string file = packed ? d.substr(0, kHeader) + inflate::zlib_compress((const uint8_t *)d.data() + kHeader, d.size() - kHeader)
                              : std::move(d);
    const fs::path tmp = map.string() + ".trim";
    {
        std::ofstream o(tmp, std::ios::binary | std::ios::trunc);
        o.write(file.data(), (std::streamsize)file.size());
        if (!o) { r.error = "couldn't write the map"; return r; }
    }
    std::error_code ec;
    for (int tries = 0; tries < 20; tries++) {   // (something reading the new map, a virus scan, holds it a moment)
        fs::rename(tmp, map, ec);
        if (!ec) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    }
    if (ec) {
        r.error = "couldn't replace the map (" + ec.message() + ")";
        fs::remove(tmp, ec);
        return r;
    }
    r.ok = true;
    return r;
}
// tag_memory_report: the bytes of the struct at `a` (in `sp`) and of all it points to there, each block and data once
// (`seen`), by field of the outermost struct (`by`, under `top`'s name when it's given).
namespace {
struct Tally {
    const std::string &d;
    std::unordered_set<uint32_t> seen;
    uint64_t walk(const Space &sp, uint32_t a, int s, std::vector<std::pair<std::string, uint64_t>> *by, const char *top) {
        const MlStruct &st = kMlStructs[s];
        if (!sp.has(a) || !sp.has(a + st.size - 1)) return 0;
        uint64_t sum = 0;
        const size_t p0 = sp.file + (a - sp.addr);
        for (unsigned i = 0; i < st.fields; i++) {
            const MlField &f = kMlFields[st.first + i];
            uint64_t here = 0;
            if (f.kind == 1) {
                const uint32_t n = get32(d, p0 + f.offset), v = get32(d, p0 + f.offset + 4);
                const MlStruct &e = kMlStructs[f.sub];
                if (!n || !sp.has(v) || (uint64_t)n * e.size > (uint64_t)sp.addr + sp.size - v || !seen.insert(v).second) continue;
                here = (uint64_t)n * e.size;
                for (uint32_t k = 0; k < n; k++) here += walk(sp, v + k * e.size, f.sub, nullptr, nullptr);
            } else if (f.kind == 2) {
                const uint32_t n = get32(d, p0 + f.offset), v = get32(d, p0 + f.offset + 12);
                if (n && sp.has(v) && seen.insert(v).second) here = n;
            }
            sum += here;
            if (by && here) {
                const std::string name = top ? top : kMlFieldNames[st.first + i];
                auto it = std::find_if(by->begin(), by->end(), [&](const std::pair<std::string, uint64_t> &x) { return x.first == name; });
                if (it == by->end()) by->push_back({name, here});
                else it->second += here;
            }
        }
        return sum;
    }
};
// What a kind of tag is called in the report.
const char *kind_name(uint32_t g) {
    switch (g) {
        case 0x616E7472u: return "animations";
        case 0x6D6F6465u: case 0x6D6F6432u: return "models";
        case 0x636F6C6Cu: return "collision models";
        case 0x736E6421u: return "sounds";
        case 0x6C736E64u: return "looping sounds";
        case 0x73636E72u: return "the scenario";
        case 0x6269746Du: return "bitmaps (their headers)";
        case 0x65666665u: return "effects";
        case 0x70617274u: return "particles";
        case 0x7063746Cu: return "particle systems";
        case 0x6A707421u: return "damage";
        case 0x70726F6Au: return "projectiles";
        case 0x77656170u: return "weapons";
        case 0x76656869u: return "vehicles";
        case 0x62697064u: return "bipeds";
        case 0x61637472u: case 0x61637476u: return "actors";
        case 0x75646C67u: return "AI dialogue";
        case 0x7363656Eu: return "scenery";
        case 0x6D616368u: case 0x6374726Cu: case 0x6C696669u: return "machines and controls";
        case 0x70687973u: return "physics";
        case 0x666F6E74u: return "fonts";
        case 0x75737472u: case 0x73747223u: case 0x686D7420u: return "text";
        case 0x756E6869u: case 0x77706869u: case 0x67726869u: case 0x68756467u: case 0x68756423u: case 0x6D657472u: return "HUD";
        case 0x736F736Fu: case 0x73656E76u: case 0x73636869u: case 0x73636578u: case 0x73776174u: case 0x73676C61u:
        case 0x736D6574u: case 0x73706C61u: case 0x736F7472u: case 0x73686472u: return "shaders";
        case 0x646F6263u: return "detail objects";
        case 0x6C656E73u: case 0x6C696768u: case 0x6D677332u: case 0x676C7721u: return "lights and flares";
        case 0x636F6E74u: return "contrails";
        case 0x64656361u: return "decals";
        case 0x6D617467u: return "globals";
        case 0x44654C61u: case 0x536F756Cu: return "menus";
        case 0x73627370u: return "level geometry (BSP)";
        default: return nullptr;
    }
}
std::string mb(uint64_t b) {
    char t[32];
    snprintf(t, sizeof t, "%.2f MB", b / 1048576.0);
    return t;
}
// "a 1.20 MB, b 0.80 MB, ..." for the biggest (those under `least` left out), at most `most`.
std::string list(std::vector<std::pair<std::string, uint64_t>> v, size_t most, uint64_t least) {
    std::stable_sort(v.begin(), v.end(), [](const std::pair<std::string, uint64_t> &a, const std::pair<std::string, uint64_t> &b) { return a.second > b.second; });
    std::string r;
    for (size_t i = 0; i < v.size() && i < most && v[i].second >= least; i++) r += (r.empty() ? "" : ", ") + v[i].first + " " + mb(v[i].second);
    return r;
}
}   // namespace

std::string tag_memory_report(const fs::path &map) {
    std::string d, error;
    bool packed = false;
    if (!read_map(map, d, packed, error)) return "";
    Walk w(d);
    if (!w.problem.empty()) return "";
    Tally t{d, {}};
    const size_t to = w.tags.file;
    const uint32_t index = get32(d, to), count = get32(d, to + 12);
    std::vector<std::pair<std::string, uint64_t>> kinds, tags;
    uint64_t walked = 0, paths = 0;
    for (uint32_t k = 0; k < count; k++) {
        const size_t e = w.pos(index) + (size_t)k * 0x20;
        const uint32_t group = get32(d, e), path = get32(d, e + 0x10), data = get32(d, e + 0x14);
        std::string name = w.tags.has(path) ? std::string(d.c_str() + w.pos(path)) : "";
        paths += name.size() + 1;
        if (!w.tags.has(data)) continue;
        const MlGroup *g = std::find_if(std::begin(kMlGroups), std::end(kMlGroups), [&](const MlGroup &x) { return x.fourcc == group; });
        if (g == std::end(kMlGroups) || !t.seen.insert(data).second) continue;
        const uint64_t b = kMlStructs[g->root].size + t.walk(w.tags, data, g->root, nullptr, nullptr);
        walked += b;
        const char *kn = kind_name(group);
        char cc[5] = {(char)(group >> 24), (char)(group >> 16), (char)(group >> 8), (char)group, 0};
        const std::string kind = kn ? kn : cc;
        auto it = std::find_if(kinds.begin(), kinds.end(), [&](const std::pair<std::string, uint64_t> &x) { return x.first == kind; });
        if (it == kinds.end()) kinds.push_back({kind, b});
        else it->second += b;
        tags.push_back({name + " (" + kind + ")", b});
    }
    const uint64_t index_bytes = (uint64_t)count * 0x20 + paths;
    if (w.tags.size > walked + index_bytes) kinds.push_back({"the models' vertices and triangles", w.tags.size - walked - index_bytes});
    kinds.push_back({"tag names and the tag index", index_bytes});
    // the BSPs (each is in memory on its own, the largest decides)
    size_t big = 0;
    for (size_t i = 0; i < w.bsps.size(); i++) if (w.bsps[i].size > w.bsps[big].size) big = i;
    const uint64_t largest = w.bsps.empty() ? 0 : w.bsps[big].size;
    std::string r;
    char head[200];
    snprintf(head, sizeof head, "Where its tag memory goes (%.2f MB: its tag data and its largest level geometry (BSP), each "
                                "loaded with the other):\n", (w.tags.size + largest) / 1048576.0);
    r += head;
    r += "  Tag data " + mb(w.tags.size) + ": " + list(kinds, 12, 20 * 1024) + ".\n";
    r += "  Biggest tags: " + list(tags, 8, 0) + ".\n";
    {
        const size_t sd = w.scenario();
        std::vector<std::pair<std::string, uint64_t>> parts;
        Tally ts{d, {}};
        if (sd) {
            int root = -1;
            for (auto &g : kMlGroups) if (g.fourcc == 0x73636E72u) root = g.root;
            if (root >= 0) ts.walk(w.tags, (uint32_t)(sd - w.tags.file) + w.tags.addr, root, &parts, nullptr);
        }
        for (auto &x : parts)
            if (x.first == "script syntax data") x.first = "the scripts' node table (as built: the app trims it to what they use)";
        if (!parts.empty()) r += "  The scenario's biggest parts: " + list(parts, 6, 10 * 1024) + ".\n";
    }
    if (!w.bsps.empty()) {
        // the scenario's names for its BSPs (each entry: its place in the file, size, address, then its reference)
        std::vector<std::string> names(w.bsps.size());
        if (const size_t sd = w.scenario()) {
            const uint32_t n = get32(d, sd + kMlScenarioBsps), a = get32(d, sd + kMlScenarioBsps + 4);
            for (uint32_t i = 0; n && w.tags.has(a) && i < n; i++) {
                const size_t e = w.pos(a) + (size_t)i * 32;
                const uint32_t file = get32(d, e), path = get32(d, e + 20);
                for (size_t j = 0; j < w.bsps.size(); j++)
                    if (w.bsps[j].file == file && w.tags.has(path)) names[j] = std::string(d.c_str() + w.pos(path));
            }
        }
        std::vector<std::pair<std::string, uint64_t>> blocks;
        Tally tb{d, {}};
        const Space &b = w.bsps[big];
        const uint64_t own = tb.walk(b, get32(d, b.file), kMlBsp, &blocks, nullptr);
        for (auto &x : blocks) {
            if (x.first == "collision bsp") x.first = "collision";
            else if (x.first == "lightmaps") x.first = "lightmaps (their triangles and materials)";
        }
        if (b.size > own) blocks.push_back({"vertices", b.size - own});
        std::string all;
        for (size_t i = 0; i < w.bsps.size() && w.bsps.size() > 1; i++) all += (all.empty() ? " (of its " + std::to_string(w.bsps.size()) + ": " : ", ") + mb(w.bsps[i].size);
        if (!all.empty()) all += ")";
        r += "  Largest BSP" + (names[big].empty() ? std::string() : " " + names[big]) + " " + mb(b.size) + all + ": " + list(blocks, 10, 20 * 1024) + ".\n";
    }
    return r;
}
// ---- A protected map's stock tags, told by what's in them (stock_names).
namespace {
uint64_t hmix(uint64_t h, uint64_t v) {
    h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2);
    h ^= h >> 31;
    h *= 0xBF58476D1CE4E5B9ull;
    return h ^ (h >> 29);
}
uint64_t hbytes(const char *p, size_t n, uint64_t h = 0x84222325CBF29CE4ull) {
    size_t i = 0;
    for (; i + 8 <= n; i += 8) {
        uint64_t v;
        memcpy(&v, p + i, 8);
        h = (h ^ v) * 0x100000001B3ull;
        h ^= h >> 32;
    }
    for (; i < n; i++) h = (h ^ (unsigned char)p[i]) * 0x100000001B3ull;
    return hmix(h, n);
}
int struct_named(const char *name) {
    for (size_t i = 0; i < sizeof(kMlStructNames) / sizeof(kMlStructNames[0]); i++)
        if (!strcmp(kMlStructNames[i], name)) return (int)i;
    return -1;
}
bool scrambled(const std::string &p) {
    bool bad = p.empty();
    for (unsigned char c : p) bad = bad || c < 32 || strchr("<>:\"|?*", c) != nullptr;
    return bad;
}
std::string group_text(uint32_t g) {
    std::string s(4, ' ');
    for (int k = 0; k < 4; k++) s[(size_t)k] = (char)(g >> (24 - 8 * k));
    return s;
}

// A Custom Edition map: its tag data (whole), the rest read where it's needed.
struct CeMap {
    struct Tag { uint32_t group = 0, id = 0, data = 0; bool external = false; std::string path; };
    std::ifstream file;
    uint64_t size = 0;
    std::string d;
    uint32_t base = 0;
    uint64_t model_data = 0, vertex_size = 0, tag_data_offset = 0;
    std::vector<Tag> tags;
    std::unordered_map<uint32_t, int> by_id;
    bool open(const fs::path &p) {
        file.open(p, std::ios::binary);
        std::error_code ec;
        size = fs::file_size(p, ec);
        std::string h(kHeader, '\0');
        if (!file || ec || !file.read(&h[0], kHeader) || h.compare(0, 4, "daeh") != 0 || get32(h, 4) != 609) return false;
        const uint32_t o = get32(h, 0x10), n = get32(h, 0x14);
        if ((uint64_t)o + n > size || n < 0x28) return false;
        d.assign(n, '\0');
        file.seekg(o);
        if (!file.read(&d[0], n)) return false;
        tag_data_offset = o;
        const uint32_t arr = get32(d, 0), scenario = get32(d, 4), count = get32(d, 12);
        base = arr - 0x28;
        model_data = get32(d, 20);
        vertex_size = get32(d, 28);
        if (arr - base + (uint64_t)count * 32 > d.size()) return false;
        for (uint32_t i = 0; i < count; i++) {
            const size_t e = (size_t)(arr - base) + 32 * (size_t)i;
            Tag t;
            t.group = get32(d, e);
            t.id = get32(d, e + 12);
            t.data = get32(d, e + 20);
            t.external = get32(d, e + 24) != 0;
            if (t.id == scenario) t.group = 0x73636E72u;   // (a protected map's can be scrambled)
            const uint32_t np = get32(d, e + 16);
            if (np >= base && np - base < d.size()) t.path = std::string(d.c_str() + (np - base));
            by_id[t.id] = (int)i;
            tags.push_back(std::move(t));
        }
        return true;
    }
    const char *at(uint32_t a, uint64_t n) const {
        return a >= base && (uint64_t)(a - base) + n <= d.size() ? d.data() + (a - base) : nullptr;
    }
    int index(uint32_t id) const {
        auto it = by_id.find(id);
        return it == by_id.end() ? -1 : it->second;
    }
};
// A Custom Edition resource map (bitmaps.map, sounds.map): its entries, read when they're asked for. Its stock maps'
// bitmaps are all in the bitmaps.map (each tag's data an entry, "<path>", its pixels another, "<path>__pixels"; the
// tag's data pointers from the entry's start, its pixels' offsets in the file), and their sounds' pitch ranges in the
// sounds.map (an entry by the sound's path: its struct, then its pitch ranges, their pointers from those).
struct Resource {
    std::ifstream f;
    uint64_t size = 0;
    struct Entry { uint32_t size, offset; };
    std::vector<Entry> entries;
    std::unordered_map<std::string, int> by_name;
    bool open(const fs::path &p) {
        if (p.empty()) return false;
        f.open(p, std::ios::binary);
        std::error_code ec;
        size = fs::file_size(p, ec);
        std::string h(16, '\0');
        if (!f || ec || !f.read(&h[0], 16)) return size = 0, false;
        const uint32_t paths = get32(h, 4), table = get32(h, 8), count = get32(h, 12);
        if (paths > size || table > size || (uint64_t)table + (uint64_t)count * 12 > size || table < paths) return size = 0, false;
        std::string t((size_t)count * 12, '\0'), names(table - paths, '\0');
        f.seekg(table);
        if (!f.read(&t[0], (std::streamsize)t.size())) return size = 0, false;
        f.seekg(paths);
        if (!f.read(&names[0], (std::streamsize)names.size())) return size = 0, false;
        for (uint32_t k = 0; k < count; k++) {
            const uint32_t n = get32(t, 12 * (size_t)k);
            entries.push_back({get32(t, 12 * (size_t)k + 4), get32(t, 12 * (size_t)k + 8)});
            if (n < names.size()) by_name.emplace(std::string(names.c_str() + n), (int)k);
        }
        return true;
    }
    bool read(int k, std::string &out) {
        if (k < 0 || (size_t)k >= entries.size() || (uint64_t)entries[k].offset + entries[k].size > size) return false;
        out.assign(entries[k].size, '\0');
        f.clear();
        f.seekg(entries[k].offset);
        return (bool)f.read(&out[0], (std::streamsize)out.size());
    }
};
uint64_t hash_range(std::ifstream &f, uint64_t size, uint64_t off, uint64_t n) {
    if (off > size || n > size - off || n > (256u << 20)) return hmix(0xBADull, n);
    std::string b((size_t)n, '\0');
    f.clear();
    f.seekg((std::streamoff)off);
    if (!f.read(&b[0], (std::streamsize)n)) return hmix(0xBADull, n);
    return hbytes(b.data(), b.size());
}

// Each tag's own hash (its bytes but those a build can make differ, its textures' pixels, its models' vertices) and
// the tags it names, in order.
struct Prep {
    std::vector<uint64_t> own;
    std::vector<std::vector<int>> refs;
    std::vector<bool> walked;
};
struct Hasher {
    CeMap &m;
    Resource *bitmaps, *sounds;
    // ((offset * 4 + where, size) -> hash): the map's own pixels (0) and samples (3); the bitmaps.map's (1) and
    // sounds.map's (2), for every map
    std::map<std::pair<uint64_t, uint64_t>, uint64_t> &pixels;
    std::map<std::pair<uint64_t, uint64_t>, uint64_t> &shared;
    int bitmap_data, model_part, permutation;
    size_t samples;   // (a sound permutation's samples: data field)
    uint64_t content(int where, uint64_t off, uint64_t n) {
        auto &cache = where == 1 || where == 2 ? shared : pixels;
        const auto key = std::make_pair(off * 4 + (uint64_t)where, n);
        auto it = cache.find(key);
        if (it != cache.end()) return it->second;
        Resource *r = where == 1 ? bitmaps : where == 2 ? sounds : nullptr;
        const uint64_t h = where == 0 || where == 3 ? hash_range(m.file, m.size, off, n)
                         : r ? hash_range(r->f, r->size, off, n) : hmix(0xE7ull, n);
        return cache.emplace(key, h).first->second;
    }
    const std::string *view = nullptr;   // a tag's data read from a resource map: there, from `view_base`
    uint32_t view_base = 0;
    const char *at(uint32_t a, uint64_t n) const {
        if (!view) return m.at(a, n);
        const uint32_t o = a - view_base;
        return (uint64_t)o + n <= view->size() ? view->data() + o : nullptr;
    }
    uint64_t walk(int s, uint32_t a, std::vector<int> &refs, int depth) {
        const MlStruct &st = kMlStructs[s];
        const char *p = at(a, st.size);
        if (!p || depth > 32) return 0xBADull;
        std::string b(p, st.size);
        std::vector<uint64_t> kids;
        if (s == bitmap_data) {
            const bool ext = get16(b, 14) & 0x100;
            kids.push_back(content(ext ? 1 : 0, get32(b, 24), get32(b, 28)));
            b[15] = (char)(b[15] & ~1);   // (the "external" flag)
        } else if (s == model_part) {
            const uint64_t tris = get32(b, 72), verts = get32(b, 88), to = get32(b, 76), vo = get32(b, 100);
            kids.push_back(hash_range(m.file, m.size, m.model_data + vo, verts * 68));
            kids.push_back(hash_range(m.file, m.size, m.model_data + m.vertex_size + to, (tris + 2) * 2));
        }
        const MlHash &hs = kMlHash[s];
        auto masked = [&](size_t o) {
            for (unsigned k = 0; k < hs.masks; k++) {
                const MlMask &mk = kMlHashMasks[hs.mask_first + k];
                if (o >= mk.offset && o < mk.offset + mk.size) return true;
            }
            return false;
        };
        for (unsigned i = 0; i < st.fields; i++) {
            const MlField &f = kMlFields[st.first + i];
            const size_t o = (size_t)f.offset;
            if (masked(o)) continue;   // (one worked out as the map's built: an object's predicted resources)
            if (f.kind == 0) {
                refs.push_back(m.index(get32(b, o + 12)));
                memset(&b[o + 4], 0, 12);
            } else if (f.kind == 1) {
                const uint32_t n = get32(b, o), v = get32(b, o + 4);
                memset(&b[o + 4], 0, 8);
                const unsigned es = kMlStructs[f.sub].size;
                if (!n) continue;
                if (n > (1u << 20) || !at(v, (uint64_t)n * es)) { kids.push_back(0xBADull); continue; }
                for (uint32_t k = 0; k < n; k++) kids.push_back(walk(f.sub, v + k * es, refs, depth + 1));
            } else if (f.kind == 2) {
                const uint32_t n = get32(b, o), flags = get32(b, o + 4), file = get32(b, o + 8), v = get32(b, o + 12);
                memset(&b[o + 4], 0, 16);
                const char *q = !(flags & 1) && n && v ? at(v, n) : nullptr;
                if (s == permutation && o == samples && n)   // (in the sounds.map, or in the map where its offset says)
                    kids.push_back(content(flags & 1 ? 2 : 3, file, n));
                else kids.push_back(q ? hbytes(q, n) : hmix(0xDA7Aull, n));
            } else {
                memset(&b[o], 0, 4);
            }
        }
        for (unsigned k = 0; k < hs.masks; k++) {
            const MlMask &mk = kMlHashMasks[hs.mask_first + k];
            if (mk.offset < b.size()) memset(&b[mk.offset], 0, std::min<size_t>(mk.size, b.size() - mk.offset));
        }
        for (unsigned k = 0; k < hs.ids; k++) {
            const size_t o = kMlHashIds[hs.id_first + k];
            refs.push_back(m.index(get32(b, o)));
            memset(&b[o], 0, 4);
        }
        uint64_t h = hbytes(b.data(), b.size(), (uint64_t)s * 0x9E3779B97F4A7C15ull);
        for (uint64_t k : kids) h = hmix(h, k);
        return h;
    }
};
Prep prep(CeMap &m, Resource *bitmaps, Resource *sounds, std::map<std::pair<uint64_t, uint64_t>, uint64_t> &shared) {
    static const int bd = struct_named("BitmapData"), mp = struct_named("ModelGeometryPart"), sp = struct_named("SoundPermutation");
    static const size_t samples = [] {
        if (sp >= 0)
            for (unsigned k = 0; k < kMlStructs[sp].fields; k++)
                if (!strcmp(kMlFieldNames[kMlStructs[sp].first + k], "samples")) return (size_t)kMlFields[kMlStructs[sp].first + k].offset;
        return (size_t)-1;
    }();
    std::map<std::pair<uint64_t, uint64_t>, uint64_t> pixels;
    Hasher hs{m, bitmaps, sounds, pixels, shared, bd, mp, sp, samples};
    Prep p;
    const size_t n = m.tags.size();
    p.own.resize(n);
    p.refs.resize(n);
    p.walked.assign(n, false);
    std::string entry;
    for (size_t i = 0; i < n; i++) {
        const auto &t = m.tags[i];
        int root = -1;
        for (auto &g : kMlGroups)
            if (g.fourcc == t.group) root = g.root;
        // (a scenario and its BSPs: a level's own, never stock)
        if (root < 0 || t.group == 0x73636E72u || t.group == 0x73627370u) root = -1;
        uint32_t at = t.data;
        hs.view = nullptr;
        if (root >= 0 && t.external) {
            // (a bitmap in the bitmaps.map, by its index there; a sound's pitch ranges in the sounds.map, by its path)
            const unsigned size = kMlStructs[root].size;
            if (t.group == 0x6269746Du && bitmaps && bitmaps->read((int)t.data, entry) && entry.size() >= size) {
                hs.view = &entry, hs.view_base = 0, at = 0;
            } else if (t.group == 0x736E6421u && sounds && m.at(t.data, size)) {
                auto it = sounds->by_name.find(t.path);
                std::string e;
                if (it != sounds->by_name.end() && sounds->read(it->second, e) && e.size() >= size) {
                    // (the sounds.map's copy of its struct, which the map's leaves partly unfilled; its references
                    // the map's, which name the map's tags)
                    entry = e;
                    const char *own = m.at(t.data, size);
                    for (unsigned k = 0; k < kMlStructs[root].fields; k++) {
                        const MlField &f = kMlFields[kMlStructs[root].first + k];
                        if (f.kind == 0) memcpy(&entry[(size_t)f.offset], own + f.offset, 16);
                        if (f.kind == 1) put32(entry, (size_t)f.offset + 4, 0);   // (its pitch ranges: right after it)
                    }
                    hs.view = &entry, hs.view_base = 0u - size, at = 0u - size;
                }
            }
            if (!hs.view) root = -1;
        }
        if (root >= 0 && hs.at(at, kMlStructs[root].size)) {
            p.own[i] = hmix(t.group, hs.walk(root, at, p.refs[i], 0));
            p.walked[i] = true;
        } else {
            // (a tag that isn't walked, one in the loc.map: by its name, or nothing like any other when it has none)
            p.own[i] = scrambled(t.path) ? hmix(0x5C2A3B1Eull, i) : hbytes(t.path.data(), t.path.size(), t.group);
        }
    }
    hs.view = nullptr;
    return p;
}
// Ten steps of the tags each tag names (a tag the same as another all the way down, as far as that reaches).
std::vector<uint64_t> rounds(const Prep &p) {
    std::vector<uint64_t> h = p.own, next(h.size());
    for (int r = 0; r < 10; r++) {
        for (size_t i = 0; i < h.size(); i++) {
            if (!p.walked[i]) { next[i] = h[i]; continue; }
            uint64_t x = p.own[i];
            for (int j : p.refs[i]) x = hmix(x, j < 0 ? 0x4E4F4E45ull : h[(size_t)j]);
            next[i] = x;
        }
        h.swap(next);
    }
    return h;
}
std::string lower_text(std::string s) {
    for (auto &c : s) c = (char)tolower((unsigned char)c);
    return s;
}
}   // namespace

StockNames stock_names(const fs::path &map, const std::vector<uint32_t> &renamed, const std::vector<fs::path> &stock_maps,
                       const fs::path &bitmaps_map, const fs::path &sounds_map, const fs::path &cache, const std::string &key,
                       const std::vector<std::pair<uint32_t, uint32_t>> &groups) {
    StockNames found;
    if (renamed.empty() || stock_maps.empty()) return found;
    Resource bm, sn;
    Resource *bmp = bm.open(bitmaps_map) ? &bm : nullptr, *snp = sn.open(sounds_map) ? &sn : nullptr;
    std::map<std::pair<uint64_t, uint64_t>, uint64_t> shared;   // (the bitmaps.map's pixels: hashed once)
    // The stock tags: each one's hash and name ("weap:weapons\pistol\pistol"), and the names of the tags it names.
    std::unordered_map<uint64_t, std::vector<std::string>> index;
    std::unordered_map<std::string, std::vector<std::string>> named;
    const std::string want = "HaloMapPorter stock tags 7\t" + std::to_string(hbytes(key.data(), key.size()));
    {
        std::ifstream f(cache, std::ios::binary);
        std::string line;
        if (f && std::getline(f, line) && line == want) {
            while (std::getline(f, line)) {
                std::vector<std::string> v;
                size_t a = 0;
                for (size_t b; (b = line.find('\t', a)) != std::string::npos; a = b + 1) v.push_back(line.substr(a, b - a));
                v.push_back(line.substr(a));
                if (v.size() == 3 && v[0] == "H") index[std::strtoull(v[1].c_str(), nullptr, 16)].push_back(v[2]);
                else if (v.size() >= 2 && v[0] == "R") named[v[1]].assign(v.begin() + 2, v.end());
            }
        }
    }
    if (index.empty()) {
        for (auto &sm : stock_maps) {
            CeMap s;
            if (!s.open(sm)) continue;
            Prep p = prep(s, bmp, snp, shared);
            const auto h = rounds(p);
            auto name = [&](int j) { return j < 0 ? std::string("-") : group_text(s.tags[(size_t)j].group) + ":" + s.tags[(size_t)j].path; };
            for (size_t i = 0; i < s.tags.size(); i++) {
                if (!p.walked[i]) continue;
                const std::string n = name((int)i);
                auto &v = index[h[i]];
                if (std::find(v.begin(), v.end(), n) == v.end()) v.push_back(n);
                if (!named.count(n)) {
                    auto &r = named[n];
                    for (int j : p.refs[i]) r.push_back(name(j));
                }
            }
        }
        if (index.empty()) return found;
        std::error_code ec;
        fs::create_directories(cache.parent_path(), ec);
        std::ofstream f(cache, std::ios::binary | std::ios::trunc);
        f << want << "\n";
        char hex[24];
        for (auto &[h, v] : index)
            for (auto &n : v) {
                snprintf(hex, sizeof hex, "%016llx", (unsigned long long)h);
                f << "H\t" << hex << "\t" << n << "\n";
            }
        for (auto &[n, r] : named) {
            f << "R\t" << n;
            for (auto &x : r) f << "\t" << x;
            f << "\n";
        }
    }
    // The map's.
    CeMap m;
    if (!m.open(map)) return found;
    for (auto &[i, g] : groups)
        if (i < m.tags.size()) m.tags[i].group = g;
    Prep p = prep(m, bmp, snp, shared);
    const auto h = rounds(p);
    std::set<std::string> kept;   // (paths it has as they were: never given to another tag)
    std::vector<bool> is_renamed(m.tags.size(), false);
    for (uint32_t i : renamed)
        if (i < m.tags.size()) is_renamed[i] = true;
    for (size_t i = 0; i < m.tags.size(); i++)
        if (!is_renamed[i]) kept.insert(lower_text(group_text(m.tags[i].group) + ":" + m.tags[i].path));
    std::map<uint32_t, std::vector<std::string>> cand;
    for (uint32_t i : renamed) {
        if (i >= m.tags.size() || !p.walked[i]) continue;
        auto it = index.find(h[i]);
        if (it == index.end()) continue;
        std::vector<std::string> c;
        for (auto &n : it->second)
            if (n.compare(0, 4, group_text(m.tags[i].group)) == 0 && !kept.count(lower_text(n))) c.push_back(n);
        std::sort(c.begin(), c.end());
        if (!c.empty()) cand[i] = c;
    }
    std::map<uint32_t, std::string> asg;
    std::set<std::string> used;
    auto give = [&](uint32_t i, const std::string &n) {
        if (asg.count(i) || used.count(lower_text(n))) return false;
        asg[i] = n;
        used.insert(lower_text(n));
        return true;
    };
    for (auto &[i, c] : cand)
        if (c.size() == 1) give(i, c[0]);
    // (stock tags alike all the way down, the pistol's and the needler's "ready" effects: the name the stock tag that
    // names it gives it there, from a tag named or found)
    for (int pass = 0; pass < 10; pass++) {
        bool more = false;
        for (size_t i = 0; i < m.tags.size(); i++) {
            if (!p.walked[i]) continue;
            const std::string self = asg.count((uint32_t)i) ? asg[(uint32_t)i]
                                   : is_renamed[i] ? std::string() : group_text(m.tags[i].group) + ":" + m.tags[i].path;
            auto it = named.find(self);
            if (self.empty() || it == named.end() || it->second.size() != p.refs[i].size()) continue;
            for (size_t k = 0; k < p.refs[i].size(); k++) {
                const int j = p.refs[i][k];
                if (j < 0 || asg.count((uint32_t)j) || !cand.count((uint32_t)j)) continue;
                const auto &c = cand[(uint32_t)j];
                if (std::find(c.begin(), c.end(), it->second[k]) != c.end() && give((uint32_t)j, it->second[k])) more = true;
            }
        }
        if (!more) break;
    }
    for (auto &[i, c] : cand)
        for (auto &n : c)
            if (give(i, n)) break;
    for (auto &[i, n] : asg) found.names.push_back({i, n.substr(5)});
    // Tags the same as another of the map's (a protected map's copies of its own stock tags, kept by name in the
    // resource maps, under scrambled names: Canyon's 939 sounds): one kept by its name, or one given back its name, or
    // the first, stands for them all, and what names the others names it.
    std::map<std::pair<uint32_t, uint64_t>, std::vector<uint32_t>> alike;
    for (size_t i = 0; i < m.tags.size(); i++)
        if (p.walked[i]) alike[{m.tags[i].group, h[i]}].push_back((uint32_t)i);
    std::unordered_map<uint32_t, uint32_t> to;   // (tag ID -> the ID of the tag that stands for it)
    for (auto &[k, v] : alike) {
        if (v.size() < 2) continue;
        uint32_t rep = v[0];
        int best = 0;
        for (uint32_t i : v) {
            const int rank = !is_renamed[i] ? 2 : asg.count(i) ? 1 : 0;
            if (rank > best) best = rank, rep = i;
        }
        for (uint32_t i : v)
            if (i != rep && is_renamed[i] && !asg.count(i)) {
                found.same.push_back({i, rep});
                to[m.tags[i].id] = m.tags[rep].id;
            }
    }
    if (to.empty()) return found;
    // (every reference and tag ID in the map's tag data that names one of those: where it is in the file)
    const uint64_t tdo = m.tag_data_offset;
    std::set<uint64_t> done;
    std::function<void(int, uint32_t, int)> visit = [&](int s, uint32_t a, int depth) {
        const MlStruct &st = kMlStructs[s];
        if (depth > 32 || !m.at(a, st.size)) return;
        const size_t o0 = (size_t)(a - m.base);
        auto put = [&](size_t o) {
            auto it = to.find(get32(m.d, o));
            if (it != to.end() && done.insert(tdo + o).second) found.writes.push_back({tdo + o, it->second});
        };
        for (unsigned i = 0; i < st.fields; i++) {
            const MlField &f = kMlFields[st.first + i];
            if (f.kind == 0) put(o0 + (size_t)f.offset + 12);
            else if (f.kind == 1) {
                const uint32_t n = get32(m.d, o0 + f.offset), v = get32(m.d, o0 + f.offset + 4);
                const unsigned es = kMlStructs[f.sub].size;
                if (n && n <= (1u << 20) && m.at(v, (uint64_t)n * es))
                    for (uint32_t k = 0; k < n; k++) visit(f.sub, v + k * es, depth + 1);
            }
        }
        const MlHash &hs = kMlHash[s];
        for (unsigned k = 0; k < hs.ids; k++) put(o0 + kMlHashIds[hs.id_first + k]);
    };
    for (auto &t : m.tags) {
        if (t.external) continue;
        for (auto &g : kMlGroups)
            if (g.fourcc == t.group) visit(g.root, t.data, 0);
    }
    return found;
}

std::vector<std::pair<uint32_t, uint32_t>> scrambled_groups(const fs::path &map) {
    std::vector<std::pair<uint32_t, uint32_t>> found;
    CeMap m;
    if (!m.open(map)) return found;
    std::unordered_map<uint32_t, int> root_of;
    for (auto &g : kMlGroups) root_of[g.fourcc] = g.root;
    // (the kinds as the map has them: the scenario's is "scnr" once open, whatever its entry says)
    std::vector<uint32_t> raw(m.tags.size());
    const uint32_t arr = get32(m.d, 0);
    for (size_t i = 0; i < m.tags.size(); i++) raw[i] = get32(m.d, (size_t)(arr - m.base) + 32 * i);
    std::vector<uint32_t> group(m.tags.size());
    std::vector<int> todo;
    size_t unknown = 0;
    for (size_t i = 0; i < m.tags.size(); i++) {
        group[i] = root_of.count(m.tags[i].group) ? m.tags[i].group : 0;
        if (group[i]) todo.push_back((int)i);
        else unknown++;
    }
    // Each reference names its tag's kind: a tag of no kind known gets it, and is walked in turn.
    auto walk_in = [&](const std::string &d, uint32_t base, int sid, uint32_t a) {
        std::vector<std::pair<int, uint32_t>> stack{{sid, a}};
        size_t steps = 0;
        while (!stack.empty() && steps++ < 4000000) {
            auto [s2, a2] = stack.back();
            stack.pop_back();
            const MlStruct &st = kMlStructs[s2];
            const uint32_t o0 = a2 - base;
            if ((uint64_t)o0 + st.size > d.size()) continue;
            for (unsigned k = 0; k < st.fields; k++) {
                const MlField &f = kMlFields[st.first + k];
                const size_t o = (size_t)o0 + f.offset;
                if (f.kind == 0) {
                    const int j = m.index(get32(d, o + 12));
                    const uint32_t g = get32(d, o);
                    if (j >= 0 && !group[(size_t)j] && root_of.count(g)) group[(size_t)j] = g, todo.push_back(j);
                } else if (f.kind == 1) {
                    const uint32_t n = get32(d, o), v = get32(d, o + 4), es = kMlStructs[f.sub].size;
                    if (n && n <= (1u << 20) && (uint64_t)(uint32_t)(v - base) + (uint64_t)n * es <= d.size())
                        for (uint32_t e = 0; e < n; e++) stack.push_back({f.sub, v + e * es});
                }
            }
        }
    };
    const int scnr_root = root_of.count(0x73636E72u) ? root_of[0x73636E72u] : -1, sbsp_root = root_of.count(0x73627370u) ? root_of[0x73627370u] : -1;
    int bsps_field = -1;
    if (scnr_root >= 0)
        for (unsigned k = 0; k < kMlStructs[scnr_root].fields; k++)
            if (!strcmp(kMlFieldNames[kMlStructs[scnr_root].first + k], "structure bsps")) bsps_field = (int)(kMlStructs[scnr_root].first + k);
    while (!todo.empty()) {
        const int i = todo.back();
        todo.pop_back();
        const auto &t = m.tags[(size_t)i];
        const int root = root_of[group[(size_t)i]];
        if (t.external || !m.at(t.data, kMlStructs[root].size)) continue;
        walk_in(m.d, m.base, root, t.data);
        // (a scenario's BSPs: each read where the scenario puts it in the file, walked from its own address)
        if (group[(size_t)i] == 0x73636E72u && bsps_field >= 0 && sbsp_root >= 0) {
            const MlField &f = kMlFields[bsps_field];
            const char *p = m.at(t.data, kMlStructs[root].size);
            const uint32_t n = get32(std::string(p + f.offset, 8), 0), v = get32(std::string(p + f.offset, 8), 4);
            const unsigned es = kMlStructs[f.sub].size;
            for (uint32_t e = 0; e < n && e < 64; e++) {
                const char *q = m.at(v + e * es, es);
                if (!q) break;
                const std::string b(q, es);
                const uint32_t start = get32(b, 0), size = get32(b, 4), address = get32(b, 8);
                if (!size || (uint64_t)start + size > m.size) continue;
                std::string sec(size, '\0');
                m.file.clear();
                m.file.seekg(start);
                if (!m.file.read(&sec[0], size)) continue;
                walk_in(sec, address, sbsp_root, get32(sec, 0));
            }
        }
    }
    for (size_t i = 0; i < m.tags.size(); i++)
        if (group[i] && group[i] != raw[i]) found.push_back({(uint32_t)i, group[i]});
    return found;
}

std::vector<std::pair<std::string, uint32_t>> script_tag_names(const fs::path &map) {
    std::vector<std::pair<std::string, uint32_t>> found;
    CeMap m;
    if (!m.open(map)) return found;
    const int si = m.index(get32(m.d, 4));
    if (si < 0) return found;
    const char *sc = m.at(m.tags[(size_t)si].data, kMlScenarioSyntax + 40);
    if (!sc) return found;
    const std::string h(sc + kMlScenarioSyntax, 40);
    const uint32_t size = get32(h, 0), table = get32(h, 12), ssize = get32(h, 20), sptr = get32(h, 32);
    const char *t = m.at(table, size), *str = m.at(sptr, ssize);
    if (!t || !str || size < kTableHeader) return found;
    const std::string tb(t, size), strs(str, ssize);
    const uint32_t count = std::min<uint32_t>(get16(tb, 32), (size - kTableHeader) / kNodeSize);
    std::map<std::string, std::set<uint32_t>> by;
    for (uint32_t k = 0; k < count; k++) {
        const size_t e = kTableHeader + (size_t)k * kNodeSize;
        const uint16_t type = get16(tb, e + 4);
        const uint32_t so = get32(tb, e + 12), id = get32(tb, e + 16);
        // (sound, effect, damage, looping sound, animation graph, actor variant, damage effect, object definition)
        if (type < 24 || type > 31 || so >= strs.size()) continue;
        const int j = m.index(id);
        if (j < 0) continue;
        std::string name(strs.c_str() + so);
        if (!name.empty()) by[name].insert((uint32_t)j);
    }
    // (a name the scripts give more than one tag, a protector's one name for many: which is which isn't known)
    for (auto &[name, js] : by)
        if (js.size() == 1) found.push_back({name, *js.begin()});
    return found;
}

ResourceCheck check_bitmap_resources(const fs::path &map, const fs::path &bitmaps_map) {
    ResourceCheck r;
    std::string res, d;
    // (the bitmaps.map's names and table only, which end it: its pixels, before them, never read)
    uint32_t paths = 0, table = 0, count = 0;
    uint64_t from = 0;
    {
        std::ifstream f(bitmaps_map, std::ios::binary);
        std::string h(16, '\0');
        std::error_code ec;
        const uint64_t size = fs::file_size(bitmaps_map, ec);
        if (!f || !f.read(&h[0], 16) || ec || get32(h, 0) != 1) return r;
        paths = get32(h, 4), table = get32(h, 8), count = get32(h, 12);
        from = std::min<uint64_t>(paths, table);
        if (from < 16 || from > size || (uint64_t)table + (uint64_t)count * 12 > size) return r;
        res.assign((size_t)(size - from), '\0');
        f.seekg((std::streamoff)from);
        if (!f.read(&res[0], (std::streamsize)res.size())) return r;
    }
    // (the map's header and tag data only, at the same places in `d`: the rest of it left out, zeros)
    {
        std::ifstream f(map, std::ios::binary);
        std::string h(kHeader, '\0');
        if (!f || !f.read(&h[0], kHeader) || h.compare(0, 4, "daeh") != 0) return r;
        const uint32_t o = get32(h, 0x10), n = get32(h, 0x14);
        std::error_code ec;
        const uint64_t size = fs::file_size(map, ec);
        if (ec || (uint64_t)o + n > size || n < 0x28 || o < kHeader) return r;
        d.assign((size_t)o + n, '\0');
        memcpy(&d[0], h.data(), kHeader);
        f.seekg(o);
        if (!f.read(&d[o], n)) return r;
    }
    const uint32_t tdo = get32(d, 0x10), tds = get32(d, 0x14);
    // the bitmaps.map: its names and (offset, size) of each texture
    std::set<std::pair<uint32_t, uint32_t>> have;
    std::map<std::string, std::pair<uint32_t, uint32_t>> named;
    auto lower = [](std::string s) { for (auto &c : s) c = (char)tolower((unsigned char)c); return s; };
    for (uint32_t k = 0; k < count; k++) {
        const size_t e = (size_t)(table - from) + 12 * (size_t)k;
        const uint32_t name = get32(res, e), size = get32(res, e + 4), off = get32(res, e + 8);
        have.insert({off, size});
        if ((uint64_t)paths - from + name < res.size())
            named.emplace(lower(std::string(res.c_str() + (paths - from) + name)), std::make_pair(off, size));
    }
    // the map's bitmap tags (their "bitmap data", 48 bytes each: flags at 14, offset and size at 24, 28)
    const uint32_t arr = get32(d, tdo), base = arr - 0x28, tags = get32(d, tdo + 12);
    auto at = [&](uint32_t a) -> uint64_t { return a >= base && a - base < tds ? (uint64_t)tdo + (a - base) : 0; };
    int root = -1;
    for (auto &g : kMlGroups) if (g.fourcc == 0x6269746Du) root = g.root;
    if (root < 0 || !at(arr) || at(arr) + (uint64_t)tags * 32 > (uint64_t)tdo + tds) return r;
    uint32_t block = 0;
    bool found = false;
    for (unsigned i = 0; i < kMlStructs[root].fields; i++) {
        const MlField &f = kMlFields[kMlStructs[root].first + i];
        if (f.kind == 1 && std::string(kMlFieldNames[kMlStructs[root].first + i]) == "bitmap data") block = f.offset, found = true;
    }
    if (!found) return r;
    for (uint32_t t = 0; t < tags; t++) {
        const uint64_t e = at(arr) + (uint64_t)t * 32;
        if (get32(d, e) != 0x6269746Du) continue;
        const uint64_t data = at(get32(d, e + 0x14)), name = at(get32(d, e + 0x10));
        if (!data || !name) continue;
        const std::string path(d.c_str() + name);
        const uint32_t n = get32(d, data + block), first = get32(d, data + block + 4);
        for (uint32_t k = 0; k < n; k++) {
            const uint64_t b = at(first + 48 * k);
            if (!b || b + 48 > (uint64_t)tdo + tds) break;
            if (!(get16(d, b + 14) & 0x100)) continue;
            r.external++;
            const uint32_t off = get32(d, b + 24), size = get32(d, b + 28);
            if (have.count({off, size})) { r.exact++; continue; }
            auto it = named.find(lower(path + "_" + std::to_string(k)));
            if (it != named.end() && it->second.second == size) r.fixes.push_back({b + 24, it->second.first});
            else r.missing.push_back(path + "_" + std::to_string(k));
        }
    }
    r.read = true;
    return r;
}
}   // namespace maptrim
