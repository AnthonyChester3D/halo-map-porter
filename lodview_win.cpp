// Halo Map Porter - the "LODs" window (see lodview_win.hpp)
#include "lodview_win.hpp"
#include "dark.hpp"

#include <commctrl.h>
#include <shellapi.h>

#include <algorithm>
#include <cstdio>
#include <cwctype>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "core.hpp"
#include "lod.hpp"
#include "modelview_win.hpp"

namespace lodui {
using namespace porter;

namespace {

enum { IDC_INTRO = 400, IDC_FILTER_LBL, IDC_FILTER, IDC_LIST, IDC_VIEW, IDC_LEVEL0, IDC_LEVEL4 = IDC_LEVEL0 + 4, IDC_WIRE,
       IDC_ASMADE, IDC_ABOUT, IDC_LIBRARY, IDC_CLOSE, IDC_SHOW_MODEL, IDC_SHOW_COLL, IDC_SHOW_COLL_MADE, IDC_GROUP, IDC_HIDE_UNUSED,
       IDC_LODS_LBL, IDC_LODS, IDC_MED_LBL, IDC_MED, IDC_LOW_LBL, IDC_LOW, IDC_TRIS_LBL, IDC_TOP_LBL, IDC_TOP, IDC_TOPN,
       IDC_TOPN_LBL, IDC_STATUS, IDC_AGAIN, IDC_REDO, IDC_CARDS_LBL, IDC_CARDS, IDC_CARDSN, IDC_CARDSN_LBL, IDC_PIECES_LBL, IDC_PIECES, IDC_PIECESN,
       IDC_PIECESN_LBL, IDC_THISMAP };

const UINT WM_UPDATED = WM_APP + 41;   // (the update's thread: done; lParam a Result*)
const UINT WM_REDONE = WM_APP + 42;    // ("Make it again"'s thread: done; lParam a Result*)

struct State {
    HWND wnd = nullptr, list = nullptr, view = nullptr, tips = nullptr;
    fs::path file;                // the LodView shown
    std::function<Result()> update;   // "Update the map" (runs on a thread of its own)
    std::function<Result(const std::string &)> redo;   // "Make it again" (the same)
    bool built = true;            // the map has been built (else "Build the map")
    bool updating = false;
    int dpi = 96;
    HFONT font = nullptr, bold = nullptr;
    bool done = false, again = false;
    LodView v;
    fs::path library;
    int model = -1;               // the model shown
    std::vector<int> levels;      // its drawings, most detailed first (each one's first level, tag order)
    int level = 0;                // the drawing shown (index in `levels`)
    int show = 0;                 // 0 the model, 1 its collision as converted, 2 its collision as the map made it
    std::vector<int> rows;        // the list's models (index in v.models), as shown: filtered and sorted
    int filter = 0;               // 0 every model, 1 those made without lower-detail versions, 2 those this conversion changed
    int sort_col = 3;             // sorted by this column (3: most detailed triangles), heaviest first
    bool sort_up = false;
    bool loading = false;         // filling in the choice controls (not a change to save)
    lod::Choice saved;            // the shown model's choice, as saved
};
State *St = nullptr;
bool g_hide_unused = true;   // "Hide unused assets" (kept while the app runs)

int S(int v) { return MulDiv(v, St->dpi, 96); }
HWND item(int id) { return GetDlgItem(St->wnd, id); }
std::wstring W(const std::string &s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
std::wstring thousands(long long n) {
    std::wstring s = std::to_wstring(n);
    for (int i = (int)s.size() - 3; i > 0; i -= 3) s.insert((size_t)i, L",");
    return s;
}
const wchar_t *kind_text(char k) {
    return k == 'v' ? L"Vehicle" : k == 'w' ? L"Weapon or item" : k == 'b' ? L"Character" : k == 'f' ? L"First person" : L"Scenery";
}
bool lod_changed(const LodView::Model &m) { return !m.change.empty() || m.trimmed_from > 0; }   // (not only its collision)
std::wstring change_short(const LodView::Model &m) {   // (for the list)
    std::wstring t = m.change.empty() ? L"" : m.change == "made" ? L"Made" : m.change == "library" ? L"From the LOD library"
                     : m.change == "stock" ? L"Distances (stock)" : m.change == "trimmed" ? L"" : L"Switch distances";
    if (m.undone) t += L", taken out";
    if (m.trimmed_from > 0) t = t.empty() ? L"Trimmed" : L"Trimmed; " + t;
    if (!m.collision.empty()) t = t.empty() ? L"Collision" : t + L"; collision";
    return t.empty() ? L"As made" : t;
}
std::wstring change_text(const LodView::Model &m) {
    std::wstring t = m.change.empty()        ? L""
                     : m.change == "made"    ? L"Lower-detail versions made"
                     : m.change == "library" ? L"Lower-detail versions (from the LOD library)"
                     : m.change == "stock"   ? L"Switch distances (stock model)"
                     : m.change == "trimmed" ? L""
                                             : L"Switch distances for its own";
    if (m.undone) t += L", taken out again";
    if (m.trimmed_from > 0) {
        std::wstring trim = L"Most detailed version trimmed for the Xbox (" + thousands(m.trimmed_from) + L" triangles as made)";
        t = t.empty() ? trim : trim + L"; " + (wchar_t)towlower(t[0]) + t.substr(1);
    }
    return t;
}
const wchar_t *level_name(int tag_level) {
    static const wchar_t *n[5] = {L"Most detailed", L"High", L"Medium", L"Low", L"Lowest"};
    return n[std::clamp(tag_level, 0, 4)];
}
int triangles(int preview) { return preview >= 0 && preview < (int)St->v.previews.size() ? St->v.previews[preview].triangles() : 0; }

// Where the game switches to a level: the model's on-screen size (pixels across, on the Xbox's 480 lines with Halo's
// field of view) is 457 x its diameter / its distance, so the switch at `px` pixels is that far away. 1 unit = 10 ft.
std::wstring distance(const LodView::Model &m, double px) {
    if (px <= 0 || m.radius <= 0) return L"";
    double units = 457.0 * 2 * m.radius / px, metres = units * 3.048, feet = units * 10;
    wchar_t b[64];
    swprintf(b, 64, L"about %.0f m (%.0f ft)", metres, feet);
    return b;
}

lod::Settings lib() {
    lod::Settings s;
    s.library = St->library;
    s.map = St->v.map_key;
    return s;
}
bool is_stock(const LodView::Model &m) { return m.stock || m.change == "stock"; }   // (Bungie's: only its levels of detail)
std::wstring kind_label(const LodView::Model &m) {   // (for the list)
    if (!is_stock(m)) return kind_text(m.kind);
    std::wstring k = kind_text(m.kind);
    k[0] = (wchar_t)towlower(k[0]);
    return L"Bungie's " + k;
}

// A model's choice, short (the list's "Your choice"; empty: automatic).
std::wstring choice_short(const LodView::Model &m) {
    if (St->library.empty()) return L"";
    lod::Choice c = lod::choice(lib(), m.tag, m.name);
    if (c.skip && !c.chosen) return L"As made (skip.txt)";
    std::wstring t;
    if (c.lods == 'n') t = L"No LODs";
    else if (c.lods == 'm')
        t = c.medium > 0 || c.low > 0 ? L"LODs " + (c.medium > 0 ? thousands(c.medium) : L"auto") + L" / " +
                                            (c.low > 0 ? thousands(c.low) : L"auto")
                                      : L"LODs";
    if (c.top == 'k') t += (t.empty() ? L"" : L", ") + std::wstring(L"top as made");
    else if (c.top == 't') t += std::wstring(t.empty() ? L"" : L", ") + L"top " + thousands(c.top_triangles);
    if (c.cards == 0) t += std::wstring(t.empty() ? L"" : L", ") + L"every leaf card";
    else if (c.cards >= 100) t += std::wstring(t.empty() ? L"" : L", ") + L"Bungie's most cards";
    else if (c.cards > 0) t += std::wstring(t.empty() ? L"" : L", ") + std::to_wstring(c.cards) + L"% fewer cards";
    if (c.pieces > 0) t += std::wstring(t.empty() ? L"" : L", ") + L"pieces under " + std::to_wstring(c.pieces) + L"%";
    return t;
}

void status(const std::wstring &t) { SetWindowTextW(item(IDC_STATUS), t.c_str()); }

int number(int id) {
    wchar_t b[32] = {};
    GetWindowTextW(item(id), b, 32);
    return std::max(0, _wtoi(b));
}

// The choice as the controls have it.
lod::Choice read_choice() {
    lod::Choice c;
    int li = (int)SendMessageW(item(IDC_LODS), CB_GETCURSEL, 0, 0), ti = (int)SendMessageW(item(IDC_TOP), CB_GETCURSEL, 0, 0);
    c.lods = li == 1 ? 'm' : li == 2 ? 'n' : 'a';
    if (c.lods == 'm') {
        c.medium = number(IDC_MED);
        c.low = number(IDC_LOW);
    }
    c.top = ti == 1 ? 'k' : ti == 2 ? 't' : 'a';
    if (c.top == 't') c.top_triangles = number(IDC_TOPN);
    if (c.top == 't' && c.top_triangles <= 0) c.top = St->saved.top == 't' ? 'a' : St->saved.top;   // (no number yet)
    int ci = (int)SendMessageW(item(IDC_CARDS), CB_GETCURSEL, 0, 0);
    c.cards = ci == 1 ? 0 : ci == 2 ? std::min(90, number(IDC_CARDSN)) : ci == 3 ? 100 : -1;
    if (ci == 2 && c.cards <= 0) c.cards = St->saved.cards < 100 ? St->saved.cards : -1;   // (no number yet)
    c.pieces = SendMessageW(item(IDC_PIECES), CB_GETCURSEL, 0, 0) == 1 ? std::min(50, number(IDC_PIECESN)) : 0;
    if (SendMessageW(item(IDC_PIECES), CB_GETCURSEL, 0, 0) == 1 && c.pieces <= 0) c.pieces = St->saved.pieces;
    c.skip = St->saved.skip;
    c.this_map = !St->v.map_key.empty() && SendMessageW(item(IDC_THISMAP), BM_GETCHECK, 0, 0) == BST_CHECKED;
    return c;
}
bool same(const lod::Choice &a, const lod::Choice &b) {
    return a.lods == b.lods && a.top == b.top && (a.lods != 'm' || (a.medium == b.medium && a.low == b.low)) &&
           (a.top != 't' || a.top_triangles == b.top_triangles) && a.cards == b.cards && a.pieces == b.pieces &&
           a.this_map == b.this_map;
}

// Which choice controls apply to the model shown.
void enable_choice() {
    const LodView::Model *m = St->model >= 0 ? &St->v.models[St->model] : nullptr;
    bool any = m && !St->library.empty(), fp = m && m->kind == 'f', stock = m && is_stock(*m);
    int li = (int)SendMessageW(item(IDC_LODS), CB_GETCURSEL, 0, 0), ti = (int)SendMessageW(item(IDC_TOP), CB_GETCURSEL, 0, 0);
    bool lods = any && !fp, make = lods && li == 1, top = any;   // (Bungie's too: trimmed only by your choice)
    for (int id : {IDC_LODS_LBL, IDC_LODS}) EnableWindow(item(id), lods);
    for (int id : {IDC_MED_LBL, IDC_MED, IDC_LOW_LBL, IDC_LOW, IDC_TRIS_LBL}) EnableWindow(item(id), make);
    for (int id : {IDC_TOP_LBL, IDC_TOP}) EnableWindow(item(id), top);
    EnableWindow(item(IDC_TOPN), top && ti == 2);
    EnableWindow(item(IDC_TOPN_LBL), top);
    // (leaf cards: a model that has some; not a first-person one)
    bool cards = any && !fp && m->cards >= 2;
    int ci = (int)SendMessageW(item(IDC_CARDS), CB_GETCURSEL, 0, 0);
    for (int id : {IDC_CARDS_LBL, IDC_CARDS, IDC_CARDSN_LBL}) EnableWindow(item(id), cards);
    EnableWindow(item(IDC_CARDSN), cards && ci == 2);
    bool pieces = any && !fp;
    for (int id : {IDC_PIECES_LBL, IDC_PIECES, IDC_PIECESN_LBL}) EnableWindow(item(id), pieces);
    EnableWindow(item(IDC_THISMAP), any && !St->v.map_key.empty());
    EnableWindow(item(IDC_PIECESN), pieces && SendMessageW(item(IDC_PIECES), CB_GETCURSEL, 0, 0) == 1);
    EnableWindow(item(IDC_REDO), m && (bool)St->redo && !St->updating && (lods || top));
}

int top_triangles(const LodView::Model &m);

// The shown model's choice into the controls.
void load_choice() {
    St->loading = true;
    const LodView::Model *m = St->model >= 0 ? &St->v.models[St->model] : nullptr;
    lod::Choice c = m && !St->library.empty() ? lod::choice(lib(), m->tag, m->name) : lod::Choice();
    // (a model with no choice yet: what's chosen now is for this map only, unless unticked)
    if (!c.chosen && !St->v.map_key.empty()) c.this_map = true;
    St->saved = c;
    SendMessageW(item(IDC_THISMAP), BM_SETCHECK, c.this_map ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(item(IDC_LODS), CB_SETCURSEL, c.lods == 'm' ? 1 : c.lods == 'n' ? 2 : 0, 0);
    SendMessageW(item(IDC_TOP), CB_SETCURSEL, c.top == 'k' ? 1 : c.top == 't' ? 2 : 0, 0);
    SetWindowTextW(item(IDC_MED), c.lods == 'm' && c.medium > 0 ? std::to_wstring(c.medium).c_str() : L"");
    SetWindowTextW(item(IDC_LOW), c.lods == 'm' && c.low > 0 ? std::to_wstring(c.low).c_str() : L"");
    SetWindowTextW(item(IDC_TOPN), c.top == 't' ? std::to_wstring(c.top_triangles).c_str() : L"");
    SendMessageW(item(IDC_CARDS), CB_SETCURSEL, c.cards == 0 ? 1 : c.cards >= 100 ? 3 : c.cards > 0 ? 2 : 0, 0);
    SetWindowTextW(item(IDC_CARDSN), c.cards > 0 && c.cards < 100 ? std::to_wstring(c.cards).c_str() : L"");
    SendMessageW(item(IDC_PIECES), CB_SETCURSEL, c.pieces > 0 ? 1 : 0, 0);
    SetWindowTextW(item(IDC_PIECESN), c.pieces > 0 ? std::to_wstring(c.pieces).c_str() : L"");
    {
        std::wstring cl = L"% of them";
        if (m && m->cards >= 2) {
            cl += L" (" + thousands(m->cards) + L" cards as made, " + thousands(m->card_triangles) + L" of its " +
                  thousands(m->trimmed_from > 0 ? m->trimmed_from : top_triangles(*m)) + L" triangles";
            if (m->cards_taken > 0) cl += L"; " + thousands(m->cards_taken) + L" taken out";
            cl += L")";
        } else if (m) {
            cl += L" (it has no leaf cards)";
        }
        SetWindowTextW(item(IDC_CARDSN_LBL), cl.c_str());
    }
    std::wstring g = m ? L"What every conversion does with " + W(m->name) + L" from now on (on any map that uses it)"
                       : L"What every conversion does with the model, from now on";
    SetWindowTextW(item(IDC_GROUP), g.c_str());
    std::wstring tl = L"triangles";
    if (m && m->density > 0) tl += L" (what Bungie's models of its kind and size have: " + thousands(m->density) + L")";
    SetWindowTextW(item(IDC_TOPN_LBL), tl.c_str());
    St->loading = false;
    enable_choice();
}

// The list row showing model `i` (-1: not shown).
int row_of(int i) {
    for (size_t r = 0; r < St->rows.size(); r++)
        if (St->rows[r] == i) return (int)r;
    return -1;
}

// The controls' choice, saved when it changed (choices.txt in the LOD library).
void save_choice() {
    if (St->loading || St->model < 0 || St->library.empty()) return;
    const LodView::Model &m = St->v.models[St->model];
    lod::Choice c = read_choice();
    if (same(c, St->saved)) return;
    if (!lod::set_choice(lib(), m.tag, c, m.name + " (" + St->v.map_name + ")")) {
        status(L"Couldn't write choices.txt in the LOD library folder.");
        return;
    }
    St->saved = lod::choice(lib(), m.tag, m.name);
    if (int r = row_of(St->model); r >= 0) {
        std::wstring t = choice_short(m);
        ListView_SetItemText(St->list, r, 6, (LPWSTR)t.c_str());
    }
    std::wstring t = L"Saved for " + W(m.name) + L". " +
                     (St->redo ? L"\"Make it again\" shows it now; " : L"") +
                     (St->built ? L"converting the map again puts it in the map." : L"\"Build the map\" puts it in the map.");
    int top = triangles(m.level[0]);
    if (m.trimmed_from > 0) top = m.trimmed_from;
    if (c.lods == 'm' && m.had_lods) t += L" Its own lower-detail versions are replaced by ones the app makes.";
    if (c.lods == 'm' && c.medium > 0 && top > 0 && c.medium >= top)
        t += L" Medium has to be fewer triangles than the most detailed version (" + thousands(top) + L") to be made.";
    else if (c.lods == 'm' && c.low > 0 && c.medium > 0 && c.low >= c.medium)
        t += L" Low has to be fewer triangles than medium to be made.";
    status(t);
}

void show_level(int k) {
    for (int i = 0; i < 3; i++) SendMessageW(item(IDC_SHOW_MODEL + i), BM_SETCHECK, i == St->show ? BST_CHECKED : BST_UNCHECKED, 0);
    for (int i = 0; i < 5; i++) EnableWindow(item(IDC_LEVEL0 + i), St->show == 0);
    if (St->model >= 0 && St->show > 0) {   // its collision, as converted or as made
        const LodView::Model &m = St->v.models[St->model];
        int p = St->show == 1 ? m.coll_now : m.coll_made;
        EnableWindow(item(IDC_ASMADE), FALSE);
        modelview::show(St->view, p >= 0 ? &St->v.previews[p] : nullptr, L"No drawing of its collision.", true);
        // (as converted and as made in the same place and size: switching shows only what changed)
        int f = m.coll_made >= 0 ? m.coll_made : p;
        modelview::set_frame(St->view, f >= 0 ? &St->v.previews[f] : nullptr);
        return;
    }
    if (St->model < 0 || k < 0 || k >= (int)St->levels.size()) {
        modelview::show(St->view, nullptr, L"Click a model to see it here.");
        EnableWindow(item(IDC_ASMADE), FALSE);
        return;
    }
    St->level = k;
    const LodView::Model &m = St->v.models[St->model];
    int p = m.level[St->levels[k]];
    // A trimmed model's most detailed level can be shown as the map made it, to compare.
    bool can = k == 0 && m.as_made >= 0;
    EnableWindow(item(IDC_ASMADE), can);
    if (can && SendMessageW(item(IDC_ASMADE), BM_GETCHECK, 0, 0) == BST_CHECKED) p = m.as_made;
    modelview::show(St->view, p >= 0 ? &St->v.previews[p] : nullptr, L"No drawing of this level.", true);
    // Every level, and the most detailed as the map made it, in the same place and size (the map's own version's, or
    // the most detailed level's): switching between them shows only what changed.
    int f = m.as_made >= 0 ? m.as_made : m.level[St->levels[0]];
    modelview::set_frame(St->view, f >= 0 ? &St->v.previews[f] : nullptr);
    for (int i = 0; i < 5; i++) SendMessageW(item(IDC_LEVEL0 + i), BM_SETCHECK, i == k ? BST_CHECKED : BST_UNCHECKED, 0);
}

void select_model(int i) {
    St->model = i;
    St->levels.clear();
    for (int i2 = 0; i2 < 5; i2++) ShowWindow(item(IDC_LEVEL0 + i2), SW_HIDE);
    if (i < 0 || i >= (int)St->v.models.size()) {
        St->model = -1;
        St->show = 0;
        for (int k = 0; k < 3; k++) EnableWindow(item(IDC_SHOW_MODEL + k), FALSE);
        show_level(-1);
        SetWindowTextW(item(IDC_ABOUT), L"");
        load_choice();
        return;
    }
    const LodView::Model &m = St->v.models[i];
    std::vector<int> seen;
    for (int lv = 0; lv < 5; lv++) {
        int p = m.level[lv];
        if (p < 0 || std::find(seen.begin(), seen.end(), p) != seen.end()) continue;
        seen.push_back(p);
        St->levels.push_back(lv);
    }
    for (size_t k = 0; k < St->levels.size() && k < 5; k++) {
        SetWindowTextW(item(IDC_LEVEL0 + (int)k), level_name(St->levels[k]));
        ShowWindow(item(IDC_LEVEL0 + (int)k), SW_SHOW);
    }
    // A new model starts at the usual view, at its most detailed level (or its collision, if that's what was shown
    // and it has one).
    bool coll = !m.collision.empty();
    for (int k = 0; k < 3; k++) EnableWindow(item(IDC_SHOW_MODEL + k), coll);
    if (!coll) St->show = 0;
    modelview::show(St->view, nullptr, L"");
    show_level(0);

    std::wstring t = W(m.name) + L": " + kind_label(m);
    if (m.placed) t += L", " + std::to_wstring(m.placed) + L" on the map";
    if (is_stock(m)) t += L" (the map gets an edited copy; your Xbox tags stay as they are)";
    if (std::wstring c = change_text(m); !c.empty()) t += L"\r\n" + c + L".";
    if (!m.note.empty()) {
        std::wstring n = W(m.note);
        n[0] = (wchar_t)towupper(n[0]);
        t += L"\r\n" + n + L".";
    }
    if (coll) t += L"\r\nCollision: " + W(m.collision);
    if (m.undone) t += L" The map didn't fit the Xbox with them, so the map you got doesn't have them.";
    // When each one is drawn: a level is used once the model is smaller on screen than the switch distance of
    // the level above it (tag order: super high, high, medium, low, super low).
    auto tris = [&](int lv) { return L" (" + thousands(triangles(m.level[lv])) + L" triangles)"; };
    if (St->levels.size() > 1) {
        t += L"\r\n" + std::wstring(level_name(St->levels[0])) + tris(St->levels[0]) + L" up close";
        for (size_t k = 1; k < St->levels.size(); k++) {
            int lv = St->levels[k];
            std::wstring d = distance(m, m.cutoffs[lv - 1]), name = level_name(lv);
            if (!name.empty()) name[0] = (wchar_t)towlower(name[0]);
            t += L"; " + name + tris(lv) + (d.empty() ? L"" : L" from " + d + L" away");
        }
        t += L".";
    } else if (!St->levels.empty()) {
        t += L"\r\nOne level" + tris(St->levels[0]) + L".";
    }
    if (m.cutoffs[4] > 0) t += L" Not drawn at all from " + distance(m, m.cutoffs[4]) + L".";
    if (m.as_made >= 0) t += L" Tick \"As the map made it\" to compare its most detailed level with the original.";
    SetWindowTextW(item(IDC_ABOUT), t.c_str());
    if (!St->library.empty()) status(L"");
    load_choice();
}

// Its most detailed triangles as the conversion left it, and each level's.
int top_triangles(const LodView::Model &m) { return triangles(m.level[0]); }
std::wstring level_triangles(const LodView::Model &m) {
    std::wstring tris;
    std::vector<int> seen;
    for (int p : m.level) {
        if (p < 0 || std::find(seen.begin(), seen.end(), p) != seen.end()) continue;
        seen.push_back(p);
        tris += (tris.empty() ? L"" : L" > ") + thousands(triangles(p));
    }
    return tris;
}

// "Hide unused assets (N)": greyed when there are none.
void count_unused() {
    int unused = 0;
    for (auto &m : St->v.models) unused += m.unused;
    SetWindowTextW(item(IDC_HIDE_UNUSED), (L"Hide unused assets (" + std::to_wstring(unused) + L")").c_str());
    EnableWindow(item(IDC_HIDE_UNUSED), unused > 0);
}

bool shown_by_filter(const LodView::Model &m) {
    if (g_hide_unused && m.unused) return false;
    if (St->filter == 1) return !m.had_lods && m.kind != 'f';
    if (St->filter == 2) return lod_changed(m) || !m.collision.empty();
    return true;
}

void fill_list() {
    HWND l = St->list;
    SendMessageW(l, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(l);
    St->rows.clear();
    for (size_t i = 0; i < St->v.models.size(); i++)
        if (shown_by_filter(St->v.models[i])) St->rows.push_back((int)i);
    std::vector<std::wstring> choice(St->v.models.size());
    for (int i : St->rows) choice[i] = choice_short(St->v.models[i]);
    auto key_less = [&](int a, int b) {
        const LodView::Model &x = St->v.models[a], &y = St->v.models[b];
        switch (St->sort_col) {
        case 0: return _wcsicmp(W(x.name).c_str(), W(y.name).c_str()) < 0;
        case 1: return kind_label(x) < kind_label(y);
        case 2: return change_short(x) < change_short(y);
        case 4: return x.density < y.density;
        case 5: return x.placed < y.placed;
        case 6: return choice[a] < choice[b];
        default: return top_triangles(x) < top_triangles(y);
        }
    };
    std::stable_sort(St->rows.begin(), St->rows.end(), [&](int a, int b) { return St->sort_up ? key_less(a, b) : key_less(b, a); });
    for (size_t r = 0; r < St->rows.size(); r++) {
        int i = St->rows[r];
        const LodView::Model &m = St->v.models[i];
        LVITEMW lv{};
        lv.mask = LVIF_TEXT | LVIF_PARAM;
        lv.iItem = (int)r;
        std::wstring name = W(m.name);
        lv.pszText = (LPWSTR)name.c_str();
        lv.lParam = (LPARAM)i;
        int row = ListView_InsertItem(l, &lv);
        std::wstring kind = kind_label(m), change = change_short(m), tris = level_triangles(m),
                     target = m.density > 0 ? thousands(m.density) : L"", placed = m.placed ? std::to_wstring(m.placed) : L"";
        ListView_SetItemText(l, row, 1, (LPWSTR)kind.c_str());
        ListView_SetItemText(l, row, 2, (LPWSTR)change.c_str());
        ListView_SetItemText(l, row, 3, (LPWSTR)tris.c_str());
        ListView_SetItemText(l, row, 4, (LPWSTR)target.c_str());
        ListView_SetItemText(l, row, 5, (LPWSTR)placed.c_str());
        ListView_SetItemText(l, row, 6, (LPWSTR)choice[i].c_str());
    }
    SendMessageW(l, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(l, nullptr, TRUE);
    // the model shown stays selected when it's still listed
    int r = row_of(St->model);
    if (r >= 0) {
        ListView_SetItemState(l, r, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(l, r, FALSE);
    } else if (!St->rows.empty()) {
        ListView_SetItemState(l, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    } else {
        select_model(-1);
    }
}

void close_window(bool again) {
    if (St->updating) return;   // (the update finishes first)
    save_choice();
    St->again = again;
    St->done = true;
}

// While the map is updated: nothing to change.
void enable_all(bool on) {
    for (int id : {IDC_LIST, IDC_FILTER, IDC_AGAIN, IDC_CLOSE, IDC_LIBRARY}) EnableWindow(item(id), on);
    if (on) enable_choice();
    else
        for (int id : {IDC_LODS, IDC_MED, IDC_LOW, IDC_TOP, IDC_TOPN, IDC_CARDS, IDC_CARDSN, IDC_PIECES, IDC_PIECESN, IDC_REDO})
            EnableWindow(item(id), FALSE);
}

// "Update the map": the choices saved, then the map's models done again and the map built again (core.hpp
// update_xbox_models) on a thread; the list shows the result when it's done.
void start_update() {
    if (St->updating) return;
    save_choice();
    if (!St->update) {   // (only the models were prepared: the main window converts the map, with the choices)
        if (!St->built) close_window(true);
        return;
    }
    St->updating = true;
    enable_all(false);
    status(St->built ? L"Updating the map: the models' levels of detail and trims, then the build..."
                     : L"Building the map: the models' levels of detail and trims, then the build...");
    HWND wnd = St->wnd;
    std::function<Result()> fn = St->update;
    std::thread([wnd, fn] {
        ULONG guarantee = 64 * 1024;
        SetThreadStackGuarantee(&guarantee);
        Result *r = new Result();
        try {
            *r = fn();
        } catch (const std::exception &e) {
            r->ok = false;
            r->error = std::string("it stopped on an error: ") + e.what();
        }
        if (!PostMessageW(wnd, WM_UPDATED, 0, (LPARAM)r)) delete r;
    }).detach();
}

// The list again, from the window's file (or `file`), the same model shown.
void reload(const fs::path &file) {
    std::string shown = St->model >= 0 ? St->v.models[St->model].tag : std::string();
    render::View view = modelview::get_view(St->view);   // (the same model again: turned and zoomed as it was)
    LodView v;
    if (!load_lod_view(v, file.empty() ? St->file : file)) return;
    select_model(-1);   // (nothing drawn from the old one)
    St->v = std::move(v);
    int keep = -1;
    for (size_t i = 0; i < St->v.models.size(); i++)
        if (St->v.models[i].tag == shown) keep = (int)i;
    St->model = keep;
    count_unused();
    fill_list();
    if (keep >= 0) {
        select_model(keep);
        modelview::set_view(St->view, view);
    }
}

void finish_update(Result *res) {
    std::unique_ptr<Result> r(res);
    St->updating = false;
    enable_all(true);
    if (!r->ok && r->lods.empty()) {
        std::wstring e = W(r->error);
        if (e.find(L"convert the map again") != std::wstring::npos &&
            MessageBoxW(St->wnd, (e + L"\n\nConvert it again now?").c_str(), L"Halo Map Porter", MB_YESNO | MB_ICONQUESTION) == IDYES) {
            close_window(true);
            return;
        }
        status(L"Not updated: " + e);
        return;
    }
    reload(r->lods);
    std::wstring t = r->ok ? (St->built ? L"Updated the map" : L"Built the map") : L"The map didn't build: " + W(r->error);
    if (r->ok) St->built = true;
    if (St->built) ShowWindow(item(IDC_AGAIN), SW_HIDE);   // (built: Convert on the main window builds it again)
    if (r->ok && !r->memory.empty()) t += L" (" + W(r->memory) + L")";
    status(t + L".");
}

// "Make it again": the shown model's choice saved, then that model alone done again on the conversion's tags (core.hpp
// redo_model_lods) on a thread, and its levels drawn again. The map isn't built.
void start_redo() {
    if (St->updating || St->model < 0 || !St->redo) return;
    save_choice();
    St->updating = true;
    enable_all(false);
    const LodView::Model &m = St->v.models[St->model];
    status(L"Making " + W(m.name) + L" again with its choice...");
    HWND wnd = St->wnd;
    std::function<Result(const std::string &)> fn = St->redo;
    std::string tag = m.tag;
    std::thread([wnd, fn, tag] {
        ULONG guarantee = 64 * 1024;   // (room left to write down a stack overflow)
        SetThreadStackGuarantee(&guarantee);
        Result *r = new Result();
        try {
            *r = fn(tag);
        } catch (const std::exception &e) {
            r->ok = false;
            r->error = std::string("it stopped on an error: ") + e.what();
        }
        if (!PostMessageW(wnd, WM_REDONE, 0, (LPARAM)r)) delete r;
    }).detach();
}

void finish_redo(Result *res) {
    std::unique_ptr<Result> r(res);
    St->updating = false;
    enable_all(true);
    if (!r->ok) {
        std::wstring e = W(r->error);
        if (e.find(L"convert the map again") != std::wstring::npos &&
            MessageBoxW(St->wnd, (e + L"\n\nConvert it again now?").c_str(), L"Halo Map Porter", MB_YESNO | MB_ICONQUESTION) == IDYES) {
            close_window(true);
            return;
        }
        status(L"Not made again: " + e);
        return;
    }
    std::string name = St->model >= 0 ? St->v.models[St->model].name : std::string();
    reload(r->lods);
    status(L"Made " + W(name) + L" again: its levels above. Not in the map yet: " +
           (St->built ? L"converting the map again puts every model's choice in it."
                      : L"\"Build the map\" puts every model's choice in it."));
}

LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wp;
        SetBkMode(dc, TRANSPARENT);
        if (!IsWindowEnabled((HWND)lp)) SetTextColor(dc, dark::syscolor(COLOR_GRAYTEXT));
        return (LRESULT)dark::sysbrush(COLOR_WINDOW);
    }
    case WM_NOTIFY: {
        NMHDR *n = (NMHDR *)lp;
        if (n->idFrom == IDC_LIST && n->code == LVN_ITEMCHANGED) {
            NMLISTVIEW *v = (NMLISTVIEW *)lp;
            if ((v->uChanged & LVIF_STATE) && (v->uNewState & LVIS_SELECTED) && !(v->uOldState & LVIS_SELECTED) &&
                (int)v->lParam != St->model) {
                save_choice();   // (the one shown before, typed but not yet saved)
                select_model((int)v->lParam);
            }
        }
        if (n->idFrom == IDC_LIST && n->code == LVN_COLUMNCLICK) {
            int col = ((NMLISTVIEW *)lp)->iSubItem;
            if (col == St->sort_col) St->sort_up = !St->sort_up;
            else St->sort_col = col, St->sort_up = col <= 2 || col == 6;   // (names A-Z; numbers biggest first)
            fill_list();
        }
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (id >= IDC_LEVEL0 && id <= IDC_LEVEL4) {
            show_level(id - IDC_LEVEL0);
            return 0;
        }
        if (id >= IDC_SHOW_MODEL && id <= IDC_SHOW_COLL_MADE) {
            St->show = id - IDC_SHOW_MODEL;
            show_level(St->level);
            return 0;
        }
        switch (id) {
        case IDC_WIRE:
            modelview::show_triangles(St->view, SendMessageW(item(IDC_WIRE), BM_GETCHECK, 0, 0) == BST_CHECKED);
            return 0;
        case IDC_ASMADE:
            show_level(St->level);
            return 0;
        case IDC_THISMAP:
            if (code == BN_CLICKED && !St->loading) save_choice();
            return 0;
        case IDC_HIDE_UNUSED:
            save_choice();
            g_hide_unused = SendMessageW(item(IDC_HIDE_UNUSED), BM_GETCHECK, 0, 0) == BST_CHECKED;
            fill_list();
            return 0;
        case IDC_FILTER:
            if (code == CBN_SELCHANGE) {
                save_choice();
                St->filter = (int)SendMessageW(item(IDC_FILTER), CB_GETCURSEL, 0, 0);
                fill_list();
            }
            return 0;
        case IDC_LODS:
        case IDC_TOP:
        case IDC_CARDS:
        case IDC_PIECES:
            if (code == CBN_SELCHANGE && !St->loading) {
                if (id == IDC_PIECES && SendMessageW(item(IDC_PIECES), CB_GETCURSEL, 0, 0) == 1 && number(IDC_PIECESN) <= 0)
                    SetWindowTextW(item(IDC_PIECESN), L"5");
                if (id == IDC_CARDS && SendMessageW(item(IDC_CARDS), CB_GETCURSEL, 0, 0) == 2 && number(IDC_CARDSN) <= 0)
                    SetWindowTextW(item(IDC_CARDSN), L"50");
                // (a model with lower-detail versions of its own: "Make them" replaces them with ones the app makes)
                // "Trim it to": starting from Bungie's for its kind and size (or half its triangles)
                if (id == IDC_TOP && SendMessageW(item(IDC_TOP), CB_GETCURSEL, 0, 0) == 2 && number(IDC_TOPN) <= 0 &&
                    St->model >= 0) {
                    const LodView::Model &m = St->v.models[St->model];
                    int top = m.trimmed_from > 0 ? m.trimmed_from : top_triangles(m);
                    int n = m.density > 0 && m.density < top ? m.density : top / 2;
                    if (n > 0) SetWindowTextW(item(IDC_TOPN), std::to_wstring(n).c_str());
                }
                enable_choice();
                save_choice();
            }
            return 0;
        case IDC_MED:
        case IDC_LOW:
        case IDC_TOPN:
        case IDC_CARDSN:
        case IDC_PIECESN:
            if (code == EN_KILLFOCUS) save_choice();
            return 0;
        case IDC_LIBRARY: {
            std::error_code ec;
            fs::create_directories(St->library, ec);
            ShellExecuteW(St->wnd, L"open", St->library.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return 0;
        }
        case IDOK: {   // (Enter: in a number box, saves it)
            HWND f = GetFocus();
            if (f == item(IDC_MED) || f == item(IDC_LOW) || f == item(IDC_TOPN) || f == item(IDC_CARDSN) || f == item(IDC_PIECESN)) {
                save_choice();
                return 0;
            }
            close_window(false);
            return 0;
        }
        case IDC_AGAIN:
            start_update();
            return 0;
        case IDC_REDO:
            start_redo();
            return 0;
        case IDC_CLOSE:
        case IDCANCEL:
            close_window(false);
            return 0;
        }
        break;
    }
    case WM_CLOSE:
        close_window(false);
        return 0;
    case WM_UPDATED:
        finish_update((Result *)lp);
        return 0;
    case WM_REDONE:
        finish_redo((Result *)lp);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

HWND add(const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(h), St->wnd,
                             (HMENU)(INT_PTR)id, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, (WPARAM)St->font, TRUE);
    return c;
}

void tip(int id, const wchar_t *text) {
    TOOLINFOW ti{};
    ti.cbSize = sizeof(ti);
    ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
    ti.hwnd = St->wnd;
    ti.uId = (UINT_PTR)item(id);
    ti.lpszText = (LPWSTR)text;
    SendMessageW(St->tips, TTM_ADDTOOLW, 0, (LPARAM)&ti);
}

void create_controls() {
    add(L"STATIC", L"The map's own models, Bungie's that have no lower-detail versions, and others this conversion changed. "
                   L"Click one to see each of its levels (a lower "
                   L"one is drawn once the model is far enough away to look small) or its collision, and choose below what "
                   L"conversions do with it. Click a column's title to sort by it.",
        SS_NOPREFIX, 16, 12, 1148, 36, IDC_INTRO);
    add(L"STATIC", L"Show:", SS_NOPREFIX, 16, 59, 40, 20, IDC_FILTER_LBL);
    HWND f = add(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 58, 55, 360, 200, IDC_FILTER);
    for (auto t : {L"Every model listed", L"Models made without lower-detail versions (LODs)", L"Models this conversion changed"})
        SendMessageW(f, CB_ADDSTRING, 0, (LPARAM)t);
    SendMessageW(f, CB_SETCURSEL, 0, 0);
    // (models of things nothing in a match can hand out, crunched to a triangle per part: their LODs don't matter)
    HWND hu = add(L"BUTTON", L"Hide unused assets", BS_AUTOCHECKBOX | WS_TABSTOP, 432, 57, 220, 22, IDC_HIDE_UNUSED);
    SendMessageW(hu, BM_SETCHECK, g_hide_unused ? BST_CHECKED : BST_UNCHECKED, 0);
    count_unused();
    St->list = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT |
                               LVS_SINGLESEL | LVS_SHOWSELALWAYS, S(16), S(84), S(700), S(452), St->wnd, (HMENU)(INT_PTR)IDC_LIST,
                               GetModuleHandleW(nullptr), nullptr);
    SendMessageW(St->list, WM_SETFONT, (WPARAM)St->font, TRUE);
    ListView_SetExtendedListViewStyle(St->list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_LABELTIP);
    struct { const wchar_t *t; int w; int fmt; } cols[] = {{L"Model", 124, LVCFMT_LEFT}, {L"Kind", 100, LVCFMT_LEFT},
                                                          {L"What changed", 96, LVCFMT_LEFT},
                                                          {L"Triangles by level", 136, LVCFMT_LEFT},
                                                          {L"Bungie's", 80, LVCFMT_RIGHT},
                                                          {L"On map", 56, LVCFMT_RIGHT},
                                                          {L"Your choice", 104, LVCFMT_LEFT}};
    for (int i = 0; i < 7; i++) {
        LVCOLUMNW c{};
        c.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
        c.pszText = (LPWSTR)cols[i].t;
        c.cx = S(cols[i].w);
        c.fmt = cols[i].fmt;
        ListView_InsertColumn(St->list, i, &c);
    }
    const int X = 732;
    St->view = modelview::create(St->wnd, S(X), S(56), S(432), S(262), IDC_VIEW);
    SendMessageW(St->view, WM_SETFONT, (WPARAM)St->font, TRUE);
    // the model or its collision (each part where the model's rest pose puts it, coloured by material, outlined)
    add(L"BUTTON", L"The model", BS_AUTORADIOBUTTON | BS_PUSHLIKE | WS_GROUP | WS_TABSTOP, X, 324, 140, 24, IDC_SHOW_MODEL);
    add(L"BUTTON", L"Its collision", BS_AUTORADIOBUTTON | BS_PUSHLIKE, X + 144, 324, 140, 24, IDC_SHOW_COLL);
    add(L"BUTTON", L"Collision as made", BS_AUTORADIOBUTTON | BS_PUSHLIKE, X + 288, 324, 144, 24, IDC_SHOW_COLL_MADE);
    for (int i = 0; i < 5; i++)   // one per level (as many as the model has)
        add(L"BUTTON", L"", BS_AUTORADIOBUTTON | BS_PUSHLIKE | (i == 0 ? WS_GROUP | WS_TABSTOP : 0), X + i * 87, 352, 84, 26,
            IDC_LEVEL0 + i);
    add(L"BUTTON", L"Show the triangles", BS_AUTOCHECKBOX | WS_TABSTOP, X, 382, 200, 22, IDC_WIRE);
    add(L"BUTTON", L"As the map made it", BS_AUTOCHECKBOX | WS_TABSTOP, X + 208, 382, 224, 22, IDC_ASMADE);
    add(L"STATIC", L"", SS_NOPREFIX, X, 408, 432, 132, IDC_ABOUT);

    // The choices for the model shown (lod.hpp Choice), saved as they change.
    add(L"STATIC", L"", SS_ETCHEDHORZ, 16, 546, 1148, 2, 0);
    SendMessageW(add(L"STATIC", L"", SS_NOPREFIX, 16, 552, 840, 20, IDC_GROUP), WM_SETFONT, (WPARAM)St->bold, TRUE);
    add(L"BUTTON", L"These choices for this map only", WS_TABSTOP | BS_AUTOCHECKBOX, 870, 550, 294, 22, IDC_THISMAP);
    add(L"STATIC", L"Lower-detail versions:", SS_NOPREFIX, 16, 581, 160, 20, IDC_LODS_LBL);
    HWND lc = add(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 180, 577, 250, 200, IDC_LODS);
    for (auto t : {L"As the Xbox tab says", L"Make them, aiming at", L"Don't make them (drawn in full)"})
        SendMessageW(lc, CB_ADDSTRING, 0, (LPARAM)t);
    add(L"STATIC", L"Medium:", SS_NOPREFIX | SS_RIGHT, 436, 581, 60, 20, IDC_MED_LBL);
    add(L"EDIT", L"", WS_TABSTOP | WS_BORDER | ES_NUMBER | ES_AUTOHSCROLL, 500, 578, 72, 23, IDC_MED);
    add(L"STATIC", L"Low:", SS_NOPREFIX | SS_RIGHT, 576, 581, 38, 20, IDC_LOW_LBL);
    add(L"EDIT", L"", WS_TABSTOP | WS_BORDER | ES_NUMBER | ES_AUTOHSCROLL, 618, 578, 72, 23, IDC_LOW);
    add(L"STATIC", L"triangles (empty: about half and a fifth of the most detailed)", SS_NOPREFIX, 698, 581, 466, 20,
        IDC_TRIS_LBL);
    add(L"STATIC", L"Most detailed version:", SS_NOPREFIX, 16, 613, 160, 20, IDC_TOP_LBL);
    HWND tc = add(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 180, 609, 250, 200, IDC_TOP);
    for (auto t : {L"As \"Heavy models\" says", L"Keep it as made", L"Trim it to"}) SendMessageW(tc, CB_ADDSTRING, 0, (LPARAM)t);
    add(L"EDIT", L"", WS_TABSTOP | WS_BORDER | ES_NUMBER | ES_AUTOHSCROLL, 500, 610, 72, 23, IDC_TOPN);
    add(L"STATIC", L"triangles", SS_NOPREFIX, 580, 613, 584, 20, IDC_TOPN_LBL);
    for (int id : {IDC_MED, IDC_LOW}) SendMessageW(item(id), EM_SETCUEBANNER, TRUE, (LPARAM)L"auto");
    add(L"STATIC", L"Leaf cards:", SS_NOPREFIX, 16, 645, 160, 20, IDC_CARDS_LBL);
    HWND cc = add(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 180, 641, 250, 200, IDC_CARDS);
    for (auto t : {L"As the Xbox tab says (trees, plants)", L"Keep every one", L"Take out", L"Bungie's most for its size"}) SendMessageW(cc, CB_ADDSTRING, 0, (LPARAM)t);
    add(L"EDIT", L"", WS_TABSTOP | WS_BORDER | ES_NUMBER | ES_AUTOHSCROLL, 500, 642, 72, 23, IDC_CARDSN);
    add(L"STATIC", L"% of them", SS_NOPREFIX, 580, 645, 584, 20, IDC_CARDSN_LBL);
    add(L"STATIC", L"Small pieces:", SS_NOPREFIX, 16, 677, 160, 20, IDC_PIECES_LBL);
    HWND pc = add(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 180, 673, 250, 200, IDC_PIECES);
    for (auto t : {L"Keep them all", L"Take out those under"}) SendMessageW(pc, CB_ADDSTRING, 0, (LPARAM)t);
    add(L"EDIT", L"", WS_TABSTOP | WS_BORDER | ES_NUMBER | ES_AUTOHSCROLL, 500, 674, 72, 23, IDC_PIECESN);
    add(L"STATIC", L"% of its size (bolts, trim, decorations made as separate pieces)", SS_NOPREFIX, 580, 677, 584, 20,
        IDC_PIECESN_LBL);

    add(L"BUTTON", L"Open the LOD library folder", WS_TABSTOP, 16, 714, 220, 30, IDC_LIBRARY);
    add(L"STATIC", L"", SS_NOPREFIX, 248, 714, 470, 34, IDC_STATUS);
    add(L"BUTTON", L"Make it again", WS_TABSTOP, 728, 714, 150, 30, IDC_REDO);
    // (only for a map prepared but not built yet: a built one is built again by converting it again, never from here
    // by accident)
    add(L"BUTTON", L"Build the map", WS_TABSTOP, 888, 714, 150, 30, IDC_AGAIN);
    if (St->built) ShowWindow(item(IDC_AGAIN), SW_HIDE);
    if (!St->redo) ShowWindow(item(IDC_REDO), SW_HIDE);
    add(L"BUTTON", L"Close", WS_TABSTOP | BS_DEFPUSHBUTTON, 1048, 714, 116, 30, IDC_CLOSE);
    for (int i = 0; i < 5; i++) ShowWindow(item(IDC_LEVEL0 + i), SW_HIDE);
    EnableWindow(item(IDC_ASMADE), FALSE);
    if (St->library.empty()) status(L"Set the LOD library folder on the Settings tab to keep choices for models.");
    else if (!St->built && !St->update)
        status(L"Only the models were prepared. Choose what each model gets, \"Make it again\" to see it, then \"Build the map\" "
               L"to convert the map with your choices.");
    else if (!St->built)
        status(L"Prepared: the map isn't built yet. Choose what each model gets, \"Make it again\" to see it, then \"Build the map\".");

    St->tips = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT,
                               CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, St->wnd, nullptr, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(St->tips, TTM_SETMAXTIPWIDTH, 0, S(380));
    SendMessageW(St->tips, TTM_SETDELAYTIME, TTDT_AUTOPOP, 30000);
    tip(IDC_LODS, L"As the Xbox tab says: made when \"Make lower-detail versions\" is on (Bungie's models: \"Also make and use "
                  L"LODs for Bungie's models\") and the model has 1,000 triangles or more, or 300 or more and 5,000 or more on "
                  L"the map in all.\n\nMake them: made whatever the Xbox tab says, however few triangles it has, aiming at the medium "
                  L"and low triangles you give (the shape may move further to get there; empty: about half and a fifth).\n\n"
                  L"Don't make them: drawn in full at every distance; a model with lower-detail versions of its own gets "
                  L"no switch distances either.\n\nKept in choices.txt in the LOD library: for this map only, or every map that uses the model (the box above).");
    tip(IDC_TOP, L"As \"Heavy models\" says: the Xbox tab's choice.\n\nKeep it as made: never trimmed.\n\nTrim it to: aims at "
                 L"that many triangles, whatever the Xbox tab says (the shape may move up to 5% of the model's size to get "
                 L"there). It starts at what Bungie's models of its kind and size have.\n\nKept in choices.txt in the "
                 L"LOD library: for this map only, or every map that uses the model (the box above).");
    tip(IDC_CARDS, L"Leaf cards: the separate small pieces drawn with a cut-out shader (a tree's or a plant's leaves, "
                   L"grass, branches drawn as pictures on flat cards), 32 triangles or fewer each. Trimming keeps them as made "
                   L"(a card's outline is its texture's), so a tree mostly made of them only gets lighter with fewer.\n\nAs the "
                   L"Xbox tab says: \"Trees, plants\" there, for models that are mostly leaf cards (24 or more, a quarter or "
                   L"more of their triangles).\n\nTake out: that percent of them (up to 90), whatever the Xbox tab says, evenly "
                   L"through the model so it thins out the same everywhere; no part loses its last card. Its lower-detail "
                   L"versions lose the same share.\n\nBungie's most for its size: as many as Bungie's trees and plants of its size "
                   L"have at the most (41 cards at 2 world units, 89 at 3.7, 159 at 9.8, 193 at 14.1), and stacked no deeper than theirs (5.3 "
                   L"layers where they cover, seen from 8 sides); the innermost go first, so it keeps its outline. One within both "
                   L"(or less than a tenth over on cards) stays as made.\n\nKept in choices.txt in the LOD library: for this map only, or every map that uses the model (the box above).");
    tip(IDC_PIECES, L"Small pieces: parts of the model made as separate pieces (touching nothing else), smaller than that "
                    L"percent of the model's size (the diagonal of the box around it; each piece's the same): bolts, trim, "
                    L"decorations, greebles. Taken out of every level of detail; leaf cards are left to the line above, and "
                    L"each level keeps its biggest piece. \"Make it again\" shows what's left.\n\nKept in choices.txt in "
                    L"the LOD library: for this map only, or every map that uses the model (the box above).");
    tip(IDC_THISMAP, L"Ticked: the model's choices here are kept for this map only (a line marked with the map in choices.txt), "
                     L"so a hard trim to make one map fit isn't brought to other maps that use the model; they keep its "
                     L"choice for every map, or the Xbox tab's.\n\nUnticked: the choices are for every map that uses the "
                     L"model (and this map's own goes).\n\nA model with no choice yet starts ticked.");
    tip(IDC_AGAIN, L"Puts your choices in the map: its models' levels of detail and trims are done again on the tags the "
                   L"conversion prepared, and the map is built (the rest of the map stays as converted). The list then shows "
                   L"the map as built.");
    tip(IDC_REDO, L"Makes the model shown again with its choice above (its lower-detail versions and trim, from the model as "
                  L"the map made it), and shows its levels here: a moment, without building the map. Try triangle counts "
                  L"until it looks right, then convert the map again (or \"Build the map\" when it isn't built yet) to put every model's "
                  L"choice in the map.");
}

}   // namespace

bool show(HWND owner, const std::filesystem::path &file, const std::filesystem::path &library,
          const std::function<porter::Result()> &update, const std::function<porter::Result(const std::string &)> &redo,
          bool built) {
    State st;
    st.file = file;
    st.update = update;
    st.redo = redo;
    st.built = built;
    if (!load_lod_view(st.v, file)) {
        MessageBoxW(owner, L"The levels of detail of that conversion can't be shown (the file is missing or from another "
                           L"version of the app).", L"Halo Map Porter", MB_ICONINFORMATION);
        return false;
    }
    static bool registered = false;
    HINSTANCE inst = GetModuleHandleW(nullptr);
    if (!registered) {
        INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_LISTVIEW_CLASSES | ICC_STANDARD_CLASSES | ICC_BAR_CLASSES};
        InitCommonControlsEx(&icc);
        WNDCLASSEXW wc{sizeof(wc)};
        wc.hInstance = inst;
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.lpfnWndProc = proc;
        wc.hbrBackground = dark::sysbrush(COLOR_WINDOW);
        wc.lpszClassName = L"HMPLods";
        wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
        RegisterClassExW(&wc);
        registered = true;
    }
    St = &st;
    st.library = library;
    {
        HDC dc = GetDC(nullptr);
        st.dpi = GetDeviceCaps(dc, LOGPIXELSY);
        ReleaseDC(nullptr, dc);
    }
    st.font = CreateFontW(-MulDiv(9, st.dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    st.bold = CreateFontW(-MulDiv(9, st.dpi, 72), 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    RECT r{0, 0, S(1180), S(760)};
    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
    AdjustWindowRect(&r, style, FALSE);
    RECT orc;
    GetWindowRect(owner, &orc);
    int w = r.right - r.left, hgt = r.bottom - r.top;
    int x = orc.left + ((orc.right - orc.left) - w) / 2, y = orc.top + ((orc.bottom - orc.top) - hgt) / 2;
    MONITORINFO mi{sizeof(mi)};
    if (GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &mi)) {
        x = std::clamp(x, (int)mi.rcWork.left, std::max((int)mi.rcWork.left, (int)mi.rcWork.right - w));
        y = std::clamp(y, (int)mi.rcWork.top, std::max((int)mi.rcWork.top, (int)mi.rcWork.bottom - hgt));
    }
    std::wstring title = L"Levels of detail and collision - " + W(st.v.map_name);
    st.wnd = CreateWindowExW(WS_EX_DLGMODALFRAME, L"HMPLods", title.c_str(), style, x, y, w, hgt, owner, nullptr, inst, nullptr);
    create_controls();
    select_model(-1);
    fill_list();
    EnableWindow(owner, FALSE);
    ShowWindow(st.wnd, SW_SHOW);
    SetFocus(st.list);
    MSG m;
    while (!st.done) {
        BOOL got = GetMessageW(&m, nullptr, 0, 0);
        if (got <= 0) { PostQuitMessage(got == 0 ? (int)m.wParam : 0); break; }
        if (!IsDialogMessageW(st.wnd, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    EnableWindow(owner, TRUE);
    SetActiveWindow(owner);
    DestroyWindow(st.wnd);
    DeleteObject(st.font);
    DeleteObject(st.bold);
    St = nullptr;
    return st.again;
}

}   // namespace lodui
