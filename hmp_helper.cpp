// hmp_helper: Halo Map Porter's local helper, a small MCP server (JSON-RPC over stdin/stdout, one message a line) that the
// Claude desktop app runs for pages that ask for it ("host:hmp"): the H1U Map Releases page writes the working set with
// it (the maps you Pick) and reads each map's state from Halo Map Porter's files (converted, linked, map card, showcase
// QC). It only reads and writes Halo Map Porter's own files in %LOCALAPPDATA%\HaloMapPorter and the conversions' output
// folders it lists; it never runs anything.
//
//   set_working_set {maps: [names], packs: [names]}  working_set.txt: what Halo Map Porter's batch window shows as
//                                                     "Working set (picked)" and stages for the Xbox
//   get_working_set {}                                what's in it
//   map_status {maps: [names]}                        each map's latest conversion: its Xbox map, linked or not,
//                                                     its map card (what's missing), its showcase QC, its version
#include "mapcard.hpp"
#define BCDEC_IMPLEMENTATION
#include "bcdec.h"
#define STB_DXT_IMPLEMENTATION
#include "stb_dxt.h"
#include <cstring>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#include <shlobj.h>
#endif

namespace fs = std::filesystem;
static const char *kVersion = "1.0";

// ---------------------------------------------------------------- a small JSON value
struct J {
    enum T { Null, Bool, Num, Str, Arr, Obj } t = Null;
    bool b = false;
    double n = 0;
    std::string s;
    std::vector<J> a;
    std::vector<std::pair<std::string, J>> o;
    const J *get(const std::string &k) const {
        for (auto &[kk, v] : o) if (kk == k) return &v;
        return nullptr;
    }
    static J str(const std::string &v) { J j; j.t = Str; j.s = v; return j; }
    static J num(double v) { J j; j.t = Num; j.n = v; return j; }
    static J boolean(bool v) { J j; j.t = Bool; j.b = v; return j; }
    static J arr() { J j; j.t = Arr; return j; }
    static J obj() { J j; j.t = Obj; return j; }
    J &set(const std::string &k, J v) { o.push_back({k, std::move(v)}); return *this; }
};

struct Parser {
    const std::string &s;
    size_t i = 0;
    bool ok = true;
    explicit Parser(const std::string &t) : s(t) {}
    void ws() { while (i < s.size() && isspace((unsigned char)s[i])) i++; }
    bool lit(const char *w) {
        size_t n = strlen(w);
        if (s.compare(i, n, w) == 0) { i += n; return true; }
        return false;
    }
    static void utf8(std::string &o, unsigned c) {
        if (c < 0x80) o += (char)c;
        else if (c < 0x800) { o += (char)(0xc0 | c >> 6); o += (char)(0x80 | (c & 63)); }
        else if (c < 0x10000) { o += (char)(0xe0 | c >> 12); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); }
        else { o += (char)(0xf0 | c >> 18); o += (char)(0x80 | (c >> 12 & 63)); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); }
    }
    std::string string() {
        std::string o;
        i++;   // (the opening quote)
        while (i < s.size() && s[i] != '"') {
            char c = s[i++];
            if (c != '\\') { o += c; continue; }
            if (i >= s.size()) break;
            char e = s[i++];
            switch (e) {
            case 'n': o += '\n'; break;
            case 't': o += '\t'; break;
            case 'r': o += '\r'; break;
            case 'b': o += '\b'; break;
            case 'f': o += '\f'; break;
            case 'u': {
                unsigned c1 = (unsigned)strtoul(s.substr(i, 4).c_str(), nullptr, 16);
                i += 4;
                if (c1 >= 0xd800 && c1 < 0xdc00 && s.compare(i, 2, "\\u") == 0) {
                    unsigned c2 = (unsigned)strtoul(s.substr(i + 2, 4).c_str(), nullptr, 16);
                    if (c2 >= 0xdc00 && c2 < 0xe000) { c1 = 0x10000 + ((c1 - 0xd800) << 10) + (c2 - 0xdc00); i += 6; }
                }
                utf8(o, c1);
                break;
            }
            default: o += e;
            }
        }
        i++;   // (the closing quote)
        return o;
    }
    J value(int depth = 0) {
        J j;
        ws();
        if (i >= s.size() || depth > 64) { ok = false; return j; }
        char c = s[i];
        if (c == '{') {
            j.t = J::Obj;
            i++;
            ws();
            if (i < s.size() && s[i] == '}') { i++; return j; }
            while (ok) {
                ws();
                if (i >= s.size() || s[i] != '"') { ok = false; break; }
                std::string k = string();
                ws();
                if (i >= s.size() || s[i] != ':') { ok = false; break; }
                i++;
                j.o.push_back({k, value(depth + 1)});
                ws();
                if (i < s.size() && s[i] == ',') { i++; continue; }
                if (i < s.size() && s[i] == '}') { i++; break; }
                ok = false;
            }
        } else if (c == '[') {
            j.t = J::Arr;
            i++;
            ws();
            if (i < s.size() && s[i] == ']') { i++; return j; }
            while (ok) {
                j.a.push_back(value(depth + 1));
                ws();
                if (i < s.size() && s[i] == ',') { i++; continue; }
                if (i < s.size() && s[i] == ']') { i++; break; }
                ok = false;
            }
        } else if (c == '"') { j.t = J::Str; j.s = string(); }
        else if (lit("true")) { j.t = J::Bool; j.b = true; }
        else if (lit("false")) { j.t = J::Bool; }
        else if (lit("null")) {}
        else {
            char *end = nullptr;
            j.t = J::Num;
            j.n = strtod(s.c_str() + i, &end);
            if (end == s.c_str() + i) ok = false;
            i = (size_t)(end - s.c_str());
        }
        return j;
    }
};

static void dump(const J &j, std::string &o) {
    switch (j.t) {
    case J::Null: o += "null"; break;
    case J::Bool: o += j.b ? "true" : "false"; break;
    case J::Num: {
        char b[40];
        if (j.n == (double)(long long)j.n) snprintf(b, sizeof b, "%lld", (long long)j.n);
        else snprintf(b, sizeof b, "%.17g", j.n);
        o += b;
        break;
    }
    case J::Str:
        o += '"';
        for (unsigned char c : j.s) {
            if (c == '"') o += "\\\"";
            else if (c == '\\') o += "\\\\";
            else if (c == '\n') o += "\\n";
            else if (c == '\r') o += "\\r";
            else if (c == '\t') o += "\\t";
            else if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); o += b; }
            else o += (char)c;
        }
        o += '"';
        break;
    case J::Arr:
        o += '[';
        for (size_t k = 0; k < j.a.size(); k++) { if (k) o += ','; dump(j.a[k], o); }
        o += ']';
        break;
    case J::Obj:
        o += '{';
        for (size_t k = 0; k < j.o.size(); k++) {
            if (k) o += ',';
            dump(J::str(j.o[k].first), o);
            o += ':';
            dump(j.o[k].second, o);
        }
        o += '}';
        break;
    }
}

// ---------------------------------------------------------------- Halo Map Porter's files
static fs::path app_dir() {
#ifdef _WIN32
    wchar_t p[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, p))) return fs::path(p) / L"HaloMapPorter";
#endif
    const char *h = getenv("HMP_DATA");
    return h ? fs::path(h) : fs::path(".");
}
static std::string lower(std::string s) {
    for (auto &c : s) c = (char)tolower((unsigned char)c);
    return s;
}
static std::string u8(const fs::path &p) { auto s = p.u8string(); return std::string(s.begin(), s.end()); }
static fs::path from_u8(const std::string &s) { return fs::u8path(s); }
static std::string read_file(const fs::path &p) {
    std::ifstream f(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

// The working set's names (a name a line; "pack:<name>" for a pack), as the page's names are: the map's file name.
static bool valid_name(const std::string &n) {
    if (n.empty() || n.size() > 200) return false;
    for (unsigned char c : n) if (c < 0x20 || c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') return false;
    return true;
}
static std::vector<std::string> read_working_set() {
    std::vector<std::string> v;
    std::string t = read_file(app_dir() / "working_set.txt"), l;
    for (size_t i = 0; i <= t.size(); i++) {
        if (i == t.size() || t[i] == '\n') {
            while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
            if (!l.empty() && l[0] != '#') v.push_back(l);
            l.clear();
        } else l += t[i];
    }
    return v;
}

// Each map's latest conversion, by the name of its map file (the input's and the Xbox map's): conversions.txt's
// "input\toutput" lines, newest last.
static std::map<std::string, fs::path> latest_outputs() {
    std::map<std::string, fs::path> m;
    std::string t = read_file(app_dir() / "conversions.txt"), l;
    for (size_t i = 0; i <= t.size(); i++) {
        if (i == t.size() || t[i] == '\n') {
            if (!l.empty() && l.back() == '\r') l.pop_back();
            size_t tab = l.find('\t');
            if (tab != std::string::npos) {
                const fs::path in = from_u8(l.substr(0, tab)), out = from_u8(l.substr(tab + 1));
                m[lower(u8(in.stem()))] = out;
                m[lower(u8(out.stem()))] = out;
            }
            l.clear();
        } else l += t[i];
    }
    return m;
}

static J map_status(const std::string &name, const std::map<std::string, fs::path> &outs) {
    J r = J::obj();
    r.set("map", J::str(name));
    auto it = outs.find(lower(name));
    std::error_code ec;
    if (it == outs.end() || !fs::exists(it->second, ec)) {
        r.set("converted", J::boolean(false));
        if (it != outs.end()) r.set("output", J::str(u8(it->second)));
        return r;
    }
    const fs::path map = it->second, dir = map.parent_path();
    r.set("converted", J::boolean(true));
    r.set("output", J::str(u8(map)));
    bool linked = false;
    for (auto &e : fs::directory_iterator(dir, ec))
        if (lower(u8(e.path().extension())) == ".h1ulink") linked = true;
    r.set("linked", J::boolean(linked));
    // The map card: what the Xbox's map list shows (info.txt's name, description and its map browser lines, and the
    // picture, preview.bin).
    J card = J::obj(), missing = J::arr();
    std::string nm, desc;
    mapcard::InfoLines lines;
    if (!mapcard::read_info(dir / "info.txt", nm, desc, &lines)) missing.a.push_back(J::str("info.txt"));
    else {
        if (nm.empty()) missing.a.push_back(J::str("name"));
        if (desc.find_first_not_of(" \n") == std::string::npos) missing.a.push_back(J::str("description"));
        if (lines.players.empty()) missing.a.push_back(J::str("players"));
        if (lines.gametypes.empty()) missing.a.push_back(J::str("gametypes"));
        if (lines.genres.empty()) missing.a.push_back(J::str("genres"));
        if (lines.version > 0) r.set("version", J::num(lines.version));
        card.set("name", J::str(nm));
    }
    if (!fs::exists(dir / "preview.bin", ec)) missing.a.push_back(J::str("picture"));
    card.set("ok", J::boolean(missing.a.empty()));
    card.set("missing", missing);
    r.set("card", card);
    // The showcase QC: qc.txt, which Halo Map Porter writes beside the map ("showcase\tpass|fix|unchecked|changed",
    // "showcase_note\t...").
    J sc = J::obj();
    sc.set("flythrough", J::boolean(fs::exists(dir / "showcase.txt", ec)));
    std::string q = read_file(dir / "qc.txt"), l, state = "unchecked", note;
    for (size_t i = 0; i <= q.size(); i++) {
        if (i == q.size() || q[i] == '\n') {
            if (!l.empty() && l.back() == '\r') l.pop_back();
            size_t tab = l.find('\t');
            if (tab != std::string::npos) {
                if (l.compare(0, tab, "showcase") == 0) state = l.substr(tab + 1);
                else if (l.compare(0, tab, "showcase_note") == 0) note = l.substr(tab + 1);
            }
            l.clear();
        } else l += q[i];
    }
    sc.set("qc", J::str(state));
    if (!note.empty()) sc.set("note", J::str(note));
    r.set("showcase", sc);
    return r;
}

// ---------------------------------------------------------------- the MCP server
static J read_only() {
    J a = J::obj();
    a.set("readOnlyHint", J::boolean(true));
    return a;
}
static J tool_list() {
    auto schema_names = [](const char *what) {
        J items = J::obj();
        items.set("type", J::str("string"));
        J arr = J::obj();
        arr.set("type", J::str("array")).set("items", items).set("description", J::str(what));
        return arr;
    };
    J tools = J::arr();
    {
        J props = J::obj();
        props.set("maps", schema_names("The maps picked, by their map file's name without .map (\"cliffhanger\")."));
        props.set("packs", schema_names("The map packs picked, by their folder's name."));
        J req = J::arr();
        req.a.push_back(J::str("maps"));
        J in = J::obj();
        in.set("type", J::str("object")).set("properties", props).set("required", req);
        J t = J::obj();
        t.set("name", J::str("set_working_set"))
            .set("description", J::str("Replace Halo Map Porter's working set (working_set.txt) with these maps and packs."))
            .set("inputSchema", in);
        J ann = J::obj();
        ann.set("readOnlyHint", J::boolean(false)).set("destructiveHint", J::boolean(false)).set("idempotentHint", J::boolean(true));
        t.set("annotations", ann);
        tools.a.push_back(t);
    }
    {
        J in = J::obj();
        in.set("type", J::str("object")).set("properties", J::obj());
        J t = J::obj();
        t.set("name", J::str("get_working_set")).set("description", J::str("Halo Map Porter's working set: its maps and packs.")).set("inputSchema", in);
        t.set("annotations", read_only());
        tools.a.push_back(t);
    }
    {
        J props = J::obj();
        props.set("maps", schema_names("Maps by their map file's name without .map."));
        J req = J::arr();
        req.a.push_back(J::str("maps"));
        J in = J::obj();
        in.set("type", J::str("object")).set("properties", props).set("required", req);
        J t = J::obj();
        t.set("name", J::str("map_status"))
            .set("description", J::str("Each map's latest Halo Map Porter conversion: converted, linked, its map card (what's missing), "
                                       "its showcase QC (pass, fix, unchecked, changed), its version."))
            .set("inputSchema", in);
        t.set("annotations", read_only());
        tools.a.push_back(t);
    }
    J r = J::obj();
    r.set("tools", tools);
    return r;
}

static J text_result(const J &payload, bool error = false) {
    std::string s;
    dump(payload, s);
    J c = J::obj();
    c.set("type", J::str("text")).set("text", J::str(s));
    J content = J::arr();
    content.a.push_back(c);
    J r = J::obj();
    r.set("content", content);
    if (payload.t == J::Obj) r.set("structuredContent", payload);
    if (error) r.set("isError", J::boolean(true));
    return r;
}

static J call_tool(const std::string &name, const J *args) {
    auto names = [&](const char *k, std::vector<std::string> &out) {
        const J *v = args ? args->get(k) : nullptr;
        if (!v) return true;
        if (v->t != J::Arr) return false;
        for (auto &e : v->a) {
            if (e.t != J::Str || !valid_name(e.s)) return false;
            out.push_back(e.s);
        }
        return true;
    };
    if (name == "set_working_set") {
        std::vector<std::string> maps, packs;
        if (!names("maps", maps) || !names("packs", packs) || maps.size() + packs.size() > 5000)
            return text_result(J::str("maps and packs must be lists of names (no slashes, colons or the like)"), true);
        std::error_code ec;
        fs::create_directories(app_dir(), ec);
        const fs::path p = app_dir() / "working_set.txt", tmp = app_dir() / "working_set.txt.new";
        {
            std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
            f << "# Halo Map Porter working set: the maps picked on the H1U Map Releases page (written by its local helper).\r\n";
            for (auto &m : maps) f << m << "\r\n";
            for (auto &k : packs) f << "pack:" << k << "\r\n";
            if (!f) return text_result(J::str("working_set.txt couldn't be written"), true);
        }
        fs::rename(tmp, p, ec);
        if (ec) return text_result(J::str("working_set.txt couldn't be written"), true);
        J r = J::obj();
        r.set("maps", J::num((double)maps.size())).set("packs", J::num((double)packs.size()));
        return text_result(r);
    }
    if (name == "get_working_set") {
        J maps = J::arr(), packs = J::arr();
        for (auto &l : read_working_set()) {
            if (lower(l.substr(0, 5)) == "pack:") packs.a.push_back(J::str(l.substr(5)));
            else maps.a.push_back(J::str(l));
        }
        J r = J::obj();
        r.set("maps", maps).set("packs", packs);
        return text_result(r);
    }
    if (name == "map_status") {
        std::vector<std::string> maps;
        if (!names("maps", maps) || maps.size() > 5000) return text_result(J::str("maps must be a list of names"), true);
        const auto outs = latest_outputs();
        J list = J::arr();
        for (auto &m : maps) list.a.push_back(map_status(m, outs));
        J r = J::obj();
        r.set("maps", list);
        return text_result(r);
    }
    return text_result(J::str("no such tool: " + name), true);
}

static void send(const J &msg) {
    std::string s;
    dump(msg, s);
    s += '\n';
    fwrite(s.data(), 1, s.size(), stdout);
    fflush(stdout);
}

int main() {
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
#endif
    std::string line;
    while (std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.find_first_not_of(" \t") == std::string::npos) continue;
        Parser p(line);
        J req = p.value();
        if (!p.ok || req.t != J::Obj) {
            J e = J::obj(), err = J::obj();
            err.set("code", J::num(-32700)).set("message", J::str("parse error"));
            e.set("jsonrpc", J::str("2.0")).set("id", J()).set("error", err);
            send(e);
            continue;
        }
        const J *method = req.get("method"), *id = req.get("id"), *params = req.get("params");
        if (!method || method->t != J::Str) continue;
        if (!id) continue;   // (a notification: nothing to answer)
        J res;
        bool have = true;
        const std::string m = method->s;
        if (m == "initialize") {
            res = J::obj();
            const J *pv = params ? params->get("protocolVersion") : nullptr;
            J caps = J::obj(), tools = J::obj(), info = J::obj();
            caps.set("tools", tools);
            info.set("name", J::str("hmp")).set("version", J::str(kVersion));
            res.set("protocolVersion", pv && pv->t == J::Str ? *pv : J::str("2025-06-18"))
                .set("capabilities", caps)
                .set("serverInfo", info)
                .set("instructions", J::str("Halo Map Porter's working set and each map's state (converted, linked, map card, showcase QC)."));
        } else if (m == "ping") res = J::obj();
        else if (m == "tools/list") res = tool_list();
        else if (m == "tools/call") {
            const J *n = params ? params->get("name") : nullptr;
            res = call_tool(n && n->t == J::Str ? n->s : "", params ? params->get("arguments") : nullptr);
        } else if (m == "resources/list") { res = J::obj(); res.set("resources", J::arr()); }
        else if (m == "prompts/list") { res = J::obj(); res.set("prompts", J::arr()); }
        else have = false;
        J out = J::obj();
        out.set("jsonrpc", J::str("2.0")).set("id", *id);
        if (have) out.set("result", res);
        else {
            J err = J::obj();
            err.set("code", J::num(-32601)).set("message", J::str("method not found: " + m));
            out.set("error", err);
        }
        send(out);
    }
    return 0;
}
