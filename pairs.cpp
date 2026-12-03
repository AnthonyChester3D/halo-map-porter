// Halo Map Porter - Custom Edition map vs its Xbox port, under Perfect Conversion's rule (see pairs.hpp).
#include "pairs.hpp"
#include "tagedit.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <functional>
#include <set>
#include <regex>

namespace pairs {

static thread_local bool g_cluster_changes = false;   // (allow_cluster_changes)
void allow_cluster_changes(bool on) { g_cluster_changes = on; }
static thread_local std::set<std::string> g_reshaped_collision, g_fitted_radii, g_merged_bsp, g_path_spheres, g_path_obstacles;   // (allow_reshaped: tag keys, as compare's; per thread: a batch checks maps at once)
static std::string pair_key(std::string t) {
    for (auto &c : t) c = c == '\\' ? '/' : (char)tolower((unsigned char)c);
    return t;
}
void allow_reshaped(const std::set<std::string> &collision, const std::set<std::string> &radii, const std::set<std::string> &merged_bsp_collision,
                    const std::set<std::string> &path_spheres, const std::set<std::string> &path_obstacles) {
    g_path_spheres.clear();
    g_path_obstacles.clear();
    for (auto &t : path_spheres) g_path_spheres.insert(pair_key(t));
    for (auto &t : path_obstacles) g_path_obstacles.insert(pair_key(t));
    g_merged_bsp.clear();
    for (auto &t : merged_bsp_collision) g_merged_bsp.insert(pair_key(t));
    g_reshaped_collision.clear();
    g_fitted_radii.clear();
    for (auto &t : collision) g_reshaped_collision.insert(pair_key(t));
    for (auto &t : radii) g_fitted_radii.insert(pair_key(t));
}
namespace {
namespace fs = std::filesystem;

using Flat = std::vector<std::pair<std::string, std::string>>;

bool starts(const std::string &s, const char *p) { return s.rfind(p, 0) == 0; }
bool ends(const std::string &s, const std::string &e) {
    return s.size() >= e.size() && s.compare(s.size() - e.size(), e.size(), e) == 0;
}

// The group a file's extension names, with gbxmodel as model and every shader class as shader: the same tag to the
// network, whichever form it takes on each side.
std::string group_key(std::string ext) {
    if (ext == "gbxmodel") return "model";
    if (starts(ext, "shader")) return "shader";
    return ext;
}

// A reference's value ("@path.ext") as the network sees it: the path, with the group as group_key has it.
std::string dep_key(const std::string &v) {
    size_t dot = v.rfind('.');
    if (v.size() < 2 || dot == std::string::npos || v.find('/', dot) != std::string::npos) return v;
    return v.substr(0, dot + 1) + group_key(v.substr(dot + 1));
}
std::string dep_ext(const std::string &v) {
    size_t dot = v.rfind('.');
    return dot == std::string::npos ? "" : v.substr(dot + 1);
}

// Groups that only look or sound: a reference to one of these may change or go.
bool visual_group(const std::string &ext) {
    static const std::set<std::string> v = {
        "bitmap", "sound", "sound_looping", "contrail", "light", "light_volume", "particle", "particle_system", "decal",
        "lens_flare", "weapon_hud_interface", "unit_hud_interface", "grenade_hud_interface", "hud_globals",
        "hud_message_text", "hud_number", "font", "unicode_string_list", "string_list", "ui_widget_definition",
        "ui_widget_collection", "sky", "wind", "weather_particle_system", "fog", "glow", "color_table", "meter",
        "material_effects", "sound_environment", "dialogue", "detail_object_collection", "antenna", "flag",
        "input_device_defaults", "virtual_keyboard", "multiplayer_scenario_description", "sound_scenery_effect"};
    return v.count(ext) || starts(ext, "shader");
}
bool object_group(const std::string &g) {
    static const std::set<std::string> o = {"biped", "vehicle", "weapon", "equipment", "garbage", "projectile",
                                            "scenery", "device_machine", "device_control", "device_light_fixture",
                                            "placeholder", "sound_scenery"};
    return o.count(g) > 0;
}
// Compared whole (apart from references to visual or audio tags).
bool whole_group(const std::string &g) {
    static const std::set<std::string> w = {"model_collision_geometry", "model_animations", "physics", "point_physics",
                                            "camera_track", "damage_effect", "continuous_damage_effect",
                                            "item_collection", "actor", "actor_variant"};
    return w.count(g) > 0;
}
// Tags the network names or gameplay rests on: they must be in both maps.
bool needed_group(const std::string &g) {
    return object_group(g) || whole_group(g) || g == "model" || g == "effect" || g == "scenario" ||
           g == "scenario_structure_bsp" || g == "globals";
}

// Tags the network names by ID (objects, damage, item collections, AI), and the level's own: one missing from the Xbox
// map breaks the link. The rest (effects, point physics, collision, animations...) only count where a compared tag
// uses them, and then the build has them: one missing is only used by looks (a slip effect from a material's
// effects, a particle's point physics), so the Xbox tagset's own look took its place.
bool named_group(const std::string &g) {
    return object_group(g) || g == "damage_effect" || g == "continuous_damage_effect" || g == "item_collection" ||
           g == "actor" || g == "actor_variant" || g == "scenario" || g == "scenario_structure_bsp" || g == "globals";
}

// "a[3].b[12].c" -> "a[].b[].c"
std::string generic(const std::string &k) {
    std::string g;
    bool in = false;
    for (char c : k) {
        if (c == '[') { in = true; g += "[]"; continue; }
        if (c == ']') { in = false; continue; }
        if (!in) g += c;
    }
    return g;
}
bool under(const std::string &g, const char *p) {
    size_t n = strlen(p);
    return g.compare(0, n, p) == 0 && (g.size() == n || g[n] == '.' || g[n] == '[');
}

// The element of block `block` (generic, e.g. "events[].parts") that key `k` is in: the concrete block path
// ("events[2].parts") and the index, or false when k isn't in it.
bool element_of(const std::string &k, const std::string &block, std::string &where, size_t &index, std::string &rest) {
    std::string g;
    for (size_t i = 0; i < k.size(); i++) {
        if (k[i] == '[') {
            size_t e = k.find(']', i);
            if (e == std::string::npos) return false;
            if (g == block) {
                where = k.substr(0, i);
                index = std::stoul(k.substr(i + 1, e - i - 1));
                rest = k.substr(e + 1);
                return true;
            }
            g += "[]";
            i = e;
            continue;
        }
        g += k[i];
    }
    return false;
}

// Drops the elements of `block` with a field `field` whose value `gone` picks, and numbers the rest again.
void drop_elements(Flat &f, const std::string &block, const std::string &field,
                   const std::function<bool(const std::string &)> &gone) {
    std::map<std::string, std::set<size_t>> drop;
    std::string where, rest;
    size_t i;
    for (auto &[k, v] : f)
        if (element_of(k, block, where, i, rest) && rest == "." + field && gone(v)) drop[where].insert(i);
    if (drop.empty()) return;
    Flat out;
    for (auto &[k, v] : f) {
        if (ends(k, ".size") && drop.count(k.substr(0, k.size() - 5))) {
            out.push_back({k, std::to_string(std::stoul(v) - drop[k.substr(0, k.size() - 5)].size())});
            continue;
        }
        if (element_of(k, block, where, i, rest) && drop.count(where)) {
            auto &d = drop[where];
            if (d.count(i)) continue;
            size_t below = std::distance(d.begin(), d.lower_bound(i));
            out.push_back({where + "[" + std::to_string(i - below) + "]" + rest, v});
            continue;
        }
        out.push_back({k, v});
    }
    f.swap(out);
}
// Drops the elements of `block` whose reference `field` is to a visual or audio tag (an object's attachments, an
// effect's parts: their lights and particles may go, the rest stays in order).
void keep_gameplay_elements(Flat &f, const std::string &block, const std::string &field) {
    drop_elements(f, block, field, [](const std::string &v) { return v.size() > 1 && visual_group(dep_ext(v)); });
}

// A value Custom Edition's tools let through that the Xbox map can't hold, made the nearest it can: a fraction above
// 1 or below 0 (a stun, a chance, a shield fraction) as 1 or 0. Each of a list's values ("0.45,1.2" | "0.45,1").
bool clamped_fraction(const std::string &a, const std::string &b) {
    auto nums = [](const std::string &s, std::vector<double> &v) {
        size_t i = 0;
        while (i <= s.size()) {
            size_t j = s.find(',', i);
            if (j == std::string::npos) j = s.size();
            std::string t = s.substr(i, j - i);
            char *e = nullptr;
            double d = std::strtod(t.c_str(), &e);
            if (t.empty() || !e || *e) return false;
            v.push_back(d);
            i = j + 1;
        }
        return true;
    };
    std::vector<double> x, y;
    if (a.find('.') == std::string::npos) return false;   // (a number, not a fraction)
    if (!nums(a, x) || !nums(b, y) || x.size() != y.size()) return false;
    bool out = false;
    for (size_t i = 0; i < x.size(); i++) {
        double c = std::min(1.0, std::max(0.0, x[i]));
        if (std::fabs(c - y[i]) > 1e-5) {
            if (std::fabs(x[i] - y[i]) > 1e-5) return false;
            continue;
        }
        if (c != x[i]) out = true;
    }
    return out;
}

// A camera track with fewer than the 4 control points Invader needs, its last one repeated to make 4: the same view.
void unpad_camera_points(const Flat &a, Flat &b) {
    std::map<std::string, std::string> A(a.begin(), a.end()), B(b.begin(), b.end());
    auto na = A.find("control_points.size"), nb = B.find("control_points.size");
    if (na == A.end() || nb == B.end()) return;
    size_t n = std::stoul(na->second), m = std::stoul(nb->second);
    if (n == 0 || m <= n) return;
    std::string where, rest;
    size_t i;
    for (auto &[k, v] : b)
        if (element_of(k, "control_points", where, i, rest) && i >= n) {
            auto last = B.find("control_points[" + std::to_string(n - 1) + "]" + rest);
            if (last == B.end() || last->second != v) return;
        }
    Flat out;
    for (auto &[k, v] : b) {
        if (k == "control_points.size") { out.push_back({k, na->second}); continue; }
        if (element_of(k, "control_points", where, i, rest) && i >= n) continue;
        out.push_back({k, v});
    }
    b.swap(out);
}

std::string strip_word(std::string v, const std::string &w) {
    size_t p = v.find(w);
    if (p == std::string::npos) return v;
    v.erase(p, w.size());
    while (!v.empty() && v.back() == ' ') v.pop_back();
    while (!v.empty() && v[0] == ' ') v.erase(0, 1);
    size_t dd = v.find("  ");
    if (dd != std::string::npos) v.erase(dd, 1);
    return v;
}

// Which check a field belongs to in a tag of group `g`, or "" when it's free to differ. `note`: a difference only
// reported (allowed).
std::string check_for(const std::string &g, const std::string &k, bool &note) {
    note = false;
    // MCC's metagame scoring (what a kill of it scores): neither Custom Edition nor the Xbox reads it, and Invader
    // versions fill it in differently.
    std::string last = k.substr(k.rfind('.') == std::string::npos ? 0 : k.rfind('.') + 1);
    if (last.rfind("metagame_", 0) == 0) return "";
    if (object_group(g)) {
        if (under(k, "predicted_resources") || under(k, "hud_text_message_index") || under(k, "widgets")) return "";
        return "gameplay-tags";
    }
    if (whole_group(g)) {
        if (g == "model_animations" && (under(k, "sound_references") || k == "animations[].sound")) return "";   // (sounds)
        return "gameplay-tags";
    }
    if (g == "model") {
        if (under(k, "nodes") || under(k, "node_list_checksum") || k == "regions.size" || k == "regions[].name" ||
            k == "regions[].permutations.size" || k == "regions[].permutations[].name" ||
            under(k, "regions[].permutations[].markers"))
            return "models";
        return "";
    }
    if (g == "shader") return k == "material_type" ? "shaders" : "";
    if (g == "effect") {
        if (k == "events.size" || under(k, "events[].delay_bounds") || under(k, "events[].duration_bounds") ||
            under(k, "events[].skip_fraction") || under(k, "events[].parts") || under(k, "locations") ||
            k == "flags" || k == "loop_start_event" || k == "loop_stop_event")
            return "gameplay-tags";
        return "";
    }
    if (g == "scenario_structure_bsp") {
        static const char *keep[] = {"collision_bsp", "collision_materials", "breakable_surfaces", "cluster_portals",
                                     "leaves", "leaf_surfaces", "nodes", "pathfinding_surfaces", "pathfinding_edges",
                                     "markers", "world_bounds_x", "world_bounds_y", "world_bounds_z",
                                     "vehicle_floor", "vehicle_ceiling"};
        if (g_cluster_changes && (k == "clusters.size" || under(k, "clusters[].portals") || under(k, "cluster_portals") ||
                                  k == "leaves[].cluster"))
            return "";
        for (auto p : keep)
            if (under(k, p)) return "collision";
        if (k == "clusters.size" || under(k, "clusters[].portals")) return "collision";
        return "";
    }
    if (g == "scenario") {
        static const char *free_[] = {"comments", "decal_palette", "decals", "detail_object_collection_palette",
                                      "skies", "source_files", "editor_scenario_data", "references", "hud_messages",
                                      "ingame_help_text", "cutscene_titles"};
        for (auto p : free_)
            if (under(k, p)) return "";
        if (under(k, "scripts") || under(k, "globals") || under(k, "script_syntax_data") ||
            under(k, "script_string_data"))
            return "scripts";
        return "placements";
    }
    if (g == "globals") {
        if (under(k, "player_control")) { note = true; return "globals"; }
        static const char *keep[] = {"player_information", "falling_damage", "materials", "grenades", "difficulty",
                                     "cheat_powerups", "weapon_list", "multiplayer_information[].flag",
                                     "multiplayer_information[].ball", "multiplayer_information[].unit",
                                     "multiplayer_information[].vehicles"};
        for (auto p : keep)
            if (under(k, p)) return "globals";
        return "";
    }
    return "";
}

struct TagFile { std::string file, ext; };

std::map<std::string, TagFile> scan(const std::string &root, int &count) {
    std::map<std::string, TagFile> m;
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(fs::u8path(root), ec); !ec && it != fs::recursive_directory_iterator();
         it.increment(ec)) {
        if (!it->is_regular_file()) continue;
        fs::path rel = fs::relative(it->path(), fs::u8path(root));
        std::string ext = rel.extension().u8string();
        if (ext.size() < 2) continue;
        ext = ext.substr(1);
        std::string stem = (rel.parent_path() / rel.stem()).generic_u8string();
        m[stem + "." + group_key(ext)] = {it->path().u8string(), ext};
        count++;
    }
    return m;
}

// A model's markers in each permutation, by name (then node and place): Invader stores them sorted by name in a
// built model, so an extracted one lists them that way, whatever order the map's own had. The game finds a marker
// by its name, so the order means nothing.
void sort_markers(Flat &f) {
    std::map<std::string, std::map<size_t, std::vector<std::pair<std::string, std::string>>>> el;   // block -> index -> fields
    std::string where, rest;
    size_t i;
    Flat other;
    for (auto &[k, v] : f) {
        if (element_of(k, "regions[].permutations[].markers", where, i, rest)) el[where][i].push_back({rest, v});
        else other.push_back({k, v});
    }
    if (el.empty()) return;
    for (auto &[w, items] : el) {
        std::vector<std::vector<std::pair<std::string, std::string>>> v;
        for (auto &[n, fields] : items) v.push_back(fields);
        auto key = [](const std::vector<std::pair<std::string, std::string>> &fs) {
            std::string k;
            for (const char *f : {".name", ".node_index", ".translation", ".rotation"})
                for (auto &[n, val] : fs)
                    if (n == f) k += val + "\x01";
            return k;
        };
        std::stable_sort(v.begin(), v.end(), [&](auto &a, auto &b) { return key(a) < key(b); });
        for (size_t n = 0; n < v.size(); n++)
            for (auto &[r, val] : v[n]) other.push_back({w + "[" + std::to_string(n) + "]" + r, val});
    }
    f.swap(other);
}

// `ce_has`: whether the Custom Edition map's extraction has a tag ("path.group" as scan keys it).
// (the Custom Edition map's item collections with no items, set by check: placing one is placing nothing)
static thread_local std::set<std::string> g_empty_collections;
// (both maps' tags, set by check, for a reference that moved to a copy)
static thread_local const std::map<std::string, TagFile> *g_ce = nullptr, *g_xbox = nullptr;

// A reference the app moved to a copy of what it named: the same for a match when the copy has the same skeleton
// (a model's nodes, markers and regions; a collision model's nodes and regions, extra ones with nothing to hit
// being the app's padding for the build).
static bool same_copy(const std::string &va, const std::string &vb) {
    if (!g_ce || !g_xbox || va.size() < 2 || vb.size() < 2) return false;
    auto key = [](const std::string &v) {
        std::string d = dep_key(v).substr(1);
        std::replace(d.begin(), d.end(), '\\', '/');
        return d;
    };
    auto ia = g_ce->find(key(va)), ib = g_xbox->find(key(vb));
    if (ia == g_ce->end() || ib == g_xbox->end()) return false;
    const std::string e = ia->second.ext;
    if (e != "gbxmodel" && e != "model" && e != "model_collision_geometry") return false;
    Flat a, b;
    if (!tagedit::flatten(ia->second.file, a) || !tagedit::flatten(ib->second.file, b)) return false;
    auto skeleton = [](const Flat &f, bool coll) {
        std::vector<std::string> out;
        for (auto &[k, v] : f)
            if (starts(k, "nodes[") && (ends(k, ".name") || ends(k, ".parent_node_index")) ||
                (!coll && starts(k, "markers[") && ends(k, ".name")) ||
                (starts(k, "regions[") && ends(k, "].name") && k.find("permutations") == std::string::npos))
                out.push_back(k + "=" + v);
        return out;
    };
    std::vector<std::string> sa = skeleton(a, e == "model_collision_geometry"), sb = skeleton(b, e == "model_collision_geometry");
    if (e == "model_collision_geometry" && sb.size() > sa.size()) {   // (padding: regions added at the end)
        std::vector<std::string> keep;
        for (auto &x : sb)
            if (std::find(sa.begin(), sa.end(), x) != sa.end() || !starts(x, "regions[")) keep.push_back(x);
        sb = keep;
    }
    return sa == sb;
}

// The Custom Edition map's models with no nodes (empty: nothing of them drawn), found before the tags are compared.
static thread_local std::set<std::string> g_empty_models;

void compare(const std::string &tag, const std::string &g, Flat a, Flat b, Result &r, std::set<std::string> &hit,
             const std::function<bool(const std::string &)> &ce_has) {
    if (object_group(g)) {
        keep_gameplay_elements(a, "attachments", "type");
        keep_gameplay_elements(b, "attachments", "type");
    }
    if (g == "effect") {
        keep_gameplay_elements(a, "events[].parts", "type");
        keep_gameplay_elements(b, "events[].parts", "type");
    }
    if (g == "model") {
        sort_markers(a);
        sort_markers(b);
    }
    if (g == "scenario") {
        // Placements by what they place, not by their palette's numbering (the app drops a palette's empty entries
        // and the placements of nothing: a placement whose type is no entry places nothing in Custom Edition either).
        static const char *kinds[][2] = {{"scenery", "scenery_palette"}, {"bipeds", "biped_palette"}, {"vehicles", "vehicle_palette"},
                                         {"equipment", "equipment_palette"}, {"weapons", "weapon_palette"}, {"machines", "machine_palette"},
                                         {"controls", "control_palette"}, {"light_fixtures", "light_fixture_palette"},
                                         {"sound_scenery", "sound_scenery_palette"}};
        for (Flat *f : {&a, &b}) {
            for (auto &kp : kinds) {
                std::map<std::string, std::string> pal;   // index -> what it names
                std::string pre = std::string(kp[1]) + "[";
                for (auto &[k, v] : *f)
                    if (starts(k, pre.c_str()) && ends(k, "].name")) pal[k.substr(pre.size(), k.find(']') - pre.size())] = dep_key(v);
                auto names = [&](const std::string &v) {
                    auto it = pal.find(v);
                    return it == pal.end() || it->second.size() <= 1 ? std::string() : it->second;
                };
                drop_elements(*f, kp[0], "type", [&](const std::string &v) { return names(v).empty(); });
                std::string where, rest;
                size_t i;
                Flat out;
                for (auto &[k, v] : *f) {
                    if (starts(k, kp[1])) continue;   // (the palette itself: what the placements name)
                    if (element_of(k, kp[0], where, i, rest) && rest == ".type") { out.push_back({k, names(v)}); continue; }
                    out.push_back({k, v});
                }
                f->swap(out);
            }
        }
    }
    if (g == "scenario")   // (netgame flags of the kinds the game never uses: removed for the Xbox, as Invader needs)
        drop_elements(a, "netgame_flags", "type", [](const std::string &v) { return v == "vegas_bank" || v == "ctf_vehicle"; });
    if (g == "camera_track") unpad_camera_points(a, b);
    std::map<std::string, std::string> A(a.begin(), a.end()), B(b.begin(), b.end());
    // An animation graph's animations stored compressed in the Custom Edition map and as plain frames in the Xbox's
    // (the same motion: Invader keeps the plain frames a compressed animation carries before its compressed copy,
    // which the Xbox's engine can't read): the frames the Xbox map has are exactly that many bytes.
    std::set<std::string> uncompressed;   // "animations[n]" whose compressed copy went
    if (g == "model_animations")
        for (auto &[k, v] : A) {
            if (generic(k) != "animations[].flags" || v.find("compressed_data") == std::string::npos) continue;
            std::string an = k.substr(0, k.size() - 6);
            auto ib = B.find(k), off = A.find(an + ".offset_to_compressed_data"), fb = B.find(an + ".frame_data");
            if (ib == B.end() || ib->second.find("compressed_data") != std::string::npos || off == A.end() || fb == B.end()) continue;
            if (fb->second.rfind(off->second + " bytes", 0) == 0) uncompressed.insert(an);
        }
    std::vector<std::string> keys;
    for (auto &kv : a) keys.push_back(kv.first);
    for (auto &kv : b)
        if (!A.count(kv.first)) keys.push_back(kv.first);
    std::set<std::string> counted;
    for (auto &k : keys) {
        bool note;
        std::string gk = generic(k), c = check_for(g, gk, note);
        if (c.empty()) continue;
        if (!counted.count(c)) { counted.insert(c); r.checked[c]++; }
        auto ia = A.find(k), ib = B.find(k);
        std::string va = ia == A.end() ? "(none)" : ia->second, vb = ib == B.end() ? "(none)" : ib->second;
        bool dep = (!va.empty() && va[0] == '@') || (!vb.empty() && vb[0] == '@');
        if (dep) {
            bool keep_shader = g == "scenario_structure_bsp" && under(gk, "collision_materials");
            if (!keep_shader && ((va.size() > 1 && visual_group(dep_ext(va))) || (vb.size() > 1 && visual_group(dep_ext(vb)))))
                continue;
            if (dep_key(va) == dep_key(vb)) continue;
            if (same_copy(va, vb)) continue;
            {   // (the "_spawned" copy of an object that spawns itself again, above)
                std::string ka = dep_key(va), kb = dep_key(vb);
                const size_t da = ka.rfind('.');
                if (da != std::string::npos && kb == ka.substr(0, da) + "_spawned" + ka.substr(da)) continue;
            }
            // The globals' weapon list laid out in the Xbox's order (which it reads by place): the same weapons.
            if (g == "globals" && gk == "weapon_list[].weapon") {
                auto listed = [&](const auto &M, const std::string &v) {
                    for (auto &[kk, vv] : M)
                        if (generic(kk) == gk && dep_key(vv) == dep_key(v)) return true;
                    return false;
                };
                auto mp = [&](const std::string &v) {   // (the map's own multiplayer ball or flag, which the Xbox reads there)
                    for (const char *f : {"multiplayer_information[0].ball", "multiplayer_information[0].flag"}) {
                        auto it = A.find(f);
                        if (it != A.end() && dep_key(it->second) == dep_key(v)) return true;
                    }
                    return false;
                };
                if ((va == "(none)" || listed(B, va)) && (vb == "(none)" || listed(A, vb) || mp(vb))) continue;
            }
            if (vb.size() <= 1 && va.size() > 1) {   // (an empty item collection placed: nothing, either way)
                std::string d = dep_key(va).substr(1);
                std::replace(d.begin(), d.end(), '\\', '/');
                if (g_empty_collections.count(d)) continue;
            }
        } else if (va != vb) {
            // An animation list's trailing "none" entries (Invader leaves them off): the same list.
            if (g == "model_animations") {
                if (ends(gk, "animations[].animation") && va == "65535" && vb == "(none)") continue;
                if (ends(gk, "animations.size") && std::atol(va.c_str()) > std::atol(vb.c_str())) {
                    const std::string base = k.substr(0, k.size() - 5);   // ("units[0].animations")
                    bool none = true;
                    for (long j = std::atol(vb.c_str()); j < std::atol(va.c_str()) && none; j++) {
                        auto e = A.find(base + "[" + std::to_string(j) + "].animation");
                        none = e != A.end() && e->second == "65535";
                    }
                    if (none) continue;
                }
                // a node's parent, child or sibling past the nodes there are (the game reads nothing there)
                if ((ends(gk, "parent_node_index") || ends(gk, "first_child_node_index") || ends(gk, "next_sibling_node_index")) &&
                    starts(gk, "nodes[")) {
                    auto n = A.find("nodes.size");
                    if (n != A.end() && std::atol(va.c_str()) >= std::atol(n->second.c_str())) continue;
                }
            }
            // A marker's or a node's "none" written as the Xbox's 8-bit one.
            if (ends(gk, "node_index") && va == "65535" && vb == "255") continue;
            // An item collection whose items all weigh 0 (Custom Edition picks among them as if equal; Invader won't
            // build it): given equal weights.
            if (g == "item_collection" && gk == "permutations[].weight" && va == "0.000000") continue;
            // The globals' weapon list padded to the 14 entries the Xbox needs (the map's first, then empty ones).
            if (g == "globals" && (gk == "weapon_list.size" && std::atol(vb.c_str()) > std::atol(va.c_str()) ||
                                   starts(gk, "weapon_list[") && va == "(none)"))
                continue;
            // A mass point's powered mass point past the ones the physics has (the game reads nothing there): none
            // or the first, either way.
            if (g == "physics" && gk == "mass_points[].powered_mass_point") {
                auto n = A.find("powered_mass_points.size");
                if (n != A.end() && std::atol(va.c_str()) >= std::atol(n->second.c_str())) continue;
            }
            // An animation's node checksum cleared (Invader then doesn't check it; the game never does).
            if (g == "model_animations" && gk == "animations[].node_list_checksum" && vb == "0") continue;
            // An encounter pinned to the BSP the PC map has it in (so Invader doesn't choose again): the same BSP, either way.
            if (g == "scenario" && gk == "encounters[].flags" && va.find("manual_bsp_index_specified") == std::string::npos &&
                strip_word(vb, "manual_bsp_index_specified") == strip_word(va, "manual_bsp_index_specified"))
                continue;
            // A spawn point's or item's gametype of a kind the game never uses ("stub", "ignored"): none, either way.
            if (g == "scenario" && vb == "none" && (starts(va, "ignored") || starts(va, "stub")) &&
                (under(gk, "player_starting_locations") || under(gk, "netgame_equipment") || under(gk, "starting_equipment")))
                continue;
            // Invader sets this one itself when it builds for Custom Edition (projectiles the client works out itself)
            if (g == "weapon" && gk == "triggers[].flags" &&
                strip_word(va, "projectile_is_client_side_only") == strip_word(vb, "projectile_is_client_side_only"))
                continue;
        } else {
            continue;
        }
        auto clean = [](const std::string &v) { return !v.empty() && v[0] == '@' ? v.substr(1) : v; };
        Diff d{c, tag, k, clean(va), clean(vb)};
        if (!uncompressed.empty() && (gk == "animations[].flags" || gk == "animations[].offset_to_compressed_data" ||
                                      gk == "animations[].frame_data")) {
            size_t dot = k.find('.');
            if (uncompressed.count(k.substr(0, dot))) {
                if (gk != "animations[].flags") continue;
                d.ce = "compressed (and its plain frames)";
                d.xbox = "its plain frames";
                note = true;
            }
        }
        // An object overlay naming an animation the graph doesn't have (as Invader can't build it): none.
        if (g == "model_animations" && gk == "objects[].animation") {
            auto n = A.find("animations.size");
            long have = n == A.end() ? 0 : std::atol(n->second.c_str());
            if (std::atol(va.c_str()) >= have) {
                d.ce += " (not one of its animations)";
                note = true;
            }
        }
        // An index past the entries it picks from (MCC lets it through and finds nothing there; Invader won't build it,
        // so the app pointed it at the first entry or none): a command's point, a platoon's "happens to", a command
        // list's BSP, an animation's key frame. Reported, not counted.
        if (!dep) {
            std::string count_key;
            if (g == "scenario" && (ends(gk, "commands[].point_1") || ends(gk, "commands[].point_2")))
                count_key = k.substr(0, k.find(".commands[")) + ".points.size";
            else if (g == "scenario" && ends(gk, "commands[].command"))
                count_key = k.substr(0, k.find(".commands[")) + ".commands.size";
            else if (g == "scenario" && (ends(gk, "platoons[].happens_to") || ends(gk, "platoons[].happens_to_1")))
                count_key = k.substr(0, k.find(".platoons[")) + ".platoons.size";
            else if (g == "scenario" && (gk == "command_lists[].manual_bsp_index" || gk == "encounters[].manual_bsp_index"))
                count_key = "structure_bsps.size";
            else if (g == "scenario" && ends(gk, "squads[].platoon"))
                count_key = k.substr(0, k.find(".squads[")) + ".platoons.size";
            else if ((g == "model" || g == "gbxmodel") && (ends(gk, "nodes[].next_sibling_node_index") ||
                                                          ends(gk, "nodes[].first_child_node_index") ||
                                                          ends(gk, "nodes[].parent_node_index")))
                count_key = k.substr(0, k.find("nodes[")) + "nodes.size";
            else if (g == "model_animations" && gk == "animations[].sound_frame_index")
                count_key = k.substr(0, k.rfind('.')) + ".frame_count";
            else if (g == "model_animations" && (gk == "animations[].key_frame_index" || gk == "animations[].second_key_frame_index"))
                count_key = k.substr(0, k.rfind('.')) + ".frame_count";
            if (!count_key.empty()) {
                auto n = A.find(count_key);
                if (n != A.end() && std::atol(va.c_str()) >= std::atol(n->second.c_str()) && va != "65535") {
                    d.ce += " (past the " + n->second + " there are: nothing there)";
                    note = true;
                }
            }
        }
        // A vertex on a node past the 43 an Xbox (compressed) vertex can name: moved up the skeleton to one it can.
        if ((g == "model" || g == "gbxmodel") && (ends(gk, "vertices[].node0_index") || ends(gk, "vertices[].node1_index") ||
                                                 ends(gk, "vertices[].node0_weight") || ends(gk, "vertices[].node1_weight"))) {
            const long a = std::atol(va.c_str()), b = std::atol(vb.c_str());
            if (ends(gk, "_weight") || (a > 42 && a != 65535 && (b <= 42 || b == 65535))) {
                d.ce += " (past the nodes an Xbox vertex can name: moved up the skeleton)";
                note = true;
            }
        }
        // Trigger volumes added after the level's own: the distance tests Xbox scripts ask as boxes (no
        // objects_distance_to_flag there).
        if (g == "scenario" && starts(gk, "trigger_volumes")) {
            auto ca = A.find("trigger_volumes.size");
            const long own = ca == A.end() ? 0 : std::atol(ca->second.c_str());
            static const std::regex tvi(R"(^trigger_volumes\[(\d+)\])");
            std::smatch tm;
            if ((gk == "trigger_volumes.size" && std::atol(vb.c_str()) > own) ||
                (std::regex_search(k, tm, tvi) && std::stol(tm[1].str()) >= own)) {
                d.ce += " (the Xbox's distance tests as boxes)";
                note = true;
            }
        }
        // A unit seat's animations past the 30 the engine has names for (Invader builds no more; nothing plays them).
        if (g == "model_animations" && (gk == "units[].animations.size" || gk == "units[].weapons[].animations.size") && vb == "30" &&
            std::atol(va.c_str()) > 30) {
            d.ce += " (past the 30 the engine plays)";
            note = true;
        }
        {
            static const std::regex past30(R"(animations\[(\d+)\]\.animation$)");
            std::smatch pm;
            if (g == "model_animations" && starts(gk, "units[]") && std::regex_search(k, pm, past30) && std::stoi(pm[1].str()) >= 30) {
                d.ce += " (past the 30 the engine plays)";
                note = true;
            }
        }
        // Made lighter or fitted on purpose for the Xbox's speed (allow_reshaped): a vehicle's collision, noted once;
        // a scenery object's bounding radius.
        if (g == "model_collision_geometry" && g_reshaped_collision.count(pair_key(tag)) && under(gk, "nodes")) {
            if (std::none_of(r.notes.begin(), r.notes.end(), [&](const Diff &x) { return x.tag == tag && x.field == "nodes[].bsps"; }))
                r.notes.push_back({c, tag, "nodes[].bsps", "its collision as made", "made lighter for the Xbox (a dense vehicle's)"});
            continue;
        }
        // A level's flat collision made of fewer, bigger surfaces (merge_level_collision): the same shape, materials and
        // flags (checked as made), noted once.
        if (g == "scenario_structure_bsp" && g_merged_bsp.count(pair_key(tag)) && (under(gk, "collision_bsp") || under(gk, "pathfinding_surfaces"))) {
            if (std::none_of(r.notes.begin(), r.notes.end(), [&](const Diff &x) { return x.tag == tag && x.field == "collision_bsp"; }))
                r.notes.push_back({c, tag, "collision_bsp", "its collision as made", "its flat patches of fewer, bigger surfaces (the same shape)"});
            continue;
        }
        // Pathfinding spheres fitted to the object at walking height (refit_path_spheres), noted once; an object made a
        // pathfinding obstacle (its "not a pathfinding obstacle" flag off).
        if (g == "model_collision_geometry" && g_path_spheres.count(pair_key(tag)) && under(gk, "pathfinding_spheres")) {
            if (std::none_of(r.notes.begin(), r.notes.end(), [&](const Diff &x) { return x.tag == tag && x.field == "pathfinding_spheres"; }))
                r.notes.push_back({c, tag, "pathfinding_spheres", "its own", "fitted to it at walking height (they steer the AI only)"});
            continue;
        }
        if (object_group(g) && g_path_obstacles.count(pair_key(tag)) && (gk == "flags" || under(gk, "flags"))) {
            d.xbox += " (a pathfinding obstacle: the AI walks round it)";
            note = true;
        }
        if (object_group(g) && gk == "bounding_radius" && g_fitted_radii.count(pair_key(tag))) {
            d.xbox += " (fitted to the object)";
            note = true;
        }
        // A collision edge's side with no surface (past the ones there are) given its other side's (Invader won't build
        // it otherwise): the same edge between the same faces.
        if ((ends(gk, "edges[].right_surface") || ends(gk, "edges[].left_surface")) && va == "4294967295") {
            d.ce += " (none)";
            note = true;
        }
        // A multiplayer vehicle in the globals' list that nothing in a match spawns (the map places none of it and has no
        // race spawns), left out.
        if (g == "globals" && gk == "multiplayer_information[].vehicles[].vehicle" && (vb.size() <= 1 || vb == "(none)")) {
            d.ce += " (nothing in a match spawns it)";
            note = true;
        }
        // A trigger volume named as a BSP switch between BSPs the level doesn't have, renamed so it isn't one (MCC
        // switches nothing with it either).
        if (g == "scenario" && gk == "trigger_volumes[].name" && va.rfind("bsp", 0) == 0 && vb.size() > 1 && vb[0] == 'x' &&
            va.compare(0, vb.size() - 1, vb, 1) == 0) {
            d.ce += " (switches between BSPs the level doesn't have)";
            note = true;
        }
        // An object sharing its name with another (Invader needs each name on one object; the scripts reach one of
        // them either way): unnamed.
        static const std::set<std::string> placed{"scenery[].name", "bipeds[].name", "vehicles[].name", "equipment[].name",
            "weapons[].name", "machines[].name", "controls[].name", "light_fixtures[].name", "sound_scenery[].name"};
        if (g == "scenario" && placed.count(gk) && vb == "65535" && va != "65535") {
            bool shared = false;
            for (auto &[ka, vv] : A)
                if (vv == va && ka != k && placed.count(generic(ka))) { shared = true; break; }
            if (shared) {
                d.ce += " (another object has the same name)";
                note = true;
            }
        }
        // A boat's powered mass point flag whose value the boat's code never sets (the Xbox reads what's left on its
        // stack there, and the boat can launch): off, which is what a zero there does.
        if (g == "physics" && gk.rfind("powered_mass_points[].flags.", 0) == 0 && va == "1" && vb == "0") {
            d.ce += " (a boat's: its code never sets that value)";
            note = true;
        }
        // A conversation's participant naming an encounter the map doesn't have (the line never plays): cleared, as
        // Invader needs.
        if (g == "scenario" && gk == "ai_conversations[].participants[].encounter_name" && vb == "(none)" || 
            g == "scenario" && gk == "ai_conversations[].participants[].encounter_name" && vb.empty()) {
            bool have = false;
            for (auto &[ka, vv] : A)
                if (generic(ka) == "encounters[].name" && vv == va) have = true;
            if (!have) {
                d.ce += " (no such encounter)";
                note = true;
            }
        }
        // An empty model (no nodes: nothing of it drawn; Invader won't build it) taken off the object: none.
        auto empty_model = [&](const std::string &v) {
            if (v.size() <= 1) return false;
            std::string t = dep_key(v).substr(1);
            std::replace(t.begin(), t.end(), '\\', '/');
            return g_empty_models.count(t) > 0;
        };
        if (object_group(g) && gk == "model" && (vb.size() <= 1 || vb == "(none)") && empty_model(va)) {
            d.ce += " (an empty model: no nodes, nothing drawn)";
            note = true;
        }
        // A level's thing renamed (cp_1_hmp) because a script global has its name (the Xbox's compiler reads the
        // global first): only the scripts read the name, and they name it so.
        {
            static const std::set<std::string> things{"trigger_volumes[].name", "cutscene_flags[].name", "cutscene_camera_points[].name",
                "recorded_animations[].name", "device_groups[].name", "command_lists[].name", "player_starting_profile[].name",
                "ai_conversations[].name", "object_names[].name"};
            static const std::regex renamed(R"(^(.*)_(hmp|h\d+)$)");
            std::smatch rm;
            if (g == "scenario" && things.count(gk) && std::regex_match(vb, rm, renamed) && !rm[1].str().empty() &&
                va.compare(0, rm[1].length(), rm[1].str()) == 0) {
                d.ce += " (renamed: a script global has its name)";
                note = true;
            }
        }
        // An object's animation graph with no model (nothing for it to move; Invader won't build it): none.
        if (object_group(g) && gk == "animation_graph" && (vb.size() <= 1 || vb == "(none)")) {
            auto m = A.find("model");
            // (or one that couldn't be read from the PC map: left empty in the Xbox's, its graph with it)
            bool unreadable = false;
            if (m != A.end() && m->second.size() > 1) {
                std::string t = dep_key(m->second).substr(1);
                std::replace(t.begin(), t.end(), '\\', '/');
                unreadable = !ce_has(t);
            }
            if (m == A.end() || m->second.size() <= 1 || unreadable || (m != A.end() && empty_model(m->second))) {
                d.ce += " (the object has no model: nothing to animate)";
                note = true;
            }
        }
        // A node's sibling, child or parent naming a node the tag doesn't have (Invader won't build it): none.
        if ((gk == "nodes[].next_sibling_node" || gk == "nodes[].first_child_node" || gk == "nodes[].parent_node" ||
             gk == "nodes[].next_sibling_node_index" || gk == "nodes[].first_child_node_index" || gk == "nodes[].parent_node_index") &&
            (vb == "65535" || vb == "-1")) {
            auto n = A.find("nodes.size");
            if (n != A.end() && std::atol(va.c_str()) >= std::atol(n->second.c_str())) {
                d.ce += " (no such node)";
                note = true;
            }
        }
        // A grenade count past the 127 the Xbox holds (a map's 10000, for as many as a player picks up): its highest.
        if (g == "globals" && gk == "grenades[].maximum_count" && vb == "127" && std::atol(va.c_str()) > 127) {
            d.ce += " (past the Xbox's highest)";
            note = true;
        }
        // A value that's none of the field's choices (an enum out of range, as some of Gearbox's stock tags have):
        // Invader can't build it as it is (the first choice instead). Reported, not counted.
        if (va == "?") {
            d.ce = "(not one of its choices)";
            note = true;
        }
        if (!dep && clamped_fraction(va, vb)) {
            d.ce += " (out of its 0 to 1 range: the Xbox map holds the nearest it can)";
            note = true;
        }
        // A spawn point on a BSP the level doesn't have (the first one instead, the only one there is).
        if (g == "scenario" && gk == "player_starting_locations[].bsp_index" && vb == "0") {
            auto n = A.find("structure_bsps.size");
            if (n != A.end() && std::atol(va.c_str()) >= std::atol(n->second.c_str())) {
                d.ce += " (not one of the level's BSPs)";
                note = true;
            }
        }
        // A reference to a tag that couldn't be extracted from the Custom Edition map (its data out of bounds): it
        // can't be in the Xbox map either. Reported, not counted.
        if (dep && va.size() > 1) {
            std::string t = dep_key(va).substr(1);
            std::replace(t.begin(), t.end(), '\\', '/');
            if (!ce_has(t)) {
                d.ce += " (couldn't be read from the Custom Edition map)";
                note = true;
            }
        }
        if (note) {
            r.notes.push_back(d);
        } else {
            r.diffs.push_back(d);
            if (!hit.count(c + "|" + tag)) { hit.insert(c + "|" + tag); r.failed[c]++; }
        }
    }
}

}   // namespace

Result check(const std::string &ce_dir, const std::string &xbox_dir) {
    Result r;
    auto A = scan(ce_dir, r.ce_tags), B = scan(xbox_dir, r.xbox_tags);
    if (A.empty() || B.empty()) {   // (nothing to compare is no match)
        r.diffs.push_back({"unreadable", A.empty() ? ce_dir : xbox_dir, "", "(no tags there)", ""});
        return r;
    }
    // The scenario under the Xbox map's name (a map's file and scenario are named alike for the Xbox: blockfort's
    // scenario, in "block fort.map", is levels/test/blockfort/block fort there): compared as the same tag.
    {
        std::vector<std::string> sa, sb;
        for (auto &[k, f] : A) if (ends(k, ".scenario")) sa.push_back(k);
        for (auto &[k, f] : B) if (ends(k, ".scenario")) sb.push_back(k);
        if (sa.size() == 1 && sb.size() == 1 && sa[0] != sb[0] && !A.count(sb[0])) {
            A[sb[0]] = A[sa[0]];
            A.erase(sa[0]);
            r.notes.push_back({"renamed", sb[0], "", sa[0], sb[0] + " (named for the Xbox map's file)"});
        }
    }
    // An item collection with no items (Custom Edition spawns nothing from it): left out of the Xbox map, and where
    // the level placed it, nothing (Invader won't build one). The same as it was.
    auto empty_collection = [&](const std::string &key) {
        auto it = A.find(key);
        if (it == A.end() || it->second.ext != "item_collection") return false;
        Flat f;
        if (!tagedit::flatten(it->second.file, f)) return false;
        for (auto &[k, v] : f)
            if (k == "permutations.size") return v == "0";
        return false;
    };
    g_empty_collections.clear();
    g_ce = &A;
    g_xbox = &B;
    for (auto &[k, f] : A)
        if (f.ext == "item_collection" && empty_collection(k)) g_empty_collections.insert(k);
    // What the Custom Edition map's scenario and globals reach (worked out when something's missing): a tag nothing
    // reaches (left in the map by its author's tools) can't be in a match on either side.
    std::set<std::string> reach;
    bool reached = false;
    auto reachable = [&](const std::string &key) {
        if (!reached) {
            reached = true;
            std::vector<std::string> todo;
            for (auto &[k, f] : A)
                if (ends(k, ".scenario") || ends(k, ".globals")) { reach.insert(k); todo.push_back(k); }
            while (!todo.empty()) {
                std::string t = todo.back();
                todo.pop_back();
                const std::string &ext = A[t].ext;
                if (ext == "bitmap" || ext == "sound") continue;   // (they reach nothing a match uses)
                Flat f;
                if (!tagedit::flatten(A[t].file, f)) continue;
                for (auto &[k, v] : f) {
                    if (v.size() < 2 || v[0] != '@') continue;
                    std::string d = dep_key(v).substr(1);
                    std::replace(d.begin(), d.end(), '\\', '/');
                    if (A.count(d) && reach.insert(d).second) todo.push_back(d);
                }
            }
        }
        return reach.count(key) > 0;
    };
    g_empty_models.clear();
    for (auto &[key, fa] : A) {
        if (!ends(key, ".gbxmodel") && !ends(key, ".model")) continue;
        Flat f;
        if (!tagedit::flatten(fa.file, f)) continue;
        bool nodes = false;
        for (auto &[k, v] : f)
            if (k == "nodes.size" && v != "0") nodes = true;
        if (!nodes) g_empty_models.insert(key);
    }
    std::set<std::string> hit;
    for (auto &[key, fa] : A) {
        std::string g = key.substr(key.rfind('.') + 1);
        auto it = B.find(key);
        if (it == B.end()) {
            if (named_group(g) && empty_collection(key)) {
                r.notes.push_back({"empty", key, "", "(no items: spawns nothing)", "(not in the map)"});
            } else if (named_group(g) && !reachable(key)) {
                r.notes.push_back({"unused", key, "", "(in the map, but nothing uses it)", "(not in the map)"});
            } else if (named_group(g) && B.count(key.substr(0, key.rfind('.')) + "_spawned" + key.substr(key.rfind('.')))) {
                // (an object that spawns itself again through its collision's effects, which Invader can't build:
                // spawned as a copy, the same object under another name)
                r.notes.push_back({"copy", key, "", "(in the map)", "(as " + key.substr(0, key.rfind('.')) + "_spawned)"});
            } else if (named_group(g)) {
                r.diffs.push_back({"missing", key, "", "(in the map)", "(not in the map)"});
                r.failed["missing"]++;
            }
            continue;
        }
        r.matched++;
        if (!needed_group(g) && g != "shader") continue;
        Flat a, b;
        if (!tagedit::flatten(fa.file, a) || !tagedit::flatten(it->second.file, b)) {
            r.diffs.push_back({"unreadable", key, "", "", ""});
            continue;
        }
        compare(key, g, std::move(a), std::move(b), r, hit, [&](const std::string &t) { return A.count(t) > 0; });
    }
    for (auto &[key, fb] : B) {
        std::string g = key.substr(key.rfind('.') + 1);
        if (!A.count(key) && needed_group(g)) r.notes.push_back({"extra", key, "", "(not in the map)", "(in the map)"});
    }
    for (auto &d : r.diffs)
        if (d.check == "scripts") r.scripts_differ = true;
    return r;
}

bool gameplay_group(const std::string &ext) { return needed_group(group_key(ext)); }
bool look_or_sound_group(const std::string &ext) { return visual_group(ext); }

std::string report(const Result &r, size_t per_tag) {
    std::string s;
    s += "Tags: " + std::to_string(r.ce_tags) + " in the Custom Edition map, " + std::to_string(r.xbox_tags) +
         " in the Xbox map, " + std::to_string(r.matched) + " in both\n";
    std::set<std::string> names;
    for (auto &kv : r.checked) names.insert(kv.first);
    for (auto &kv : r.failed) names.insert(kv.first);
    for (auto &c : names) {
        auto ic = r.checked.find(c), ifl = r.failed.find(c);
        int n = ic == r.checked.end() ? 0 : ic->second, f = ifl == r.failed.end() ? 0 : ifl->second;
        s += "  " + c + ": " + (c == "missing" ? std::to_string(f) + " gameplay tags missing from the Xbox map"
                                               : std::to_string(n) + " compared, " + std::to_string(f) + " differ") +
             "\n";
    }
    s += r.ok() ? "Result: the pair matches\n" : "Result: " + std::to_string(r.diffs.size()) + " differences\n";
    auto list = [&](std::vector<Diff> v, const char *title) {
        if (v.empty()) return;
        std::stable_sort(v.begin(), v.end(), [](const Diff &a, const Diff &b) {
            bool ma = a.field.empty(), mb = b.field.empty();   // (whole tags, missing or extra, last)
            if (ma != mb) return mb;
            if (ma && a.check != b.check) return a.check < b.check;
            return a.tag != b.tag ? a.tag < b.tag : a.check < b.check;
        });
        s += std::string("\n") + title + "\n";
        std::string last;
        size_t n = 0;
        for (auto &d : v) {
            if (d.field.empty()) {   // (a whole tag: one line each, under one heading)
                std::string head = d.check == "missing" ? "missing from the Xbox map:" :
                                   d.check == "extra" ? "only in the Xbox map:" :
                                   d.check == "unused" ? "used by nothing in the Custom Edition map (so not built into the Xbox map):" :
                                   d.check + ":";
                if (head != last) { s += head + "\n"; last = head; }
                s += "    " + d.tag + "\n";
                continue;
            }
            std::string head = d.check + "  " + d.tag;
            if (head != last) { s += head + "\n"; last = head; n = 0; }
            if (++n > per_tag) {
                if (n == per_tag + 1) s += "    ...\n";
                continue;
            }
            s += "    " + d.field + ": " + d.ce + "  |  " + d.xbox + "\n";
        }
    };
    list(r.diffs, "Differences (Custom Edition | Xbox):");
    list(r.notes, "Allowed, but worth knowing:");
    return s;
}

}   // namespace pairs
