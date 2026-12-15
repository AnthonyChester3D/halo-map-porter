// Halo Map Porter - Win32 GUI
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <urlmon.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <exception>
#include <new>
#include <cstring>
#include <mutex>
#include <climits>
#include <set>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include <tuple>
#include <thread>
#include <vector>

#include "statuslamp_win.hpp"
#include "dark.hpp"
#include "core.hpp"
#include "contents_win.hpp"
#include "lodview_win.hpp"
#include "mapcard_win.hpp"
#include "maplist_win.hpp"
#include "mappack.hpp"
#include "perflog.hpp"
#include "batch_win.hpp"
#include "trainbots_win.hpp"
#include "scripts_win.hpp"
#include "shaders_win.hpp"
#include "sharedfile.hpp"
#include "stats.hpp"
#include "showcase.hpp"

using namespace porter;

// ---------------------------------------------------------------- ids
enum {
    ID_TAB = 100,
    ID_LOG,
    ID_LAMP,
    ID_STATUS,
    ID_OPEN_FOLDER,
    ID_OPEN_REPORT,
    ID_SEE_LODS,
    // convert page
    ID_IN_LBL, ID_IN, ID_IN_BROWSE, ID_FROM_LBL, ID_FROM, ID_DETECT, ID_TO_LBL, ID_TO, ID_OUT_LBL, ID_OUT,
    ID_OUT_BROWSE, ID_SHARE, ID_CONVERT, ID_CONV_HINT,
    // build page
    ID_SCEN_LBL, ID_SCEN, ID_SCEN_BROWSE, ID_B_MCC, ID_B_MCC_OUT, ID_B_MCC_BROWSE, ID_B_CE, ID_B_CE_OUT,
    ID_B_CE_BROWSE, ID_B_XBOX, ID_B_XBOX_NOTE, ID_BUILD, ID_BUILD_HINT, ID_B_WATER_HINT, ID_B_SHARE,
    // settings page
    ID_S_CE_LBL, ID_S_CE, ID_S_CE_BROWSE, ID_S_MCC_LBL, ID_S_MCC, ID_S_MCC_BROWSE, ID_S_EK_LBL, ID_S_EK,
    ID_S_EK_BROWSE, ID_S_INV_LBL, ID_S_INV, ID_S_INV_BROWSE, ID_S_INV_DL, ID_S_INV_STATUS, ID_S_HINT, ID_S_SPEED_HINT,
    // added for Xbox (each *_BROWSE directly follows its edit box)
    ID_B_XBOX_OUT, ID_B_XBOX_BROWSE, ID_S_XT_LBL, ID_S_XT, ID_S_XT_BROWSE, ID_S_XM_LBL, ID_S_XM, ID_S_XM_BROWSE, ID_B_XBOX_NAME_LBL, ID_B_XBOX_NAME, ID_XONLY, ID_XSHRINK, ID_B_XONLY, ID_B_XSHRINK,
    // Xbox tab
    ID_X_SHRINK, ID_X_SHRINK_STOCK, ID_X_VLBL, ID_X_V0_LBL, ID_X_V0, ID_X_V1_LBL, ID_X_V1, ID_X_V2_LBL, ID_X_V2, ID_X_VHINT,
    ID_X_WLBL, ID_X_W0_LBL, ID_X_W0, ID_X_W1_LBL, ID_X_W1, ID_X_WHINT,
    // Xbox map names
    ID_X_MAPLIST_LBL, ID_X_MAPLIST, ID_X_MAPLIST_HINT, ID_C_XNAME_LBL, ID_C_XNAME, ID_X_LIMIT_LBL, ID_X_LIMIT,
    ID_X_STOCK, ID_X_W2_LBL, ID_X_W2, ID_X_W2_HINT, ID_X_TEX_LBL, ID_X_TEX, ID_X_LM_LBL, ID_X_LM, ID_X_TARGET,
    // map cards (Halo Universal XBE map folders)
    ID_B_CARD, ID_C_CARD,
    // Halo Universal XBE: every placed vehicle spawns
    ID_X_ALLVEH,
    // the weapons & vehicles window
    ID_X_CONTENTS,
    // Map packs tab
    ID_PK_IN_LBL, ID_PK_IN, ID_PK_IN_BROWSE, ID_PK_NAME_LBL, ID_PK_NAME, ID_PK_LOGO_LBL, ID_PK_LOGO, ID_PK_LOGO_BROWSE,
    ID_PK_LOGO_NONE, ID_PK_LOGO_MENU, ID_PK_SIZE_LBL, ID_PK_SIZE, ID_PK_CORNER_LBL, ID_PK_CORNER, ID_PK_HINT, ID_PK_LIST, ID_PK_PIC,
    ID_PK_MNAME_LBL, ID_PK_MNAME, ID_PK_DESC, ID_PK_OUT_LBL, ID_PK_OUT, ID_PK_OUT_BROWSE, ID_PK_CREATE,
    // the Halo Universal XBE's map list settings (build 20)
    ID_PK_MAPLIST, ID_PK_SHARED, ID_PK_STOCK, ID_PK_MANY, ID_PK_EXTRAS,
    // stock models' unused levels of detail; storing animations as keyframes
    ID_X_LODSTOCK, ID_X_ANIM_LBL, ID_X_ANIM,
    // making lower-detail versions, and the LOD library's folder (each *_BROWSE directly follows its edit box)
    ID_X_OPTIONS_LBL, ID_X_OPTIONS, ID_X_MAKELOD, ID_X_TRIM_LBL, ID_X_TRIM, ID_X_FOLIAGE_LBL, ID_X_FOLIAGE, ID_S_LOD_LBL, ID_S_LOD, ID_S_LOD_BROWSE, ID_S_LOD_HINT, ID_S_TOUR, ID_S_KEEP_FAILED,
    // portals for levels made without them
    ID_X_PORTALS,
    ID_X_BOTS, ID_X_STOCK_SHARED, ID_X_MONO_FIRE,
    // the level shaders window
    ID_X_SHADERS, ID_X_SHOWCASE,
    ID_X_LODS,
    // portals: a choice of three (was a tick box)
    ID_X_PORTALS_LBL,
    // which map the Xbox tab's windows are for: the Convert tab's or the Build tab's
    ID_X_FOR_LBL, ID_X_FOR, ID_X_FOR_HINT,
    // reading Halo 1 Unlimited's perf logs (Settings tab)
    ID_S_PERF, ID_S_PERF_HINT,
    // the Convert tab's "Unpack"
    ID_UNPACK, ID_UNPACK_HINT,
    // the scripts window
    ID_X_SCRIPTS,
    // Perfect Conversion (linked with the PC map: Custom Edition or MCC)
    ID_X_PERFECT, ID_X_PERFECT_HINT,
    // the Convert tab's batch of conversions
    ID_BATCH, ID_BATCH_HINT,
    // how many maps' extracted tags are kept; clearing the working files
    ID_S_KEEP_LBL, ID_S_KEEP, ID_S_CLEAR, ID_S_THEME_LBL, ID_S_THEME,
    // the Campaign tab: a campaign level's cutscenes, split off into maps of their own
    ID_CA_HINT, ID_CA_MAP, ID_CA_FIND, ID_CA_OPEN, ID_CA_CLOSE, ID_CA_CONVERT, ID_CA_REPORT, ID_CA_HALVES,
    ID_CA_SHARED, ID_CA_STOCK, ID_CA_PARTS_LBL, ID_CA_PARTS, ID_CA_GROUP_LBL, ID_CA_GROUP,
};

#define WM_APP_LOG (WM_APP + 1)
#define WM_APP_DONE (WM_APP + 2)
#define WM_APP_CAMPAIGN (WM_APP + 70)   // the Campaign tab's report (a new std::string)
// The app's version, in the title bar: 1.<the build's number> (HaloMapPorter_new175.exe is 1.175).
#define HMP_VERSION L"1.266"

static HWND g_wnd, g_tab, g_log;
static HFONT g_font, g_mono, g_bold;
static int g_dpi = 96;
static std::vector<int> g_pages[6];   // Convert, Build, Xbox, Map packs, Campaign, Settings
static std::atomic<bool> g_busy{false};
static bool g_out_manual = false;
static std::wstring g_last_output, g_last_report, g_last_lods;
// The last Xbox conversion's (or build's, or Unpack's) prepared tags (Result::update) and what they were made from
// (prepared_key, models_key, build_key): the weapons & vehicles window measures them instead of preparing the map
// again, the LODs window opens on them (its models done again first when their options changed), and Convert builds
// from them while nothing they were made from has changed. Kept in the settings file, so they outlast the app.
static std::wstring g_last_update;
static std::string g_last_update_key, g_last_models_key, g_last_build_key;
static bool g_last_was_build = false;   // (the LODs window's "Convert again": which one)
static int S(int v) { return MulDiv(v, g_dpi, 96); }

// ---------------------------------------------------------------- strings
static std::wstring W(const std::string &s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}
static std::string N(const std::wstring &w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), s.data(), n, nullptr, nullptr);
    return s;
}
static std::wstring get_text(int id) {
    HWND h = GetDlgItem(g_wnd, id);
    int n = GetWindowTextLengthW(h);
    std::wstring s(n, 0);
    GetWindowTextW(h, s.data(), n + 1);
    return s;
}
static void set_text(int id, const std::wstring &s) { SetDlgItemTextW(g_wnd, id, s.c_str()); }
static bool checked(int id) { return IsDlgButtonChecked(g_wnd, id) == BST_CHECKED; }
static void set_check(int id, bool v) { CheckDlgButton(g_wnd, id, v ? BST_CHECKED : BST_UNCHECKED); }

// ---------------------------------------------------------------- paths & settings
static fs::path appdata_dir(int csidl) {
    wchar_t buf[MAX_PATH];
    SHGetFolderPathW(nullptr, csidl, nullptr, 0, buf);
    fs::path p = fs::path(buf) / L"HaloMapPorter";
    std::error_code ec;
    fs::create_directories(p, ec);
    return p;
}
static fs::path ini_path() { return appdata_dir(CSIDL_APPDATA) / L"settings.ini"; }
static std::wstring ini_get(const wchar_t *key, const wchar_t *def = L"") {
    wchar_t buf[2048];
    GetPrivateProfileStringW(L"porter", key, def, buf, 2048, ini_path().c_str());
    return buf;
}
static void ini_set(const wchar_t *key, const std::wstring &v) {
    WritePrivateProfileStringW(L"porter", key, v.c_str(), ini_path().c_str());
}

static const struct { int id; const wchar_t *key; } kSaved[] = {
    {ID_S_CE, L"ce_dir"},       {ID_S_MCC, L"mcc_maps"},       {ID_S_EK, L"ek_dir"},
    {ID_S_INV, L"invader_dir"}, {ID_IN, L"last_input"},        {ID_SCEN, L"scenario"},
    {ID_B_MCC_OUT, L"b_mcc_out"}, {ID_B_CE_OUT, L"b_ce_out"}, {ID_B_XBOX_OUT, L"b_xbox_out"},
    {ID_S_XT, L"xbox_tags"},    {ID_S_XM, L"xbox_maps"},     {ID_S_LOD, L"lod_library"},
    {ID_PK_IN, L"pk_in"},       {ID_PK_OUT, L"pk_out"},        {ID_PK_LOGO, L"pk_logo"},
};

static int sel(int id);
static std::wstring chosen_map(int id);
static void set_xbox_for(int which);
static void update_xbox_for();
static bool convert_map_set();
static bool build_scenario_set();

static void save_settings() {
    for (auto &s : kSaved) ini_set(s.key, get_text(s.id));
    ini_set(L"b_mcc", checked(ID_B_MCC) ? L"1" : L"0");
    ini_set(L"b_ce", checked(ID_B_CE) ? L"1" : L"0");
    ini_set(L"b_xbox", checked(ID_B_XBOX) ? L"1" : L"0");
    ini_set(L"b_xbox_name", chosen_map(ID_B_XBOX_NAME));
    ini_set(L"x_maplist", std::to_wstring(std::max(0, sel(ID_X_MAPLIST))));
    ini_set(L"x_limit", std::to_wstring(sel(ID_X_LIMIT) == 1 ? 1 : 0));
    ini_set(L"x_stock", checked(ID_X_STOCK) ? L"1" : L"0");
    ini_set(L"x_allveh", checked(ID_X_ALLVEH) ? L"1" : L"0");
    ini_set(L"x_lodstock", checked(ID_X_LODSTOCK) ? L"1" : L"0");
    ini_set(L"x_makelod", checked(ID_X_MAKELOD) ? L"1" : L"0");
    ini_set(L"x_bots", checked(ID_X_BOTS) ? L"1" : L"0");
    ini_set(L"x_mono_fire", checked(ID_X_MONO_FIRE) ? L"1" : L"0");
    ini_set(L"x_stock_shared", checked(ID_X_STOCK_SHARED) ? L"1" : L"0");
    ini_set(L"x_trim", std::to_wstring(std::max(0, sel(ID_X_TRIM))));
    ini_set(L"x_foliage", std::to_wstring(std::max(0, sel(ID_X_FOLIAGE))));
    ini_set(L"x_map_options", get_text(ID_X_OPTIONS));
    ini_set(L"ca_open", checked(ID_CA_OPEN) ? L"1" : L"0");
    ini_set(L"ca_close", checked(ID_CA_CLOSE) ? L"1" : L"0");
    ini_set(L"ca_shared", checked(ID_CA_SHARED) ? L"1" : L"0");
    ini_set(L"ca_stock", checked(ID_CA_STOCK) ? L"1" : L"0");
    ini_set(L"ca_parts", std::to_wstring(std::max(0, (int)sel(ID_CA_PARTS)) + 1));
    ini_set(L"x_anim", std::to_wstring(std::max(0, sel(ID_X_ANIM))));
    ini_set(L"x_portals", std::to_wstring(std::max(0, sel(ID_X_PORTALS))));
    ini_set(L"x_tex2", std::to_wstring(sel(ID_X_TEX)));
    ini_set(L"x_lm", std::to_wstring(sel(ID_X_LM)));
    ini_set(L"share", checked(ID_SHARE) ? L"1" : L"0");
    ini_set(L"x_shrink", checked(ID_X_SHRINK) ? L"1" : L"0");
    ini_set(L"x_shrink_stock", checked(ID_X_SHRINK_STOCK) ? L"1" : L"0");
    ini_set(L"write_tour", checked(ID_S_TOUR) ? L"1" : L"0");
    ini_set(L"keep_failed_logs", checked(ID_S_KEEP_FAILED) ? L"1" : L"0");
    ini_set(L"theme", std::to_wstring(std::max(0, sel(ID_S_THEME))));
    ini_set(L"keep_unpacked", std::to_wstring(std::clamp(_wtoi(get_text(ID_S_KEEP).c_str()), 1, 100)));
    ini_set(L"x_target", std::to_wstring(std::max(0, sel(ID_X_TARGET))));
    ini_set(L"x_perfect", checked(ID_X_PERFECT) ? L"1" : L"0");
    ini_set(L"pk_size", std::to_wstring(std::max(0, sel(ID_PK_SIZE))));
    ini_set(L"pk_corner", std::to_wstring(std::max(0, sel(ID_PK_CORNER))));
    ini_set(L"pk_shared", checked(ID_PK_SHARED) ? L"1" : L"0");
    ini_set(L"pk_stock", checked(ID_PK_STOCK) ? L"1" : L"0");
    ini_set(L"pk_extras", checked(ID_PK_EXTRAS) ? L"1" : L"0");
}

static Config make_config() {
    Config c;
    sharedfile::set_tag_recipes(checked(ID_X_STOCK_SHARED));   // (format 4 with stock.shared, for every shared-file pass from here)
    c.ce_dir = fs::path(get_text(ID_S_CE));
    c.mcc_maps_dir = fs::path(get_text(ID_S_MCC));
    c.ek_dir = fs::path(get_text(ID_S_EK));
    c.xbox_tags_dir = fs::path(get_text(ID_S_XT));
    c.xbox_maps_dir = fs::path(get_text(ID_S_XM));
    c.invader_dir = fs::path(get_text(ID_S_INV));
    c.cache_dir = appdata_dir(CSIDL_LOCAL_APPDATA);
    c.lod_library = fs::path(get_text(ID_S_LOD));
    c.extracted_kept = std::clamp(_wtoi(get_text(ID_S_KEEP).c_str()), 1, 100);
    return c;
}

static Game combo_game(int id) {
    int i = (int)SendDlgItemMessageW(g_wnd, id, CB_GETCURSEL, 0, 0);
    return i < 0 ? Game::Unknown : (Game)i;
}

static fs::path default_dir(Game g) {
    switch (g) {
    case Game::CE: return fs::path(get_text(ID_S_CE)) / L"maps";
    case Game::MCC: return fs::path(get_text(ID_S_MCC));
    default: return {};
    }
}

// ---------------------------------------------------------------- dialogs
static std::wstring pick_folder(const std::wstring &start) {
    std::wstring result;
    IFileOpenDialog *dlg = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&dlg)))) {
        DWORD opts;
        dlg->GetOptions(&opts);
        dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
        if (!start.empty()) {
            IShellItem *item;
            if (SUCCEEDED(SHCreateItemFromParsingName(start.c_str(), nullptr, IID_PPV_ARGS(&item)))) {
                dlg->SetFolder(item);
                item->Release();
            }
        }
        if (SUCCEEDED(dlg->Show(g_wnd))) {
            IShellItem *item;
            if (SUCCEEDED(dlg->GetResult(&item))) {
                PWSTR p;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &p))) { result = p; CoTaskMemFree(p); }
                item->Release();
            }
        }
        dlg->Release();
    }
    return result;
}

static std::wstring pick_file(const std::wstring &start, const wchar_t *filter, bool save, const wchar_t *defext) {
    wchar_t buf[MAX_PATH] = {};
    fs::path sp(start);
    std::wstring dir;
    if (!start.empty()) {
        if (fs::is_directory(sp)) dir = start;
        else { wcsncpy(buf, sp.filename().c_str(), MAX_PATH - 1); dir = sp.parent_path().wstring(); }
    }
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_wnd;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = buf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrInitialDir = dir.empty() ? nullptr : dir.c_str();
    ofn.lpstrDefExt = defext;
    ofn.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    BOOL ok = save ? GetSaveFileNameW(&ofn) : GetOpenFileNameW(&ofn);
    return ok ? buf : L"";
}

// Several files (an open dialog with multiple selection); empty if cancelled.
static std::vector<fs::path> pick_files(const std::wstring &start, const wchar_t *filter) {
    std::vector<wchar_t> buf(65536, 0);
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g_wnd;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = buf.data();
    ofn.nMaxFile = (DWORD)buf.size();
    ofn.lpstrInitialDir = start.empty() ? nullptr : start.c_str();
    ofn.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST | OFN_ALLOWMULTISELECT;
    if (!GetOpenFileNameW(&ofn)) return {};
    std::wstring first(buf.data());
    const wchar_t *p = buf.data() + first.size() + 1;
    if (!*p) return {fs::path(first)};   // (one file: its whole path)
    std::vector<fs::path> out;
    for (; *p; p += wcslen(p) + 1) out.push_back(fs::path(first) / p);
    return out;
}

// ---------------------------------------------------------------- log
// While a job runs and the log has been quiet for a while, its last line says it's still working (and for how
// long); the next real line replaces it.
static const UINT_PTR kHeartbeat = 77;
static ULONGLONG g_last_log = 0;
static int g_hb_at = -1;   // where the "still working" line starts, or -1
static void clear_heartbeat() {
    if (g_hb_at < 0) return;
    SendMessageW(g_log, EM_SETSEL, g_hb_at, GetWindowTextLengthW(g_log));
    SendMessageW(g_log, EM_REPLACESEL, FALSE, (LPARAM)L"");
    g_hb_at = -1;
}
// (set while the Map packs tab reads its pack on its own, opening the tab: the log keeps what it had)
static bool g_log_quiet = false;
// The output log is also saved while a job runs: logs\<date>_<time>.txt in the app's data folder (the first lines say
// what it converted), with each step's time, and beside it <the same>.tools.txt with every tool run and its time, so a
// slow conversion can be looked into afterwards.
static FILE *g_log_file = nullptr;
static void open_log_file() {
    std::error_code ec;
    const fs::path dir = appdata_dir(CSIDL_LOCAL_APPDATA) / "logs";
    fs::create_directories(dir, ec);
    wchar_t stamp[32];
    SYSTEMTIME st;
    GetLocalTime(&st);
    swprintf(stamp, 32, L"%04d-%02d-%02d_%02d%02d%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    if (g_log_file) fclose(g_log_file);
    g_log_file = _wfopen((dir / (std::wstring(stamp) + L".txt")).c_str(), L"wb");
    set_tool_log(dir / (std::wstring(stamp) + L".tools.txt"));
    // (the last 40 kept)
    std::vector<fs::path> old;
    for (auto &e : fs::directory_iterator(dir, ec))
        if (e.is_regular_file(ec)) old.push_back(e.path());
    std::sort(old.begin(), old.end());
    for (size_t i = 0; i + 80 < old.size(); i++) fs::remove(old[i], ec);
}
// A crash: what and where, written to the saved log (and logs/crash.txt) before Windows ends the app. Each place is
// a module and an offset into it: the app's map to its functions with the exe's symbols (the exe isn't stripped).
static std::string crash_place(void *a) {
    HMODULE m = nullptr;
    char name[MAX_PATH] = "?";
    if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)a, &m) && m) {
        GetModuleFileNameA(m, name, MAX_PATH);
        char *b = strrchr(name, '\\');
        char t[MAX_PATH + 32];
        snprintf(t, sizeof t, "%s+0x%llx", b ? b + 1 : name, (unsigned long long)((char *)a - (char *)m));
        return t;
    }
    char t[32];
    snprintf(t, sizeof t, "0x%llx", (unsigned long long)a);
    return t;
}
static void write_crash(const std::string &text) {
    if (g_log_file) {
        fwrite(text.data(), 1, text.size(), g_log_file);
        fflush(g_log_file);
    }
    if (FILE *f = _wfopen((appdata_dir(CSIDL_LOCAL_APPDATA) / "logs" / "crash.txt").c_str(), L"ab")) {
        fwrite(text.data(), 1, text.size(), f);
        fclose(f);
    }
}
static std::string crash_header(const char *what) {
    SYSTEMTIME st;
    GetLocalTime(&st);
    char t[256];
    snprintf(t, sizeof t, "\r\n*** %04d-%02d-%02d %02d:%02d:%02d Halo Map Porter %ls crashed (thread %lu): %s\r\n", st.wYear, st.wMonth,
             st.wDay, st.wHour, st.wMinute, st.wSecond, HMP_VERSION, GetCurrentThreadId(), what);
    return t;
}
static std::string crash_stack() {
    void *frames[48];
    const USHORT n = RtlCaptureStackBackTrace(0, 48, frames, nullptr);
    std::string s;
    for (USHORT i = 0; i < n; i++) s += "    at " + crash_place(frames[i]) + "\r\n";
    return s;
}
static LONG WINAPI on_crash(EXCEPTION_POINTERS *ep) {
    static std::atomic<bool> once{false};
    if (once.exchange(true)) return EXCEPTION_CONTINUE_SEARCH;
    const EXCEPTION_RECORD *r = ep->ExceptionRecord;
    char what[256];
    snprintf(what, sizeof what, "exception 0x%08lX at %s", r->ExceptionCode, crash_place(r->ExceptionAddress).c_str());
    std::string text = crash_header(what);
    if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2) {
        char t[96];
        snprintf(t, sizeof t, "    (%s address 0x%llx)\r\n", r->ExceptionInformation[0] == 1 ? "writing" : "reading",
                 (unsigned long long)r->ExceptionInformation[1]);
        text += t;
    }
    write_crash(text + crash_stack());
    return EXCEPTION_CONTINUE_SEARCH;
}
// The crashes the filter above never hears of: one inside a window's message handling (Windows ends the app there
// without it), a stack overflow, heap corruption. Seen first, as they happen (a few programs' own code handles some
// access violations itself, so this one says it may not have been the end).
static LONG WINAPI on_fault(EXCEPTION_POINTERS *ep) {
    const DWORD c = ep->ExceptionRecord->ExceptionCode;
    if (c != EXCEPTION_ACCESS_VIOLATION && c != EXCEPTION_STACK_OVERFLOW && c != EXCEPTION_ILLEGAL_INSTRUCTION &&
        c != EXCEPTION_INT_DIVIDE_BY_ZERO && c != 0xC0000374 /* heap corruption */ && c != 0xC0000409 /* stack buffer overrun */)
        return EXCEPTION_CONTINUE_SEARCH;
    static std::atomic<int> times{0};
    if (times.fetch_add(1) >= 3) return EXCEPTION_CONTINUE_SEARCH;
    const EXCEPTION_RECORD *r = ep->ExceptionRecord;
    char what[300];
    snprintf(what, sizeof what, "exception 0x%08lX at %s (seen as it happened; if the app went on, it wasn't the end)", r->ExceptionCode,
             crash_place(r->ExceptionAddress).c_str());
    std::string text = crash_header(what);
    if (c == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2) {
        char t[96];
        snprintf(t, sizeof t, "    (%s address 0x%llx)\r\n", r->ExceptionInformation[0] == 1 ? "writing" : "reading",
                 (unsigned long long)r->ExceptionInformation[1]);
        text += t;
    }
    // (where it happened: from the faulting context, the stack walked by its frames)
    CONTEXT ctx = *ep->ContextRecord;
    for (int i = 0; i < 48; i++) {
        text += "    at " + crash_place((void *)ctx.Rip) + "\r\n";
        DWORD64 base = 0;
        PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(ctx.Rip, &base, nullptr);
        if (!f) {   // (a leaf function: its return address is on top of the stack)
            if (!ctx.Rsp) break;
            ctx.Rip = *(DWORD64 *)ctx.Rsp;
            ctx.Rsp += 8;
        } else {
            void *handler_data = nullptr;
            DWORD64 frame = 0;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, ctx.Rip, f, &ctx, &handler_data, &frame, nullptr);
        }
        if (!ctx.Rip) break;
    }
    write_crash(text);
    return EXCEPTION_CONTINUE_SEARCH;
}
static void on_terminate() {
    std::string what = "an error nothing caught";
    try {
        if (auto e = std::current_exception()) std::rethrow_exception(e);
    } catch (const std::bad_alloc &) {
        what = "out of memory (std::bad_alloc)";
    } catch (const std::exception &e) {
        what = std::string("an error nothing caught: ") + e.what();
    } catch (...) {
    }
    static std::atomic<bool> once{false};
    if (!once.exchange(true)) write_crash(crash_header(what.c_str()) + crash_stack());
    std::abort();
}
static void close_log_file() {
    if (g_log_file) fclose(g_log_file);
    g_log_file = nullptr;
    set_tool_log({});
}
static void append_log(const std::wstring &text) {
    if (g_log_quiet) return;
    clear_heartbeat();
    std::wstring t;
    for (wchar_t c : text) { if (c == L'\n') t += L"\r\n"; else t += c; }
    t += L"\r\n";
    if (g_log_file) {
        const std::string u = N(t);
        fwrite(u.data(), 1, u.size(), g_log_file);
        fflush(g_log_file);
    }
    int len = GetWindowTextLengthW(g_log);
    SendMessageW(g_log, EM_SETSEL, len, len);
    SendMessageW(g_log, EM_REPLACESEL, FALSE, (LPARAM)t.c_str());
    g_last_log = GetTickCount64();
}
// Step timings: each step's header line ("Preparing tags for Xbox...", no indent) starts a step; when the next starts,
// or the job ends, a line says how long it took, so a slow machine shows where its time goes.
static ULONGLONG g_step_start = 0, g_job_start = 0;
static void close_step() {
    if (!g_step_start) return;
    wchar_t b[64];
    swprintf(b, 64, L"  (took %.1f s)", (GetTickCount64() - g_step_start) / 1000.0);
    append_log(b);
    g_step_start = 0;
}
static void step_log(const std::wstring &s) {
    if (g_busy && !s.empty() && s[0] != L' ' && s.size() > 3 && s.compare(s.size() - 3, 3, L"...") == 0) {
        close_step();
        g_step_start = GetTickCount64();
    }
    append_log(s);
}
static void heartbeat() {
    ULONGLONG quiet = (GetTickCount64() - g_last_log) / 1000;
    if (quiet < 15) return;
    wchar_t t[96];
    swprintf(t, 96, L"  ... still working (%llu:%02llu since the last line)", quiet / 60, quiet % 60);
    clear_heartbeat();
    g_hb_at = GetWindowTextLengthW(g_log);
    SendMessageW(g_log, EM_SETSEL, g_hb_at, g_hb_at);
    SendMessageW(g_log, EM_REPLACESEL, FALSE, (LPARAM)t);
}
static void post_log(const std::string &s) { PostMessageW(g_wnd, WM_APP_LOG, 0, (LPARAM) new std::wstring(W(s))); }

// ---------------------------------------------------------------- UI helpers
static HWND add(int page, const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w, int h, int id,
                DWORD ex = 0) {
    HWND c = CreateWindowExW(ex, cls, text, WS_CHILD | style, S(x), S(y), S(w), S(h), g_wnd, (HMENU)(INT_PTR)id,
                             GetModuleHandleW(nullptr), nullptr);
    SendMessageW(c, WM_SETFONT, (WPARAM)g_font, TRUE);
    if (page >= 0) g_pages[page].push_back(id);
    else ShowWindow(c, SW_SHOW);
    return c;
}
static void label(int page, const wchar_t *t, int x, int y, int w, int id) { add(page, L"STATIC", t, 0, x, y + 3, w, 20, id); }
static void edit(int page, int x, int y, int w, int id) {
    add(page, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, x, y, w, 24, id, WS_EX_CLIENTEDGE);
}
static void button(int page, const wchar_t *t, int x, int y, int w, int id, bool def = false) {
    add(page, L"BUTTON", t, WS_TABSTOP | (def ? BS_DEFPUSHBUTTON : BS_PUSHBUTTON), x, y, w, 26, id);
}
static void check(int page, const wchar_t *t, int x, int y, int w, int id) {
    add(page, L"BUTTON", t, WS_TABSTOP | BS_AUTOCHECKBOX, x, y, w, 22, id);
}
static void combo(int page, int x, int y, int w, int id) {
    HWND c = add(page, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, x, y, w, 200, id);
    for (auto s : {L"MCC (Halo CE Anniversary)", L"Halo Custom Edition", L"Xbox"})
        SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)s);
}

// Xbox tab choices (order = combo box order).
static const char *kPcWeaponTags[2] = {"weapons/flamethrower/flamethrower.weapon", "weapons/plasma_cannon/plasma_cannon.weapon"};

static void list_combo(int page, int x, int y, int w, int id, const std::vector<const wchar_t *> &items) {
    HWND c = add(page, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, x, y, w, 300, id);
    for (auto s : items) SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)s);
}
static int sel(int id) { return (int)SendDlgItemMessageW(g_wnd, id, CB_GETCURSEL, 0, 0); }

// Xbox map names. Halo on Xbox only loads a map whose file name matches its internal name, and the
// multiplayer menu only lists the names it knows, so a ported map has to take one of these names.
static const wchar_t *kStandardMaps[] = {
    L"beavercreek", L"bloodgulch", L"boardingaction", L"carousel", L"chillout", L"damnation", L"hangemhigh",
    L"longest",     L"prisoner",   L"putput",         L"ratrace",  L"sidewinder", L"wizard"};
// 27-map packs, in their menu order (the number shown is the menu position, not part of the name).
static const wchar_t *kExpandedMaps[] = {
    L"chillout", L"hangemhigh", L"prisoner", L"dammy",     L"derelict", L"downrush",       L"badcreek",
    L"decidia",  L"doubletake", L"redshift", L"outbnd",    L"exhibit",  L"hotbox",         L"ratrace",
    L"zerohour", L"wizard",     L"atlas",    L"bloodgulch", L"boardingaction", L"imminent", L"sidewinder",
    L"longest",  L"putput",     L"madhouse", L"calamity",  L"overflow", L"tinker"};
static std::wstring g_conv_own, g_build_own; // the input map's / scenario's own name

static bool expanded_list() { return sel(ID_X_MAPLIST) == 1; }
// Halo Universal XBE: every map in its own folder with a map card (name, description, picture).
static bool folder_mode() { return sel(ID_X_MAPLIST) == 2; }
static std::vector<std::wstring> map_names() {
    std::vector<std::wstring> v;
    if (expanded_list()) for (auto n : kExpandedMaps) v.push_back(n);
    else for (auto n : kStandardMaps) v.push_back(n);
    return v;
}
static const wchar_t *map_list_name() { return expanded_list() ? L"Expanded map pack" : L"Standard"; }
static int find_map(const std::wstring &name) {
    auto v = map_names();
    for (size_t i = 0; i < v.size(); i++)
        if (_wcsicmp(v[i].c_str(), name.c_str()) == 0) return (int)i;
    return -1;
}
static std::wstring lower(std::wstring s) {
    for (auto &c : s) c = towlower(c);
    return s;
}
// Selected name in an Xbox name combo; empty = keep the map's own name. Read from the item text
// ("21. longest" -> "longest") so it still works while the list is being switched.
static std::wstring chosen_map(int id) {
    int k = sel(id);
    if (k <= 0) return L"";
    wchar_t buf[256] = {};
    if (SendDlgItemMessageW(g_wnd, id, CB_GETLBTEXTLEN, k, 0) >= 255) return L"";
    SendDlgItemMessageW(g_wnd, id, CB_GETLBTEXT, k, (LPARAM)buf);
    std::wstring s = buf;
    size_t dot = s.find(L". ");
    if (dot != std::wstring::npos && dot > 0 && iswdigit(s[0])) s = s.substr(dot + 2);
    return s;
}
// (Re)fill an Xbox name combo: entry 0 keeps the map's own name, then the current list.
// `pick` is selected if it's in the list; otherwise entry 0, or nothing if `none_if_missing`.
static void fill_map_combo(int id, const std::wstring &own, const std::wstring &pick, bool none_if_missing = false) {
    HWND c = GetDlgItem(g_wnd, id);
    SendMessageW(c, CB_RESETCONTENT, 0, 0);
    std::wstring first = own.empty() ? L"(its own name)" : L"(own name: " + lower(own) + L")";
    SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)first.c_str());
    auto v = map_names();
    for (size_t i = 0; i < v.size(); i++) {
        std::wstring item = expanded_list() ? std::to_wstring(i) + L". " + v[i] : v[i];
        SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)item.c_str());
    }
    int k = pick.empty() ? 0 : find_map(pick) + 1;
    if (k == 0 && !pick.empty() && none_if_missing) k = -1;
    SendMessageW(c, CB_SETCURSEL, k, 0);
}

static void apply_xbox_options(Config &cfg) {
    cfg.xbox_shrink = checked(ID_X_SHRINK);
    cfg.xbox_shrink_stock = checked(ID_X_SHRINK_STOCK);
    cfg.write_perf_tour = checked(ID_S_TOUR);
    cfg.xbox_max_mb = sel(ID_X_LIMIT) == 1 ? 115 : 0; // 0 = standard 47 MB
    // (as the batch: a map still over the standard Xbox's 47 MB after every shrink is built for the big-map limit, as
    // shrunk, and the user is told plainly, rather than failing)
    cfg.xbox_overflow_mb = cfg.xbox_max_mb <= 0 ? 115 : 0;
    {
        static const double target[3] = {22, 20, 18};   // the texture memory target: Max, Recommended, Safe
        int k = sel(ID_X_TARGET);
        cfg.xbox_texture_target_mb = target[k >= 0 && k < 3 ? k : 1];
    }
    cfg.xbox_use_stock_versions = checked(ID_X_STOCK);
    cfg.xbox_keep_all_vehicles = folder_mode() && checked(ID_X_ALLVEH);
    cfg.xbox_lod_stock_models = checked(ID_X_LODSTOCK);
    cfg.xbox_make_lods = checked(ID_X_MAKELOD);
    cfg.xbox_bot_nodes = checked(ID_X_BOTS);
    cfg.xbox_mono_weapon_fire = checked(ID_X_MONO_FIRE);
    cfg.xbox_trim_models = std::clamp(sel(ID_X_TRIM), 0, 5);
    cfg.xbox_foliage_cards = std::clamp(sel(ID_X_FOLIAGE), 0, 4) == 4 ? 100 : std::clamp(sel(ID_X_FOLIAGE), 0, 3) * 25;
    cfg.xbox_map_options = N(get_text(ID_X_OPTIONS));
    cfg.xbox_collision = cfg.xbox_trim_models == 4 ? 1 : std::min(cfg.xbox_trim_models, 2);   // (heavy models: their collision too)
    cfg.xbox_compress_animations = std::clamp(sel(ID_X_ANIM), 0, 2);
    cfg.xbox_add_portals = sel(ID_X_PORTALS) >= 1;
    cfg.xbox_replan_portals = sel(ID_X_PORTALS) == 2;
    {
        static const int tex[4] = {512, 512, 1024, 0}, obj[4] = {256, 0, 0, 0}, lm[5] = {0, 512, 256, 0, 512};
        int t = sel(ID_X_TEX), l = sel(ID_X_LM);
        if (t < 0 || t > 3) t = 0;
        cfg.xbox_max_texture = tex[t];
        cfg.xbox_max_object_texture = obj[t];
        cfg.xbox_level_texture_mb = t == 0 ? 6 : 0;
        cfg.xbox_max_lightmap = lm[l >= 0 && l < 5 ? l : 0];
        cfg.xbox_lightmap_dxt1 = l == 3 || l == 4;   // (compressed: DXT1, a quarter)
    }
    // Weapons: the map's own, all of them (the flamethrower and fuel rod gun work on the Xbox), each replaced only as
    // the weapons & vehicles window says (and its automatic picks: one nothing spawns goes).
    cfg.xbox_other_weapons.clear();
    cfg.xbox_keep_weapons.assign(std::begin(kPcWeaponTags), std::end(kPcWeaponTags));
    cfg.xbox_weapon_replacements.clear();
    // The vehicle slots: the weapons & vehicles window's, for each map (apply_map_picks).
    for (auto &v : cfg.xbox_vehicle_slots) v.clear();
    cfg.xbox_perfect = checked(ID_X_PERFECT);
}

// The vehicle texts depend on whether every vehicle is kept (map folders = the Halo Universal XBE).
static void update_vehicle_texts() {
    bool f = folder_mode(), all = f && checked(ID_X_ALLVEH);
    EnableWindow(GetDlgItem(g_wnd, ID_X_ALLVEH), f);
    set_text(ID_X_VHINT,
             all ? L"Every vehicle the map places spawns when the gametype's Vehicles option is All. Its vehicle slots "
                   L"(Warthogs / Ghosts / Scorpions gametypes): the weapons & vehicles window."
             : f ? L"Placed vehicles without a slot become a slotted one of the same kind, or are removed. The slots: the "
                   L"weapons & vehicles window."
                 : L"Placed vehicles without a slot become a slotted one of the same kind, or are removed. Keeping every "
                   L"vehicle needs the Halo Universal XBE (Map folders).");
}

// Perfect Conversion leaves out what changes gameplay: those options don't apply while it's on.
static void update_perfect() {
    bool p = checked(ID_X_PERFECT);
    for (int id : {ID_X_STOCK, ID_X_ALLVEH, ID_X_ANIM, ID_X_ANIM_LBL, ID_X_PORTALS, ID_X_PORTALS_LBL})
        EnableWindow(GetDlgItem(g_wnd, id), !p && (id != ID_X_ALLVEH || folder_mode()));
}

// Map folder mode swaps the "Xbox name" pickers for "Map card..." buttons.
static void apply_mode_visibility(int p) {
    update_vehicle_texts();
    update_perfect();
    bool f = folder_mode();
    auto vis = [&](int id, int page, bool on) { ShowWindow(GetDlgItem(g_wnd, id), p == page && on ? SW_SHOW : SW_HIDE); };
    vis(ID_B_XBOX_NAME_LBL, 1, !f);
    vis(ID_B_XBOX_NAME, 1, !f);
    vis(ID_B_CARD, 1, f);
    vis(ID_C_XNAME_LBL, 0, !f);
    vis(ID_C_XNAME, 0, !f);
    vis(ID_C_CARD, 0, f);
    set_text(ID_X_MAPLIST_HINT,
             f ? L"Each map goes in its own folder with a name, description and picture: \"Map card...\" on the Build and "
                 L"Convert tabs."
               : L"Which names the \"Xbox name\" lists offer. The map you port takes the name of the map it replaces.");
}

static void show_page(int p) {
    for (int i = 0; i < 6; i++)
        for (int id : g_pages[i]) ShowWindow(GetDlgItem(g_wnd, id), i == p ? SW_SHOW : SW_HIDE);
    apply_mode_visibility(p);
}

// ---------------------------------------------------------------- map cards
static fs::path cards_root() { return appdata_dir(CSIDL_LOCAL_APPDATA) / L"cards"; }
static fs::path build_card_dir() { return mapcard::card_dir(cards_root(), fs::path(get_text(ID_SCEN))); }
// The Convert tab's card: the one this map was written with if it's one of your Xbox outputs, else one per input.
static std::wstring g_conv_card_in = L"\x1";
static fs::path g_conv_card;
static fs::path conv_card_dir() {
    fs::path in(get_text(ID_IN));
    if (in.wstring() != g_conv_card_in) {
        g_conv_card_in = in.wstring();
        // (its own card, the one made for this map, first, as the batch has it: another map's card can name the same
        // folder, and an older card found by its output would name the map's folder another way)
        const fs::path own = mapcard::card_dir(cards_root(), in);
        std::error_code ec;
        g_conv_card = fs::exists(own / "card.txt", ec) ? own : mapcard::find_card_by_output(cards_root(), in);
        if (g_conv_card.empty()) g_conv_card = own;
    }
    return g_conv_card;
}
static std::wstring build_map_name() { return lower(fs::path(get_text(ID_SCEN)).stem().wstring()); }
static std::wstring conv_map_name() {
    return lower(g_conv_own.empty() ? fs::path(get_text(ID_IN)).stem().wstring() : g_conv_own);
}
static mapcard::Card build_card() { return mapcard::load_card(build_card_dir(), N(build_map_name())); }
// A new card's starting name. Older Xbox ports all use stock internal names (that was the only way to get them
// into the menu), so for an Xbox map the file name says more.
static std::wstring conv_card_name() {
    return combo_game(ID_FROM) == Game::Xbox ? lower(fs::path(get_text(ID_IN)).stem().wstring()) : conv_map_name();
}
static mapcard::Card conv_card() { return mapcard::load_card(conv_card_dir(), N(conv_card_name())); }

// Write info.txt / preview.bin next to the map. Returns false (after telling the user) if it can't.
static bool write_card(const fs::path &card_dir, const std::wstring &map_name, const fs::path &map_path,
                       std::wstring &note) {
    mapcard::Card c = mapcard::load_card(card_dir, N(map_name));
    const int was = c.version;
    mapcard::next_version(c, map_path);   // (a changed map: the next release; written by the card below)
    mapcard::Image img;
    bool pic = mapcard::card_image(card_dir, c, img);
    std::string err;
    fs::path folder = map_path.parent_path();
    if (!mapcard::write_folder_files(c, pic ? &img : nullptr, folder, err)) {
        MessageBoxW(g_wnd, W(err).c_str(), L"Halo Map Porter", MB_ICONWARNING);
        return false;
    }
    note = L"Map card: \"" + W(c.name) + L"\" -> " + folder.wstring() + L"\\ (info.txt" + (pic ? L", preview.bin)" : L"; no picture yet)") +
           L", version " + std::to_wstring(c.version) + (c.version != was ? L" (the map changed since the last one)" : L" (the map is the same)");
    c.output = u8(map_path);   // so opening that map later finds this card
    mapcard::save_card(card_dir, c);
    std::error_code ec;
    for (auto &e : fs::directory_iterator(folder, ec)) {
        auto n = e.path().filename().wstring();
        if (_wcsicmp(e.path().extension().wstring().c_str(), L".map") == 0 && _wcsicmp(n.c_str(), map_path.filename().wstring().c_str()) != 0)
            note += L"\nNote: this folder also has " + n + L". The Xbox loads whichever .map it finds first, so delete the other one.";
    }
    return true;
}
// Halo Universal XBE build 20: what a map offers goes into its card's map browser lines (gametypes, a player guess,
// genre suggestions) unless you set them yourself. `rewrite`: info.txt next to the map is written again, with its
// [Vehicles] section (Halo 1 Unlimited's vehicle categories). Returns
// lines for the log ("" = nothing changed). Safe on the worker thread (no windows, no pictures).
static std::string card_traits(const Config &cfg, const fs::path &card_dir, const std::string &map_name, const fs::path &map,
                               const fs::path &rewrite) {
    porter::MapTraits t;
    std::string err;
    if (!porter::analyze_map_traits(cfg, map, t, &err)) return "Map card: couldn't read what the map offers (" + err + ").";
    mapcard::Card c = mapcard::load_card(card_dir, map_name);
    std::string said = mapcard::apply_analysis(c, t.gametypes, t.pmin, t.pmax, t.genres, t.players_why), o;
    if (!said.empty()) {
        mapcard::save_card(card_dir, c);
        if (!rewrite.empty() && !mapcard::write_info_txt(c, rewrite, err)) return "Map card: " + err;
        if (said.find("suggested Genres") != std::string::npos && !t.why_genres.empty()) said += " (" + t.why_genres + ")";
        o = "Map card, for the Halo Universal XBE's map list: " + said + ". Change them under \"Map card...\".";
    }
    // info.txt's [Vehicles], for Halo 1 Unlimited's vehicle-category gametype option
    if (!rewrite.empty()) {
        std::vector<std::pair<std::string, std::string>> rows;
        std::string v;
        for (auto &x : t.vehicle_categories) {
            rows.push_back({x.tag, x.category});
            v += "\n  " + x.tag + " = " + x.category + ": " + x.why;
        }
        if (!mapcard::write_vehicles_section(rewrite, rows, err)) v = "\nVehicle categories not written: " + err;
        else v = t.vehicle_categories.empty() ? "\ninfo.txt [Vehicles]: the map has no vehicles in its palette."
                                              : "\ninfo.txt [Vehicles] (Halo 1 Unlimited's vehicle categories):" + v;
        o += v;
        if (!o.empty() && o[0] == '\n') o.erase(0, 1);
    }
    return o;
}
static bool check_card_folder(const mapcard::Card &c) {
    std::string p = mapcard::folder_problem(c.folder);
    if (p.empty()) return true;
    MessageBoxW(g_wnd, (L"The map card's folder name needs fixing: " + W(p) + L".\n\nOpen \"Map card...\" to change it.").c_str(),
                L"Halo Map Porter", MB_ICONINFORMATION);
    return false;
}
// Convert tab, map folders: the input is already an Xbox map (someone else's port, or one of your builds),
// so nothing gets converted. "Save map card" puts the map in its folder and writes the card.
static bool card_only() {
    return combo_game(ID_TO) == Game::Xbox && folder_mode() && combo_game(ID_FROM) == Game::Xbox;
}
static bool unpack_allowed() { return combo_game(ID_TO) == Game::Xbox && !card_only(); }   // (the Convert tab's Unpack)
static bool same_file(const fs::path &a, const fs::path &b) {
    std::error_code ec;
    return !a.empty() && !b.empty() && fs::exists(a, ec) && fs::exists(b, ec) && fs::equivalent(a, b, ec);
}
// After the card editor closes: if the map is already in the card's folder, refresh info.txt and
// preview.bin there right away, so a card change never needs a rebuild.
static void refresh_card_files(const fs::path &card_dir, const std::wstring &map_name, const fs::path &map_path) {
    std::error_code ec;
    if (map_path.empty() || !fs::is_regular_file(map_path, ec)) return;
    if (!mapcard::folder_problem(mapcard::load_card(card_dir, N(map_name)).folder).empty()) return;
    std::wstring note;
    if (!write_card(card_dir, map_name, map_path, note)) return;
    append_log(L"Updated the map card next to " + map_path.filename().wstring() + L" (no rebuild needed).\n" + note);
}
// The editor's line about where its files go: `map_path` is where the map is or will be for this card.
static std::wstring card_where(const fs::path &map_path, const wchar_t *later) {
    std::error_code ec;
    if (map_path.empty()) return L"";
    if (fs::is_regular_file(map_path, ec))
        return L"The map is already in " + map_path.parent_path().wstring() + L"\\, so Done updates the card there.";
    return std::wstring(L"Goes in ") + map_path.parent_path().wstring() + L"\\ " + later;
}

static void update_invader_status() {
    Config c = make_config();
    set_text(ID_S_INV_STATUS, invader_ok(c) ? L"Invader found - all set" : L"Invader not found: Download or Browse");
}

static HWND g_lamp = nullptr;   // (working, done or failed, at a glance: statuslamp_win.hpp)
static void set_busy(bool b) {
    g_busy = b;
    if (b) { statuslamp::set(g_lamp, statuslamp::kWorking); g_job_start = GetTickCount64(); g_step_start = 0; open_log_file(); }
    if (b) {
        g_last_log = GetTickCount64();
        SetTimer(g_wnd, kHeartbeat, 1000, nullptr);
    } else {
        KillTimer(g_wnd, kHeartbeat);
        clear_heartbeat();
    }
    for (int id : {ID_CONVERT, ID_BUILD, ID_S_INV_DL, ID_PK_CREATE, ID_PK_MANY, ID_BATCH}) EnableWindow(GetDlgItem(g_wnd, id), !b);
    EnableWindow(GetDlgItem(g_wnd, ID_UNPACK), !b && unpack_allowed());
    if (b) {
        ShowWindow(GetDlgItem(g_wnd, ID_OPEN_FOLDER), SW_HIDE);
        ShowWindow(GetDlgItem(g_wnd, ID_OPEN_REPORT), SW_HIDE);
        ShowWindow(GetDlgItem(g_wnd, ID_SEE_LODS), SW_HIDE);
    }
}

static bool same_path(const fs::path &a, const fs::path &b) { return _wcsicmp(a.wstring().c_str(), b.wstring().c_str()) == 0; }
static fs::path xbox_pack_dir(const fs::path &dir);
static std::wstring fit_loose_folder(const std::wstring &folder);
static std::array<fs::path, 3> campaign_outputs(const fs::path &out);
static std::vector<fs::path> campaign_part_outputs(const fs::path &out, int parts);
static const int kMostParts = 12;   // (gameplay parts a level can be split into)

// Convert tab, Xbox output: the file name is the map's name on the Xbox.
static std::wstring conv_xbox_name() {
    std::wstring n = chosen_map(ID_C_XNAME);
    return n.empty() ? lower(g_conv_own) : n;
}

static void update_conv_hint() {
    std::wstring h;
    EnableWindow(GetDlgItem(g_wnd, ID_UNPACK), !g_busy && unpack_allowed());
    SetWindowTextW(GetDlgItem(g_wnd, ID_CONVERT), card_only() ? L"Save map card" : L"Convert");
    set_text(ID_XSHRINK, card_only() ? L"The map is used as it is, so the Xbox tab's conversion options don't apply to it."
                                     : L"Xbox output uses the options on the Xbox tab (map list, size, Perfect Conversion; slots: Weapons && vehicles).");
    if (card_only()) {
        fs::path in(get_text(ID_IN)), out(get_text(ID_OUT));
        std::error_code ec;
        if (same_file(in, out))
            h = L"Already in its folder. \"Save map card\" rewrites its info.txt and preview.bin. Nothing is converted.";
        else if (!out.empty() && fs::exists(out, ec))
            h = out.parent_path().filename().wstring() + L"\\ already has " + out.filename().wstring() +
                L". \"Save map card\" replaces it and rewrites the card.";
        else if (!out.empty())
            h = L"Already an Xbox map. \"Save map card\" copies it into " + out.parent_path().filename().wstring() +
                L"\\ with its card. Nothing is converted.";
    } else if (combo_game(ID_TO) == Game::Xbox && folder_mode()) {
        fs::path out(get_text(ID_OUT));
        if (!out.empty())
            h = L"Goes in its own folder, " + out.parent_path().filename().wstring() +
                L"\\, with its map card (Halo Universal XBE map folders).";
    } else if (combo_game(ID_TO) == Game::Xbox) {
        std::wstring stem = lower(fs::path(get_text(ID_OUT)).stem().wstring());
        int k = find_map(stem);
        if (stem.empty())
            h = L"";
        else if (k >= 0)
            h = L"Replaces " + stem + (expanded_list() ? L" (#" + std::to_wstring(k) + L" in the map pack)" : L"") +
                L" on the Xbox. Don't rename the file afterwards.";
        else
            h = L"\"" + stem + L"\" isn't in the " + map_list_name() +
                L" map list, so it won't replace a map in the Xbox menu. Pick one under \"Xbox name\".";
    }
    set_text(ID_CONV_HINT, h);
}

// Save as was changed by hand: select the matching Xbox name (or none if it isn't one).
static void sync_conv_name_from_out() {
    if (combo_game(ID_TO) != Game::Xbox || folder_mode()) return;
    std::wstring stem = lower(fs::path(get_text(ID_OUT)).stem().wstring());
    int k = find_map(stem);
    int s = k >= 0 ? k + 1 : (!stem.empty() && stem == lower(g_conv_own)) ? 0 : -1;
    SendDlgItemMessageW(g_wnd, ID_C_XNAME, CB_SETCURSEL, s, 0);
}

static void update_out_path() {
    Game to = combo_game(ID_TO);
    EnableWindow(GetDlgItem(g_wnd, ID_SHARE), to == Game::CE);
    EnableWindow(GetDlgItem(g_wnd, ID_C_XNAME), to == Game::Xbox);
    EnableWindow(GetDlgItem(g_wnd, ID_C_XNAME_LBL), to == Game::Xbox);
    EnableWindow(GetDlgItem(g_wnd, ID_C_CARD), to == Game::Xbox);
    fs::path in(get_text(ID_IN));
    if (g_out_manual) {
        if (to == Game::Xbox) sync_conv_name_from_out();
    } else if (!in.empty()) {
        fs::path dir = default_dir(to);
        if (to == Game::Xbox) dir = fs::path(get_text(ID_B_XBOX_OUT)); // the Build tab's Xbox folder, if set
        if (dir.empty() || !fs::is_directory(dir)) dir = in.parent_path();
        fs::path out;
        if (card_only()) {
            // keep the file name; next to the input when it already sits in a folder with the card's name
            std::wstring folder = W(conv_card().folder);
            fs::path xo(get_text(ID_B_XBOX_OUT)), base;
            if (!xo.empty() && fs::is_directory(xo)) base = xo;
            else if (_wcsicmp(in.parent_path().filename().c_str(), folder.c_str()) == 0) base = in.parent_path().parent_path();
            else base = in.parent_path();
            out = base / folder / in.filename();
        } else if (to == Game::Xbox && folder_mode()) {
            const fs::path given = dir;
            dir = xbox_pack_dir(dir);   // (built in the Xbox pack folder, then put where it belongs)
            std::wstring folder = W(conv_card().folder);
            if (!same_path(dir, given)) folder = fit_loose_folder(folder);   // (the map list's 30 characters)
            out = dir / folder / (conv_map_name() + L".map");
        } else if (to == Game::Xbox) {
            std::wstring name = conv_xbox_name();
            out = dir / (name + L".map");
            if (same_path(out, in)) out = dir / L"xbox" / (name + L".map"); // never next to the input under its name
        } else {
            out = dir / in.filename();
            if (out == in) out = in.parent_path() / (in.stem().wstring() + L"_" + (to == Game::CE ? L"ce" : L"mcc") + L".map");
        }
        set_text(ID_OUT, out.wstring());
    }
    update_conv_hint();
}

// Xbox name picked: the output file takes that name (in the same folder).
static void on_conv_name_chosen() {
    if (!g_out_manual) { update_out_path(); return; }
    if (sel(ID_C_XNAME) < 0) return;
    fs::path out(get_text(ID_OUT));
    if (!out.empty()) set_text(ID_OUT, (out.parent_path() / (conv_xbox_name() + L".map")).wstring());
    update_conv_hint();
}

static std::wstring g_last_scen = L"\x1";

static void refresh_build_names() {
    g_build_own = lower(fs::path(get_text(ID_SCEN)).stem().wstring());
    fill_map_combo(ID_B_XBOX_NAME, g_build_own, chosen_map(ID_B_XBOX_NAME));
    // a scenario picked (not just the box losing focus): the Xbox tab's windows are for it now
    std::wstring s = get_text(ID_SCEN);
    if (s != g_last_scen) {
        g_last_scen = s;
        if (build_scenario_set()) set_xbox_for(1);
        else update_xbox_for();
    }
}

// The Standard/Expanded choice changed: refill both name lists, keeping the picks that still exist.
static void on_map_list_changed() {
    std::wstring b = chosen_map(ID_B_XBOX_NAME), c = chosen_map(ID_C_XNAME);
    bool custom = sel(ID_C_XNAME) < 0;
    fill_map_combo(ID_B_XBOX_NAME, g_build_own, b);
    fill_map_combo(ID_C_XNAME, g_conv_own, c);
    if (custom || !g_out_manual) update_out_path();
    else on_conv_name_chosen();
    update_conv_hint();
}

static std::wstring g_last_in = L"\x1";

static void on_input_chosen() {
    fs::path in(get_text(ID_IN));
    if (in.wstring() == g_last_in) return; // unchanged (e.g. the box just lost focus)
    g_last_in = in.wstring();
    g_conv_card_in = L"\x1";   // look the card up again
    std::string name;
    Game g = fs::exists(in) ? detect_game(in, &name) : Game::Unknown;
    g_conv_own = g != Game::Unknown && !name.empty() ? W(name) : in.stem().wstring();
    fill_map_combo(ID_C_XNAME, g_conv_own, L"");
    if (g != Game::Unknown) {
        SendDlgItemMessageW(g_wnd, ID_FROM, CB_SETCURSEL, (int)g, 0);
        std::wstring msg = L"Detected: " + W(game_name(g)) + L" map \"" + W(name) + L"\"";
        std::wstring stem = in.stem().wstring();
        if (_wcsicmp(stem.c_str(), W(name).c_str()) != 0 && !(g == Game::Xbox && folder_mode()))   // map folders load any file name
            msg = W(game_name(g)) + L" map \"" + W(name) + L"\" - renamed, won't load as \"" + stem + L"\"";
        set_text(ID_DETECT, msg);
        // Xbox, unless the map already is one: then Custom Edition, or Xbox when it's going into a map folder build
        // (someone else's port).
        Game to = g != Game::Xbox || folder_mode() ? Game::Xbox : Game::CE;
        SendDlgItemMessageW(g_wnd, ID_TO, CB_SETCURSEL, (int)to, 0);
        // already in a map folder? start its card from that folder's info.txt / preview.bin
        fs::path grand = in.parent_path().parent_path(), xo(get_text(ID_B_XBOX_OUT));
        bool in_maps = g == Game::Xbox && (_wcsicmp(grand.filename().c_str(), L"maps") == 0 || same_path(grand, xo));
        std::string what;
        if (mapcard::import_card(conv_card_dir(), in, in_maps))
            append_log(L"Map card started from the map's folder, " + in.parent_path().filename().wstring() + L"\\.");
        // from an MCC mod (Steam Workshop item)? start its card from the mod's title, description and thumbnail
        else if (mapcard::import_mcc_mod_card(conv_card_dir(), in, N(conv_card_name()), what) && folder_mode())
            append_log(W(what) + L" \"Map card...\" to change it.");
        // from a downloaded maps catalog (a .csv near the map) and the screenshot beside the map
        else if (mapcard::import_catalog_card(conv_card_dir(), in, N(conv_card_name()), what) && folder_mode())
            append_log(W(what) + L" \"Map card...\" to change it.");
    } else if (fs::exists(in)) {
        set_text(ID_DETECT, L"Couldn't recognize this file as a Halo CE map");
    }
    g_out_manual = false;
    update_out_path();
    // a map picked: the Xbox tab's windows are for it now
    if (g != Game::Unknown) set_xbox_for(0);
    else update_xbox_for();
}

// The Settings tab's "Clear temp files": the working files the app deletes by itself as it goes (extracted maps and the
// Level and Showcase windows' files beyond "Maps kept unpacked", work folders), all of them now. The next conversion of
// a map extracts it again; its window measures it again.
static void save_last_prepared();
// Another copy of the app open (its window), which may be using the work folders.
static bool another_copy_open() {
    bool found = false;
    EnumWindows([](HWND w, LPARAM p) -> BOOL {
        wchar_t cls[64];
        if (w != g_wnd && GetClassNameW(w, cls, 64) && wcscmp(cls, L"HaloMapPorter") == 0) { *(bool *)p = true; return FALSE; }
        return TRUE;
    }, (LPARAM)&found);
    return found;
}

static void clear_temp_files() {
    if (g_busy) return;
    if (another_copy_open()) {
        MessageBoxW(g_wnd, L"Another copy of Halo Map Porter is open, and may be converting with these files. Close it first.",
                    L"Halo Map Porter", MB_ICONINFORMATION);
        return;
    }
    Config cfg = make_config();
    uint64_t now = porter::working_files_size(cfg);
    wchar_t q[600];
    swprintf(q, 600, L"Delete the app's temporary files (%.1f GB)?\n\nThat's the maps' extracted tags (kept so converting a map "
                     L"again skips extracting it) and the work folders conversions leave behind, including the tags the "
                     L"last conversion prepared (Convert then prepares the map again), and the Level and Showcase windows' "
                     L"measurements of maps (a map's window measures it again when next opened).\n\nYour converted maps, "
                     L"picks (your waypoints, showcase cameras and QC), map cards, reports and LOD library stay.",
             now / 1073741824.0);
    if (MessageBoxW(g_wnd, q, L"Halo Map Porter", MB_YESNO | MB_ICONQUESTION) != IDYES) return;
    HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    std::string what;
    uint64_t freed = porter::clear_working_files(cfg, what);
    SetCursor(old);
    // (the prepared tags are gone: nothing to build from or open the windows on)
    g_last_update.clear();
    g_last_lods.clear();
    g_last_update_key.clear();
    g_last_models_key.clear();
    g_last_build_key.clear();
    save_last_prepared();
    ShowWindow(GetDlgItem(g_wnd, ID_SEE_LODS), SW_HIDE);
    wchar_t b[300];
    swprintf(b, 300, L"Cleared the temporary files: %hs (%.1f GB freed).", what.c_str(), freed / 1073741824.0);
    append_log(b);
}

// The Settings tab's "Read perf logs...": each log's report in the log (and in a text file beside the first), and with
// several, them side by side.
static void read_perf_logs() {
    if (g_busy) {
        MessageBoxW(g_wnd, L"Wait for the conversion to finish first (the log is in use).", L"Halo Map Porter", MB_ICONINFORMATION);
        return;
    }
    std::vector<fs::path> files = pick_files(ini_get(L"perf_dir"), L"Perf logs (*.csv)\0*.csv\0All files\0*.*\0");
    if (files.empty()) return;
    ini_set(L"perf_dir", files[0].parent_path().wstring());
    std::sort(files.begin(), files.end());   // (by name: a map's logs in the order they were made)
    std::vector<perflog::Log> logs;
    std::string text, errs;
    for (auto &f : files) {
        perflog::Log l;
        std::string err;
        if (!perflog::load(f, l, err)) { errs += err + "\n"; continue; }
        text += perflog::report(l) + "\n";
        logs.push_back(std::move(l));
    }
    if (logs.empty()) {
        MessageBoxW(g_wnd, W(errs).c_str(), L"Halo Map Porter", MB_ICONWARNING);
        return;
    }
    if (logs.size() > 1) text += perflog::compare(logs);
    SetWindowTextW(g_log, L"");
    if (!errs.empty()) append_log(W(errs));
    append_log(W(text));
    fs::path out = files[0].parent_path() / (files[0].stem().wstring() + (logs.size() > 1 ? L"_compared.txt" : L"_report.txt"));
    std::string crlf;
    for (char c : text) { if (c == '\n') crlf += '\r'; crlf += c; }
    std::ofstream o(out, std::ios::binary);
    if (o << crlf) {
        o.close();
        append_log(L"Saved as " + out.wstring());
        g_last_report = out.wstring();   // ("Open report" opens it)
        ShowWindow(GetDlgItem(g_wnd, ID_OPEN_REPORT), SW_SHOW);
    }
    SendMessageW(g_log, EM_SETSEL, 0, 0);
    SendMessageW(g_log, EM_SCROLLCARET, 0, 0);   // (from the top)
}

// ---------------------------------------------------------------- jobs
// What a job's prepared tags were made from (prepared_key, models_key, build_key; empty: not for Convert to build from).
// `set`: from a conversion, build or Unpack (the last prepared tags are then these, or none).
struct Keys { std::string tags, models, build; bool set = false; };
struct Done {
    bool ok;
    std::wstring msg, output, report, lods, update;
    Keys key;                 // what was converted (with `update`)
    bool open_lods = false;   // prepared for the LODs window: open it
    std::wstring oversize;    // built for the big-map limit: over the standard Xbox's 47 MB (said loudly)
};

// `prepared`: the map was only prepared (Unpack, or for the LODs window), not built.
// `measured`: only measured (nothing to open or build from).
static void finish(const Result &r, const std::string &what, const Keys &key = {}, bool open_lods = false, bool prepared = false,
                   bool measured = false) {
    auto *d = new Done{r.ok, L"", W(u8(r.output)), W(u8(r.report)), W(u8(r.lods)), W(u8(r.update)), key, open_lods};
    if (r.ok && measured) {
        d->msg = W("DONE: " + what + ".");
    } else if (r.ok && open_lods) {
        d->msg = W("DONE: " + what + ". The map isn't built yet: the LODs window's \"Build the map\" builds it.");
    } else if (r.ok && prepared) {
        d->msg = W("DONE: " + what + ". The map isn't built yet: the Xbox tab's windows open on it now, and Convert builds "
                   "from it while the map and the options it was prepared with stay the same.");
    } else if (r.ok) {
        std::ostringstream s;
        s << "DONE: " << what << " -> " << u8(r.output) << "\n   " << r.changes.size() << " automatic fixes, "
          << r.warnings.size() << " warnings. Report: " << u8(r.report);
        for (auto &c : r.changes)
            if (c.rfind("[size]", 0) == 0) {   // (over the 47 MB: built for the big-map limit)
                std::smatch sm;   // (its size as the Xbox's limit counts it: uncompressed, from invader-info)
                static const std::regex unc(R"(Uncompressed size:\s+([\d.]+))");
                d->oversize = std::regex_search(r.info, sm, unc) ? W(sm[1].str()) + L" MB" : L"over 47 MB";
                s << "\n\n   !!! OVER 47 MB: this map doesn't fit a standard Xbox. It was built for the big-map limit (115 MB) and "
                     "needs a modded Xbox with the big-map XBE. !!!";
            }
        d->msg = W(s.str());
    } else {
        d->msg = W("FAILED: " + what + " failed:\n" + r.error);
    }
    PostMessageW(g_wnd, WM_APP_DONE, 0, (LPARAM)d);
}

// "Save map card": an Xbox map goes into its folder as it is (copied unless it's already there) with its card.
static void save_map_card() {
    fs::path in(get_text(ID_IN)), out(get_text(ID_OUT));
    if (!fs::exists(in)) { MessageBoxW(g_wnd, L"Pick a map first.", L"Halo Map Porter", MB_ICONINFORMATION); return; }
    if (out.empty()) { MessageBoxW(g_wnd, L"Choose where the map goes (Save as).", L"Halo Map Porter", MB_ICONINFORMATION); return; }
    if (!check_card_folder(conv_card())) return;
    bool same = same_file(in, out);
    if (!same && fs::exists(out) &&
        MessageBoxW(g_wnd, (out.filename().wstring() + L" already exists in that folder. Replace it?").c_str(), L"Halo Map Porter",
                    MB_YESNO | MB_ICONQUESTION) != IDYES)
        return;
    std::wstring note;
    std::string traits;
    {
        HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
        traits = card_traits(make_config(), conv_card_dir(), N(conv_card_name()), in, fs::path());
        SetCursor(old);
    }
    if (!write_card(conv_card_dir(), conv_card_name(), out, note)) return;
    save_settings();
    SetWindowTextW(g_log, L"");
    append_log(L"Map card for " + in.filename().wstring() + L" (already an Xbox map, so nothing is converted)");
    append_log(note);
    if (!traits.empty()) append_log(W(traits));
    if (same) {
        auto *d = new Done{true, L"DONE: Map card saved -> " + out.parent_path().wstring() + L"\\", out.wstring(), L""};
        PostMessageW(g_wnd, WM_APP_DONE, 0, (LPARAM)d);
        return;
    }
    set_busy(true);
    append_log(L"Copying " + in.filename().wstring() + L"...");
    std::thread([in, out] {
        std::error_code ec;
        fs::path part = out;
        part += L".part";
        copy_over(in, part, ec);
        if (!ec && !MoveFileExW(part.c_str(), out.c_str(), MOVEFILE_REPLACE_EXISTING))
            ec = std::error_code((int)GetLastError(), std::system_category());
        Done *d;
        if (ec) {
            fs::remove(part, ec);
            d = new Done{false, L"FAILED: Couldn't copy the map into " + out.parent_path().wstring() + L"\\.", L"", L""};
        } else {
            d = new Done{true, L"DONE: Map card saved, map copied -> " + out.wstring(), out.wstring(), L""};
        }
        PostMessageW(g_wnd, WM_APP_DONE, 0, (LPARAM)d);
    }).detach();
}

// Weapons & vehicles picks, saved per input map (or scenario).
static fs::path picks_file(const fs::path &input) {
    std::wstring k = lower(input.wstring());
    uint64_t h = 1469598103934665603ull;
    for (wchar_t c : k) { h ^= (uint64_t)c; h *= 1099511628211ull; }
    wchar_t hex[24];
    swprintf(hex, 24, L"%016llx", (unsigned long long)h);
    return appdata_dir(CSIDL_LOCAL_APPDATA) / L"picks" / (lower(input.stem().wstring()) + L"_" + hex + L".txt");
}
static std::map<std::string, std::string> load_picks(const fs::path &input) {
    std::map<std::string, std::string> picks;
    std::ifstream f(picks_file(input));
    std::string l;
    while (std::getline(f, l)) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        size_t tab = l.find('\t');
        if (tab != std::string::npos && tab > 0) picks[l.substr(0, tab)] = l.substr(tab + 1);
    }
    return picks;
}
static void save_picks(const fs::path &input, const std::map<std::string, std::string> &picks) {
    fs::path p = picks_file(input);
    std::error_code ec;
    if (picks.empty()) { fs::remove(p, ec); return; }
    fs::create_directories(p.parent_path(), ec);
    std::ofstream f(p, std::ios::binary);
    for (auto &[from, to] : picks) f << from << '\t' << to << '\n';
}

// The weapons & vehicles window's vehicle slots, kept in the picks file as "#slot0".."#slot2" (the vehicle the
// Warthogs, Ghosts and Scorpions gametypes spawn; none: the Xbox's own).
static void split_slots(std::map<std::string, std::string> &picks, std::string slots[3]) {
    for (int i = 0; i < 3; i++) {
        auto it = picks.find("#slot" + std::to_string(i));
        slots[i] = it == picks.end() ? std::string() : it->second;
        if (it != picks.end()) picks.erase(it);
    }
}
// The map's picks and slots, into the options for its conversion.
static void apply_map_picks(Config &cfg, const fs::path &in) {
    cfg.xbox_replace = load_picks(in);
    split_slots(cfg.xbox_replace, cfg.xbox_vehicle_slots);
}

// The scripts window's edits, kept per input map (or scenario) as a folder of .hsc files: used for every game it's
// converted (or built) for, when there are any (Config::user_scripts).
static fs::path scripts_dir(const fs::path &input) {
    fs::path p = picks_file(input);
    return appdata_dir(CSIDL_LOCAL_APPDATA) / L"scripts" / p.stem();
}
static bool has_user_scripts(const fs::path &input) {
    std::error_code ec;
    for (auto it = fs::directory_iterator(scripts_dir(input), ec); !ec && it != fs::directory_iterator(); it.increment(ec))
        if (lower(it->path().extension().wstring()) == L".hsc") return true;
    return false;
}
static void apply_user_scripts(Config &cfg, const fs::path &input) {
    cfg.user_scripts = has_user_scripts(input) ? scripts_dir(input) : fs::path();
}

// Which map the Xbox tab's windows (weapons & vehicles, level, LODs) are for: 0 the Convert tab's, 1 the Build tab's.
// It follows what you do with a map, never which tab you look at: picking a map on the Convert tab (or converting one
// for the Xbox) makes it the Convert tab's, picking a scenario on the Build tab (or building one for the Xbox) the Build
// tab's, and the Xbox tab's "Map" list picks either. When the chosen tab has no map, the other's is used.
static int g_x_for = 0;
static bool g_loading = true;   // (filling the boxes from the last session isn't picking a map)
static bool convert_map_set() { fs::path p(get_text(ID_IN)); return !p.empty() && fs::exists(p); }
static bool build_scenario_set() { fs::path p(get_text(ID_SCEN)); return !p.empty() && fs::exists(p); }
static int xbox_for() {
    bool c = convert_map_set(), b = build_scenario_set();
    if (g_x_for == 1 ? b : c) return g_x_for;
    return c ? 0 : b ? 1 : g_x_for;
}
static void update_xbox_for() {
    HWND c = GetDlgItem(g_wnd, ID_X_FOR);
    if (!c) return;
    fs::path in(get_text(ID_IN)), scen(get_text(ID_SCEN));
    std::wstring a = L"Convert tab: " + (convert_map_set() ? in.filename().wstring() : std::wstring(L"(no map picked)")),
                 b = L"Build tab: " + (build_scenario_set() ? scen.filename().wstring() : std::wstring(L"(no scenario picked)"));
    SendMessageW(c, CB_RESETCONTENT, 0, 0);
    SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)a.c_str());
    SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)b.c_str());
    SendMessageW(c, CB_SETCURSEL, xbox_for(), 0);
}
static void set_xbox_for(int which) {
    if (g_loading) return;
    g_x_for = which;
    ini_set(L"x_for", std::to_wstring(which));
    update_xbox_for();
}

// The map the Xbox tab's windows are for (xbox_for): the Convert tab's map, or the Build tab's scenario.
static bool contents_input(fs::path &in, Game &game) {
    if (xbox_for() == 0) {
        in = fs::path(get_text(ID_IN));
        game = combo_game(ID_FROM);
        if (game == Game::Unknown || game == Game::Xbox) game = detect_game(in);
        return convert_map_set();
    }
    in = fs::path(get_text(ID_SCEN));
    game = Game::Unknown;
    return build_scenario_set();
}

// What changes a map's contents (the weapons & vehicles window's measurement): the input file and the Xbox tab's
// content options.
static std::string contents_key(const Config &cfg, const fs::path &in, bool with_choices = true) {
    std::error_code ec;
    auto mt = fs::last_write_time(in, ec);
    std::string key = N(lower(in.wstring())) + "|" + std::to_string((long long)mt.time_since_epoch().count()) + "|" +
                      (cfg.xbox_use_stock_versions ? "s" : "-") + (cfg.xbox_keep_all_vehicles ? "a" : "-") +
                      (cfg.xbox_make_lods ? "l" : "-") + std::to_string(cfg.xbox_trim_models) + std::to_string(cfg.xbox_compress_animations) + "|" +
                      (cfg.xbox_foliage_cards ? "f" + std::to_string(cfg.xbox_foliage_cards) + "|" : "") +
                      cfg.xbox_other_weapons + (cfg.xbox_perfect ? "|perfect" : "") +
                      (cfg.xbox_map_options.empty() ? "" : "|o" + cfg.xbox_map_options);
    for (auto &w : cfg.xbox_keep_weapons) key += "|k" + w;
    for (auto &[w, r] : cfg.xbox_weapon_replacements) key += "|r" + w + "=" + r;
    fs::path lib = !cfg.lod_library.empty() ? cfg.lod_library : cfg.cache_dir / "lod_library";   // (models' choices)
    for (auto f : {"choices.txt", "skip.txt"}) {
        if (!with_choices) break;
        auto t = fs::last_write_time(lib / f, ec);
        key += "|" + std::to_string(ec ? 0LL : (long long)t.time_since_epoch().count());
    }
    return key;
}

static std::string hashed(const std::string &k) {
    uint64_t h = 1469598103934665603ULL;
    for (unsigned char c : k) h = (h ^ c) * 1099511628211ULL;
    char b[24];
    snprintf(b, sizeof b, "%016llx", (unsigned long long)h);
    return b;
}

// What a conversion's prepared tags were made from, as far as the Xbox tab's windows go: the input and the options
// that change which tags the map has, but not the models' levels of detail and trims or their choices (the windows
// that use the tags do the models again with those as they are then: models_key). Hashed (kept in the settings file).
static std::string prepared_key(const Config &cfg, const fs::path &in) {
    std::error_code ec;
    auto mt = fs::last_write_time(in, ec);
    std::string key = N(lower(in.wstring())) + "|" + std::to_string((long long)mt.time_since_epoch().count()) + "|" +
                      (cfg.xbox_use_stock_versions ? "s" : "-") + (cfg.xbox_keep_all_vehicles ? "a" : "-") +
                      std::to_string(cfg.xbox_compress_animations) + "|" + cfg.xbox_other_weapons + "|" +
                      cfg.xbox_vehicle_slots[0] + "|" + cfg.xbox_vehicle_slots[1] + "|" + cfg.xbox_vehicle_slots[2] +
                      (cfg.xbox_perfect ? "|perfect" : "");
    for (auto &w : cfg.xbox_keep_weapons) key += "|k" + w;
    for (auto &[w, r] : cfg.xbox_weapon_replacements) key += "|r" + w + "=" + r;
    return hashed(key);
}
// The models' options, done again on prepared tags (a build from them, the LODs window): levels of detail (the map's,
// Bungie's), trims, the LOD library.
static std::string models_key(const Config &cfg) {
    char b[64];
    snprintf(b, sizeof b, "%d%d%d|%s", (int)cfg.xbox_make_lods, (int)cfg.xbox_lod_stock_models, cfg.xbox_trim_models,
             cfg.xbox_foliage_cards ? ("f" + std::to_string(cfg.xbox_foliage_cards) + "|").c_str() : "");
    return hashed(b + u8(cfg.lod_library));
}
// Everything a conversion's prepared tags were made from (xbox_prepare_key: every option, the weapons & vehicles
// picks and the Level choices in `cfg`; the models' choices in the LOD library), and the input as it is: the same, and
// Convert builds from them.
static std::string build_key(const Config &cfg, const fs::path &in) {
    std::error_code ec;
    auto mt = fs::last_write_time(in, ec);
    auto size = fs::file_size(in, ec);
    std::string key = N(lower(in.wstring())) + "|" + std::to_string((long long)mt.time_since_epoch().count()) + "|" +
                      std::to_string((unsigned long long)size) + "|" + xbox_prepare_key(cfg);
    fs::path lib = !cfg.lod_library.empty() ? cfg.lod_library : cfg.cache_dir / "lod_library";
    for (auto f : {"choices.txt", "skip.txt"}) {
        auto t = fs::last_write_time(lib / f, ec);
        key += "|" + std::to_string(ec ? 0LL : (long long)t.time_since_epoch().count());
    }
    return hashed(key);
}
// The keys a job's prepared tags get (Done::key).
static Keys keys_for(const Config &cfg, const fs::path &in, bool for_convert) {
    return Keys{prepared_key(cfg, in), models_key(cfg), for_convert ? build_key(cfg, in) : std::string(), true};
}

// Kept in the settings file (and read back at start: the tags are still there, in the cache's work folder).
static void save_last_prepared() {
    ini_set(L"last_update", g_last_update);
    ini_set(L"last_lods", g_last_lods);
    ini_set(L"last_tags_key", W(g_last_update_key));
    ini_set(L"last_models_key", W(g_last_models_key));
    ini_set(L"last_build_key", W(g_last_build_key));
    ini_set(L"last_was_build", g_last_was_build ? L"1" : L"0");
}
static void load_last_prepared() {
    std::error_code ec;
    g_last_update = ini_get(L"last_update");
    if (g_last_update.empty() || !fs::exists(fs::path(g_last_update), ec)) {
        g_last_update.clear();
        return;
    }
    g_last_lods = ini_get(L"last_lods");
    if (!g_last_lods.empty() && !fs::exists(fs::path(g_last_lods), ec)) g_last_lods.clear();
    g_last_update_key = N(ini_get(L"last_tags_key"));
    g_last_models_key = N(ini_get(L"last_models_key"));
    g_last_build_key = N(ini_get(L"last_build_key"));
    g_last_was_build = ini_get(L"last_was_build") == L"1";
}

// A convert/build for the Xbox that didn't fit was measured for the window as well: keep that, and say so.
static void keep_measurement(Result &r, const std::string &key, const std::shared_ptr<ContentAnalysis> &m) {
    if (!m || m->map_name.empty()) return;
    contentsui::remember(key, m);
    if (!r.ok)
        r.error += "\nThe Xbox tab's \"Weapons & vehicles...\" window has already measured this map: it shows what each "
                   "weapon and vehicle costs and what you could replace them with.";
}

static void apply_shader_picks(Config &cfg, const fs::path &input);
static std::string shaders_key(const Config &cfg, const fs::path &in);

// The map a conversion's prepared tags build to (its update.txt's "output" line; empty if it can't be read).
static fs::path update_output(const fs::path &update) {
    std::ifstream f(update, std::ios::binary);
    std::string l;
    while (std::getline(f, l)) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        if (l.rfind("output\t", 0) == 0) return fs::u8path(l.substr(7));
    }
    return {};
}

// The LODs window is for the Xbox map, and its "Build the map" converts with the Convert tab as it is: a Convert tab
// set to another game is switched to Xbox first, with the Save as that goes with it (one chosen for the other game is
// that game's maps folder, the wrong place for an Xbox map and its card). Returns a line for the log ("" = it was Xbox).
static std::wstring ensure_xbox_output() {
    Game to = combo_game(ID_TO);
    if (to == Game::Xbox) return L"";
    SendDlgItemMessageW(g_wnd, ID_TO, CB_SETCURSEL, (int)Game::Xbox, 0);
    g_out_manual = false;
    update_out_path();
    return L"\"To game\" on the Convert tab was " + W(game_name(to)) + L"; the LODs window is for the Xbox map, so it's "
           L"Xbox now. Save as: " + get_text(ID_OUT);
}

// The Xbox tab's "LODs...": the LODs window on the last conversion of this map with these options; if there isn't one,
// the map is first prepared as far as the window (no map built: the window's "Build the map" builds it).
static void open_lods() {
    fs::path in;
    Game game;
    if (!contents_input(in, game)) {
        MessageBoxW(g_wnd, L"Pick a map on the Convert tab (or a scenario on the Build tab) first.", L"Halo Map Porter",
                    MB_ICONINFORMATION);
        return;
    }
    if (g_busy) {
        MessageBoxW(g_wnd, L"Wait for the conversion to finish first.", L"Halo Map Porter", MB_ICONINFORMATION);
        return;
    }
    bool build = game == Game::Unknown;
    std::wstring to_note = build ? L"" : ensure_xbox_output();
    save_settings();
    Config cfg = make_config();
    apply_xbox_options(cfg);
    std::string pkey = prepared_key(cfg, in);
    // Where "Build the map" will put it: the Convert tab's "Save as", or the Build tab's Xbox folder.
    fs::path out;
    if (!build) {
        out = fs::path(get_text(ID_OUT));
        if (out.empty()) { MessageBoxW(g_wnd, L"Choose where to save the converted map first.", L"Halo Map Porter", MB_ICONINFORMATION); return; }
        if (fs::exists(out) && fs::exists(in) && fs::equivalent(in, out)) {
            MessageBoxW(g_wnd, L"The output would overwrite the input map. Pick a different output file.", L"Halo Map Porter", MB_ICONWARNING);
            return;
        }
    } else {
        fs::path folder(get_text(ID_B_XBOX_OUT));
        if (folder.empty() || !fs::is_directory(folder)) {
            MessageBoxW(g_wnd, L"Choose an existing output folder for the Xbox on the Build tab first.", L"Halo Map Porter", MB_ICONINFORMATION);
            return;
        }
        std::wstring name = chosen_map(ID_B_XBOX_NAME);
        if (name.empty()) name = in.stem().wstring();
        out = folder / (name + L".map");
        if (folder_mode()) {
            mapcard::Card card = build_card();
            if (!card.folder.empty()) out = folder / W(card.folder) / (build_map_name() + L".map");
        }
    }
    // The last conversion (or Unpack) of this map with these options, going to the same place: open the window on it;
    // when only the models' options changed since, their levels of detail and trims are done again on its tags first
    // (seconds), not the whole map.
    // (tags prepared for the LODs window alone carry pkey + "L": the window opens on them, but Convert won't build them)
    if (!g_last_lods.empty() && !g_last_update.empty() && (g_last_update_key == pkey || g_last_update_key == pkey + "L") &&
        fs::exists(fs::path(g_last_lods)) &&
        fs::exists(fs::path(g_last_update)) && same_path(update_output(fs::path(g_last_update)), out)) {
        if (!to_note.empty()) append_log(to_note);
        if (g_last_models_key == models_key(cfg)) {
            PostMessageW(g_wnd, WM_COMMAND, ID_SEE_LODS, 0);
            return;
        }
        Config rc = cfg;
        apply_map_picks(rc, in);
        apply_shader_picks(rc, in);
        apply_user_scripts(rc, in);
        Keys k{g_last_update_key, models_key(rc), g_last_build_key, true};   // (the tags as they were prepared: Convert can still build from them)
        fs::path update(g_last_update);
        set_busy(true);
        SetWindowTextW(g_log, L"");
        append_log(L"Redoing the models of " + in.filename().wstring() + L" with the Xbox tab's options now, on the tags "
                   L"already prepared (the rest of the map as it was)...");
        std::thread([=] {
            Result r = redo_xbox_models(rc, update, post_log);
            finish(r, "Redid the models' levels of detail and trims for the LODs window", k, true);
        }).detach();
        return;
    }
    // A map folder (Halo Universal XBE) gets its card now, as a conversion's does (the map built later goes in it).
    std::wstring card_note;
    if (folder_mode()) {
        if (!build && (!check_card_folder(conv_card()) || !write_card(conv_card_dir(), conv_card_name(), out, card_note))) return;
        if (build && (!check_card_folder(build_card()) || !write_card(build_card_dir(), build_map_name(), out, card_note))) return;
    }
    g_last_was_build = build;
    apply_map_picks(cfg, in);
    apply_shader_picks(cfg, in);
    apply_user_scripts(cfg, in);
    cfg.xbox_prepare_only = true;
    // Only the models: the window lists them and makes their levels of detail; its "Build the map" converts the map
    // (minutes, not the half hour a whole conversion's preparing takes on a big campaign level).
    cfg.xbox_lods_only = true;
    bool share = checked(build ? ID_B_SHARE : ID_SHARE);
    Keys k = keys_for(cfg, in, !build);
    k.tags += "L";
    k.build.clear();
    std::string lkey = shaders_key(cfg, in);
    set_busy(true);
    SetWindowTextW(g_log, L"");
    append_log(L"Preparing the models of " + in.filename().wstring() + L" for the LODs window (only them: its \"Build the map\" converts the map)");
    if (!to_note.empty()) append_log(to_note);
    if (!card_note.empty()) append_log(card_note);
    std::thread([=] {
        Result r = build ? build_from_tags(cfg, in, Game::Xbox, out, share, post_log)
                         : convert_map(cfg, in, game, Game::Xbox, out, share, post_log);
        if (r.ok) shadersui::remember(lkey, r.shaders);
        finish(r, "Prepared " + in.filename().u8string() + " for the LODs window", k, true);
    }).detach();
}

static void open_contents() {
    fs::path in;
    Game game;
    if (!contents_input(in, game)) {
        MessageBoxW(g_wnd, L"Pick a map on the Convert tab (or a scenario on the Build tab) first.", L"Halo Map Porter",
                    MB_ICONINFORMATION);
        return;
    }
    if (g_busy) {
        MessageBoxW(g_wnd, L"Wait for the conversion to finish first.", L"Halo Map Porter", MB_ICONINFORMATION);
        return;
    }
    save_settings();
    Config cfg = make_config();
    apply_xbox_options(cfg);
    apply_map_picks(cfg, in);   // (the slots: the prepared tags' key has them)
    std::string key = contents_key(cfg, in);
    auto picks = load_picks(in);
    std::string slots[3];
    split_slots(picks, slots);
    // The last conversion of this map, with these options: measured from the tags it prepared (seconds), not by
    // preparing the map again.
    fs::path prepared = !g_last_update.empty() && g_last_update_key == prepared_key(cfg, in) ? fs::path(g_last_update) : fs::path();
    bool ok = contentsui::edit_picks(
        g_wnd, L"Weapons & vehicles - " + in.filename().wstring(), key,
        [cfg, in, game, prepared](ContentAnalysis &a, const Log &log) {
            if (!prepared.empty() && fs::exists(prepared)) {
                if (measure_prepared(cfg, prepared, a, log)) return true;
                log("(" + a.error + " Preparing the map again to measure it.)");
            }
            return analyze_xbox_contents(cfg, in, game, a, log);
        }, picks, slots);
    if (ok) {
        auto all = picks;
        for (int i = 0; i < 3; i++)
            if (!slots[i].empty()) all["#slot" + std::to_string(i)] = slots[i];
        save_picks(in, all);
        append_log(picks.empty() ? L"Weapons & vehicles: no picks for " + in.filename().wstring() + L"."
                                 : L"Weapons & vehicles: " + std::to_wstring(picks.size()) + L" pick" + (picks.size() == 1 ? L"" : L"s") +
                                       L" saved for " + in.filename().wstring() + L"; they're used when you convert it for the Xbox.");
    }
}

// The level shaders window's choices, saved per input map (or scenario) next to its weapons & vehicles picks.
static fs::path shader_picks_file(const fs::path &input) {
    fs::path p = picks_file(input);
    p.replace_extension(L".shaders.txt");
    return p;
}
// A map file's name without its extension, lower case (a stock map's bot file: maps\\bots\\<this>.txt).
static std::string in_stem_lower(const fs::path &input) {
    std::string m = u8(input.stem().wstring());
    for (auto &c : m) c = (char)tolower((unsigned char)c);
    return m;
}
static shadersui::Picks load_shader_picks(const fs::path &input) {
    shadersui::Picks picks;
    std::ifstream f(shader_picks_file(input));
    std::string l;
    while (std::getline(f, l)) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        size_t tab = l.find('\t');
        if (tab == std::string::npos) continue;
        std::string k = l.substr(0, tab), v = l.substr(tab + 1);
        if (k == "mode") picks.mode = std::clamp(atoi(v.c_str()), 0, 2);
        else if (k == "drop" && !v.empty()) picks.drops.insert(v);
        else if (k == "fogdist") picks.fog_distance = std::max(0.0, atof(v.c_str()));
        else if (k == "fogstart") picks.fog_start = atof(v.c_str());
        else if (k == "fog") {
            picks.fog = std::clamp(atoi(v.c_str()), 0, 3);
            size_t t2 = v.find('\t');
            if (t2 != std::string::npos) picks.fog_scale = std::clamp(atof(v.c_str() + t2 + 1), 0.1, 1.0);
        } else if (k == "tinypx") picks.tiny_px = std::max(0.0, atof(v.c_str()));
        else if (k == "weather") picks.weather = std::clamp(atoi(v.c_str()), 0, 3);
        else if (k == "riders") picks.riders = atoi(v.c_str()) ? 1 : 0;
        else if (k == "props") picks.props = std::max(0, std::min(2, atoi(v.c_str())));
        else if (k == "sky") picks.sky = atoi(v.c_str()) ? 1 : 0;
        else if (k == "effects") picks.effects = std::clamp(atoi(v.c_str()), 0, 2);
        else if (k == "lights") picks.lights = std::clamp(atoi(v.c_str()), 0, 2);
        else if (k == "scqc") picks.showcase_qc = v;
        else if (k == "scqcshots") picks.showcase_qc_shots = v;
        else if (k == "scqcnote") picks.showcase_qc_note = v;
        // (an older "scenery" line, a distance, is left out: it popped big things in and out of view)
    }
    // (the map's own showcase flythrough: a file of its own beside them, showcase.txt's text)
    fs::path sf = shader_picks_file(input);
    sf.replace_extension(L".showcase.txt");
    std::ifstream sc(sf, std::ios::binary);
    if (sc) picks.showcase.assign((std::istreambuf_iterator<char>(sc)), std::istreambuf_iterator<char>());
    // (the bots' waypoints placed in the window: one a line, x y z)
    fs::path bf = shader_picks_file(input);
    bf.replace_extension(L".bots.txt");
    std::ifstream bs(bf, std::ios::binary);
    std::string bl;
    // (and the ladders, once changed in the window: "ladders", then "ladder fx fy fz tx ty tz dx dy down" lines)
    while (std::getline(bs, bl)) {
        std::array<double, 3> p{};
        shadersui::Picks::Ladder L;
        int down = 1;
        if (bl.rfind("ladders", 0) == 0 && bl.rfind("ladder ", 0) != 0) picks.ladders_set = true;
        else if (sscanf(bl.c_str(), "ladder %lf %lf %lf %lf %lf %lf %lf %lf %d", &L.foot[0], &L.foot[1], &L.foot[2], &L.top[0],
                        &L.top[1], &L.top[2], &L.dx, &L.dy, &down) >= 8) {
            L.down = down != 0;
            picks.ladders.push_back(L);
        } else if (sscanf(bl.c_str(), "removed %lf %lf %lf", &p[0], &p[1], &p[2]) == 3) {
            picks.bots_removed.push_back(p);
        } else if (sscanf(bl.c_str(), "%lf %lf %lf", &p[0], &p[1], &p[2]) == 3) picks.bots.push_back(p);
    }
    {   // (the bot file's name)
        std::string m = in_stem_lower(input);
        picks.map_name = m;
    }
    return picks;
}
static void save_shader_picks(const fs::path &input, const shadersui::Picks &picks) {
    fs::path p = shader_picks_file(input);
    std::error_code ec;
    {
        fs::path sf = p;
        sf.replace_extension(L".showcase.txt");
        if (picks.showcase.empty()) fs::remove(sf, ec);
        else {
            fs::create_directories(sf.parent_path(), ec);
            std::ofstream(sf, std::ios::binary | std::ios::trunc) << picks.showcase;
        }
    }
    {
        fs::path bf = p;
        bf.replace_extension(L".bots.txt");
        if (picks.bots.empty() && picks.bots_removed.empty() && !picks.ladders_set) fs::remove(bf, ec);
        else {
            fs::create_directories(bf.parent_path(), ec);
            std::ofstream f(bf, std::ios::binary | std::ios::trunc);
            char b[256];
            for (auto &q : picks.bots) {
                snprintf(b, sizeof b, "%.4f %.4f %.4f\n", q[0], q[1], q[2]);
                f << b;
            }
            for (auto &q : picks.bots_removed) {
                snprintf(b, sizeof b, "removed %.4f %.4f %.4f\n", q[0], q[1], q[2]);
                f << b;
            }
            if (picks.ladders_set) {
                f << "ladders\n";
                for (auto &L : picks.ladders) {
                    snprintf(b, sizeof b, "ladder %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %d\n", L.foot[0], L.foot[1], L.foot[2],
                             L.top[0], L.top[1], L.top[2], L.dx, L.dy, L.down ? 1 : 0);
                    f << b;
                }
            }
        }
    }
    shadersui::Picks defaults;
    if (picks.mode == defaults.mode && picks.fog == defaults.fog && picks.tiny_px == defaults.tiny_px &&
        picks.weather == defaults.weather && picks.riders == defaults.riders && picks.props == defaults.props &&
        picks.sky == defaults.sky && picks.effects == defaults.effects && picks.lights == defaults.lights &&
        picks.showcase_qc.empty()) {   // (all as by default)
        fs::remove(p, ec);
        return;
    }
    fs::create_directories(p.parent_path(), ec);
    std::ofstream f(p, std::ios::binary);
    f << "mode\t" << picks.mode << '\n';
    for (auto &t : picks.drops) f << "drop\t" << t << '\n';
    f << "fog\t" << picks.fog << '\t' << picks.fog_scale << '\n';
    f << "fogdist\t" << picks.fog_distance << '\n';
    f << "fogstart\t" << picks.fog_start << '\n';
    f << "tinypx\t" << picks.tiny_px << '\n';
    f << "weather\t" << picks.weather << '\n';
    f << "riders\t" << picks.riders << '\n';
    f << "props\t" << picks.props << '\n';
    f << "sky\t" << picks.sky << '\n';
    f << "effects\t" << picks.effects << '\n';
    f << "lights\t" << picks.lights << '\n';
    if (!picks.showcase_qc.empty()) {
        f << "scqc\t" << picks.showcase_qc << '\n' << "scqcshots\t" << picks.showcase_qc_shots << '\n';
        if (!picks.showcase_qc_note.empty()) f << "scqcnote\t" << picks.showcase_qc_note << '\n';
    }
}
static void apply_shader_picks(Config &cfg, const fs::path &input) {
    shadersui::Picks picks = load_shader_picks(input);
    cfg.xbox_drop_reflections = picks.mode == 0;
    cfg.xbox_fog = picks.fog;
    cfg.xbox_fog_scale = picks.fog_scale;
    cfg.xbox_fog_distance = picks.fog_distance;
    cfg.xbox_fog_start = picks.fog_start;
    cfg.xbox_scenery_pixels = picks.tiny_px;
    cfg.xbox_showcase_text = picks.showcase;
    cfg.xbox_bot_waypoints = picks.bots;
    cfg.xbox_bot_removed = picks.bots_removed;
    cfg.xbox_weather = picks.weather;
    cfg.xbox_rider_ai_off = picks.riders == 1;
    cfg.xbox_detailed_props = picks.props;
    cfg.xbox_sky = picks.sky;
    cfg.xbox_effects = picks.effects;
    cfg.xbox_object_lights = picks.lights;
    if (picks.mode == 1) {
        cfg.xbox_reflection_picks_set = true;
        cfg.xbox_reflection_picks = picks.drops;
    }
}

// What changes a map's level shaders measurement: the input file, and whether portals are added (what's drawn).
static std::string shaders_key(const Config &cfg, const fs::path &in) {
    std::error_code ec;
    auto mt = fs::last_write_time(in, ec);
    return N(lower(in.wstring())) + "|" + std::to_string((long long)mt.time_since_epoch().count()) + "|" +
           (cfg.xbox_add_portals ? "p" : "-") + (cfg.xbox_replan_portals ? "r" : "-") +
           "|8";   // (2: the bots' waypoints measured too, and spawn points that spawn nothing not drawn; 3: the sky; 4: its layers combined; 5: generic and water layers too; 6: measured again, past ones from before generic layers were fixed; 7: waypoints at the placed vehicles; 8: every BSP of a campaign level)
}

static void write_qc(const fs::path &in, const fs::path &folder);
static fs::path latest_output_folder(const fs::path &in);
static void remember_level(const fs::path &in, const fs::path &lsh);
static fs::path level_made_from(const fs::path &in);
// The folder the Xbox map goes in (its showcase.txt goes beside its info.txt there): the Convert tab's output's, or
// the Build tab's (with a map list of folders, its card's folder in it). Empty: none chosen.
static fs::path xbox_map_folder() {
    if (xbox_for() == 0) {
        fs::path out(get_text(ID_OUT));
        return out.empty() || combo_game(ID_TO) != Game::Xbox ? fs::path() : out.parent_path();
    }
    fs::path dir(get_text(ID_B_XBOX_OUT));
    if (dir.empty()) return dir;
    return folder_mode() ? dir / W(build_card().folder) : dir;
}

// The Level window's "Save to map folder": the showcase flythrough written now, as a conversion would (kept with the
// map's Level choices too, for the next one).
static std::string save_showcase_now(const fs::path &in, const fs::path &folder, const std::string &text, bool own) {
    std::error_code ec;
    fs::path sf = shader_picks_file(in);
    sf.replace_extension(L".showcase.txt");
    if (own) {
        fs::create_directories(sf.parent_path(), ec);
        std::ofstream(sf, std::ios::binary | std::ios::trunc) << text;
    } else {
        fs::remove(sf, ec);
    }
    const std::string kept = own ? "they're kept for the next conversion too" : "the next conversion makes these same ones";
    if (folder.empty()) return "Not written: choose where the converted Xbox map goes first (" + kept + ").";
    if (!fs::exists(folder / "info.txt", ec))
        return "Not written: " + N(folder.wstring()) + " has no info.txt yet, so it isn't the map's folder (convert the map "
               "into its folder once; " + kept + ").";
    fs::path f = folder / "showcase.txt";
    std::string had;
    {
        std::ifstream hf(f, std::ios::binary);
        if (hf) had.assign((std::istreambuf_iterator<char>(hf)), std::istreambuf_iterator<char>());
    }
    if (!had.empty() && !showcase::ours(had))
        return "Not written: the map folder's showcase.txt is one this app didn't write (a map maker's own), so it's left as "
               "it is (" + kept + ").";
    {
        std::ofstream of(f, std::ios::binary | std::ios::trunc);
        if (!(of << text)) return "Couldn't write " + N(f.wstring()) + ".";
    }
    return "Saved " + std::string(own ? "this map's own shots" : "the shots made from the level") + " to " + N(f.wstring()) +
           (own ? " (kept for the next conversion too)." : ".");
}

// The Xbox tab's "Scripts...": the map's scripts to read, and edit (kept per map: scripts_dir), as the Xbox gets them.
static void open_scripts() {
    fs::path in;
    Game game;
    if (!contents_input(in, game)) {
        MessageBoxW(g_wnd, L"Pick a map on the Convert tab (or a scenario on the Build tab) first.", L"Halo Map Porter",
                    MB_ICONINFORMATION);
        return;
    }
    save_settings();
    Config cfg = make_config();
    apply_xbox_options(cfg);
    apply_shader_picks(cfg, in);   // (the Level window's script options: riders without AI)
    fs::path dir = scripts_dir(in);
    bool before = has_user_scripts(in);
    bool after = scriptsui::edit(
        g_wnd, L"Scripts - " + in.filename().wstring(), dir,
        [cfg, in](std::vector<ScriptFile> &files, std::string &err, std::vector<std::string> &notes) {
            return read_map_scripts(cfg, in, files, err, &notes);
        },
        [cfg](const std::vector<ScriptFile> &files, std::vector<std::string> &notes) {
            return convert_script_files(cfg, Game::Xbox, files, notes);
        });
    if (after)
        append_log(L"Scripts: your edits for " + in.filename().wstring() + L" are kept (" + dir.wstring() +
                   L"); every conversion of it compiles them instead of the map's own.");
    else if (before)
        append_log(L"Scripts: " + in.filename().wstring() + L" uses its own scripts again.");
}

static void open_shaders(bool showcase_only = false) {
    fs::path in;
    Game game;
    if (!contents_input(in, game)) {
        MessageBoxW(g_wnd, L"Pick a map on the Convert tab (or a scenario on the Build tab) first.", L"Halo Map Porter",
                    MB_ICONINFORMATION);
        return;
    }
    if (g_busy) {
        MessageBoxW(g_wnd, L"Wait for the conversion to finish first.", L"Halo Map Porter", MB_ICONINFORMATION);
        return;
    }
    save_settings();
    Config cfg = make_config();
    apply_xbox_options(cfg);
    std::string key = shaders_key(cfg, in);
    shadersui::Picks picks = load_shader_picks(in);
    picks.bots_auto = cfg.xbox_bot_nodes;
    // The Showcase window on a map converted already: the level its conversion measured, at once (the flythrough
    // needs the level and its objects, not the shaders measured again with the options now).
    fs::path converted;
    if (showcase_only) converted = level_made_from(in);
    if (!converted.empty()) key += "|from the conversion";
    bool ok = shadersui::edit(
        g_wnd, (showcase_only ? L"Showcase - " : L"Level - ") + in.filename().wstring(), key,
        [cfg, in, game, converted](fs::path &file, std::string &error, const std::function<void(const std::string &)> &log) {
            if (!converted.empty()) {
                // (a copy: the window keeps its own; the waypoints' files beside it go too)
                std::error_code ec;
                fs::last_write_time(converted, fs::file_time_type::clock::now(), ec);   // (opened: among the last kept)
                const fs::path dir = cfg.cache_dir / "shaders";
                fs::create_directories(dir, ec);
                const fs::path to = dir / (converted.stem().wstring() + L" (showcase).lsh");
                bool copied = fs::copy_file(converted, to, fs::copy_options::overwrite_existing, ec);
                for (const wchar_t *x : {L".bots", L".bots.scenario_structure_bsp"}) {
                    fs::path a = converted, b = to;
                    a += x;
                    b += x;
                    if (fs::exists(a, ec)) fs::copy_file(a, b, fs::copy_options::overwrite_existing, ec);
                }
                if (copied) {
                    log("The level as its last conversion measured it.");
                    file = to;
                    return true;
                }
            }
            return analyze_level_shaders(cfg, in, game, file, error, [log](const std::string &l) { log(l); });
        },
        picks,
        [in, folder = xbox_map_folder()](const std::string &text, bool own) { return save_showcase_now(in, folder, text, own); },
        showcase_only);
    if (ok) {
        save_shader_picks(in, picks);
        write_qc(in, latest_output_folder(in));   // (the QC the release page shows)
        std::wstring refl = picks.mode == 0   ? L"the suggested reflections go"
                            : picks.mode == 2 ? L"every reflection kept"
                                              : std::to_wstring(picks.drops.size()) + L" reflection" + (picks.drops.size() == 1 ? L"" : L"s") +
                                                    L" go (your picks)";
        wchar_t fog[100];
        if (picks.fog == 0) swprintf(fog, 100, L"automatic");
        else if (picks.fog == 1) swprintf(fog, 100, L"as the map has it");
        else if (picks.fog == 3 && picks.fog_start >= 0 && picks.fog_distance > 0)
            swprintf(fog, 100, L"from %g units, fully opaque at %g", picks.fog_start, picks.fog_distance);
        else if (picks.fog == 3 && picks.fog_start >= 0) swprintf(fog, 100, L"starting at %g units, fully opaque", picks.fog_start);
        else if (picks.fog == 3 && picks.fog_distance > 0) swprintf(fog, 100, L"fully opaque at %g units", picks.fog_distance);
        else if (picks.fog == 3) swprintf(fog, 100, L"fully opaque");
        else swprintf(fog, 100, L"fully opaque at %.0f%% of its distance", picks.fog_scale * 100);
        wchar_t tiny[60];
        if (picks.tiny_px > 0) swprintf(tiny, 60, L"hidden below %g px", picks.tiny_px);
        else swprintf(tiny, 60, L"never hidden");
        append_log(L"Level choices for " + in.filename().wstring() + L", used when you convert it for the Xbox: " + refl +
                   L"; fog " + fog + L"; scenery " + tiny + L"; weather " +
                   (picks.weather == 1 ? L"lighter" : picks.weather == 2 ? L"half the drops" : picks.weather == 3 ? L"off" : L"as made") +
                   L"; sky " + (picks.sky ? L"as made" : L"in fewer layers") + L"; effects " +
                   (picks.effects == 1 ? L"as made" : picks.effects == 2 ? L"lighter" : L"no busier than Bungie's") +
                   (picks.riders ? L"; riders without AI" : L"") + (picks.props == 1 ? L"; detailed props without collision" : picks.props == 2 ? L"; detailed props' collision simpler" : L"") +
                   (picks.showcase.empty() ? L"; showcase flythrough made from the level" : L"; showcase flythrough your own") +
                   (picks.bots.empty() ? L"" : L"; " + std::to_wstring(picks.bots.size()) + L" bot waypoint" + (picks.bots.size() == 1 ? L"" : L"s") + L" of yours") + L".");
    }
}

static void remember_conversion(const fs::path &in, const fs::path &out);

// A batch map's work folders once it's done (its own scratch: its tags as changed for the Xbox, Invader's output),
// taken away; nothing reads them again but "Update the map" and the Xbox tab's windows, for the latest conversion
// (which keeps its own). With "Keep failed maps' logs" ticked, a failed map's Invader output and scripts are kept
// first, in logs\failed builds\<map>\ (a few KB, for reporting a problem).
static void tidy_work(const fs::path &cache, const std::string &tag, const std::wstring &map, bool failed, bool keep_logs) {
    std::error_code ec;
    const fs::path work = cache / "work";
    if (failed && keep_logs) {
        const fs::path to = appdata_dir(CSIDL_LOCAL_APPDATA) / L"logs" / L"failed builds" / map;
        fs::remove_all(to, ec);
        const fs::path from = work / ("convert_" + tag);
        for (auto it = fs::recursive_directory_iterator(from, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            const std::wstring name = lower(it->path().filename().wstring()), ext = lower(it->path().extension().wstring());
            if (name != L"build.log" && ext != L".hsc" && name.rfind(L"- pair check", 0) != 0) continue;
            const fs::path dest = to / fs::relative(it->path(), from, ec);
            fs::create_directories(dest.parent_path(), ec);
            fs::copy_file(it->path(), dest, fs::copy_options::overwrite_existing, ec);
        }
        ec.clear();
    }
    for (const char *what : {"convert_", "traits_", "scripts_read_"}) fs::remove_all(work / (what + tag), ec);
}
// Every batch map's work folders from earlier batches (convert_b<row>, traits_b<row>, scripts_read_b<row>): taken
// away as a batch starts (none is in use then). Deleting a big batch's takes many minutes, so they're moved into
// work\_old (a rename: at once) and deleted from there while the batch goes on; what an earlier session left there
// goes too. Returns how many were moved.
static size_t clear_batch_work(const fs::path &cache) {
    std::error_code ec;
    const fs::path old = cache / "work" / "_old";
    std::vector<fs::path> gone;
    for (auto it = fs::directory_iterator(cache / "work", ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
        const std::string n = it->path().filename().u8string();
        for (const char *what : {"convert_b", "traits_b", "scripts_read_b"})
            if (n.rfind(what, 0) == 0 && n.size() > strlen(what) && isdigit((unsigned char)n[strlen(what)])) gone.push_back(it->path());
    }
    ec.clear();
    fs::create_directories(old, ec);
    const std::string stamp = std::to_string((long long)time(nullptr)) + "_";
    size_t moved = 0;
    for (auto &p : gone) {
        std::error_code e2;
        fs::rename(p, old / (stamp + p.filename().u8string()), e2);
        if (e2) fs::remove_all(p, e2);   // (couldn't be moved: deleted here, the slow way)
        else moved++;
    }
    static std::atomic<bool> deleting{false};
    if (!deleting.exchange(true))
        std::thread([old] {
            std::error_code e3;
            fs::remove_all(old, e3);
            deleting = false;
        }).detach();
    return moved;
}

// Where Xbox conversions go, under the Build tab's Xbox folder, laid out as the Xbox's maps folder is read (two levels:
// maps\<map>\ a map, maps\<pack>\<map>\ a pack's; a pack's name, the slash and a map folder's 30 characters together at most):
//   Copy to Xbox maps\Crossplay\<map>\    maps on their own that are linked (one pack)
//   Copy to Xbox maps\Xbox\<map>\         maps on their own that converted but aren't linked (one pack)
//   Copy to Xbox maps\<pack>\<map>\       a pack: a campaign's levels, an MCC Workshop item's maps (linked or not)
//   PC side\Custom Edition\, PC side\MCC\  the PC maps the linked ones are linked to, copied as they are
// What's in "Copy to Xbox maps" goes in the Xbox's maps folder as it is.
struct PackLayout {
    fs::path root;                        // (empty: conversions go where they're saved, as they are)
    std::wstring crossplay, ce, mcc, xbox;   // the four folders' names
    fs::path maps() const { return root / L"Copy to Xbox maps"; }
    fs::path xbox_dir() const { return maps() / xbox; }
    fs::path cross_dir() const { return maps() / crossplay; }
    fs::path ce_dir() const { return root / L"PC side" / ce; }
    fs::path mcc_dir() const { return root / L"PC side" / mcc; }
};
static void clear_previous_output(const PackLayout &l, const fs::path &in, const fs::path &now, bool linked_now, const Log &log);
static const size_t kMapListChars = 30;   // (a pack's name, the slash and a map folder's, together: "Pack/Map")
static const size_t kPackChars = 12;      // (a pack's name at most)
// A name cut to `most` characters: at a space when there's one in the last third, without what ends it badly.
static std::wstring fit_name(std::wstring s, size_t most) {
    std::wstring o;
    for (wchar_t c : s) if (!(c == L' ' && (o.empty() || o.back() == L' '))) o += c;   // (one space at a time)
    while (!o.empty() && o.back() == L' ') o.pop_back();
    if (o.size() > most) {
        size_t cut = o.rfind(L' ', most);
        o.resize(cut != std::wstring::npos && cut >= most * 2 / 3 ? cut : most);
        // (a bracket left open: what's in it goes)
        size_t open = o.rfind(L'('), close = o.rfind(L')');
        if (open != std::wstring::npos && (close == std::wstring::npos || close < open) && open > 0) o.resize(open);
    }
    while (!o.empty() && (o.back() == L' ' || o.back() == L'-' || o.back() == L'.' || o.back() == L'(' || o.back() == L',')) o.pop_back();
    return o;
}
// A pack's folder: its name without the words that say it's a pack or a campaign, kPackChars at most.
static std::wstring pack_folder_for(const std::wstring &name) {
    std::wstring s = name;
    for (auto &c : s) if (c == L'_') c = L' ';
    if (s.size() > kPackChars) {
        std::wistringstream in(s);
        std::wstring w, kept;
        for (; in >> w;) {
            const std::wstring lw = lower(w);
            if (lw == L"campaign" || lw == L"pack" || lw == L"maps" || lw == L"map" || lw == L"the" || lw == L"full") continue;
            kept += (kept.empty() ? L"" : L" ") + w;
        }
        if (!kept.empty()) s = kept;
    }
    // (a leading "Operation" is "Op", and the rest cut to fit, not dropped: else every Operation mod's pack is one
    // folder, "Operation" (Purgepoint, Takedown))
    if (s.size() > kPackChars && lower(s.substr(0, 10)) == L"operation ") {
        s = L"Op " + s.substr(10);
        std::wstring o = W(mapcard::sanitize_folder(N(s)));
        if (o.size() > kPackChars) o.resize(kPackChars);
        while (!o.empty() && (o.back() == L' ' || o.back() == L'.')) o.pop_back();
        if (!o.empty()) return o;
    }
    std::wstring o = fit_name(W(mapcard::sanitize_folder(N(s))), kPackChars);
    if (lower(o) == L"library") o = L"Library Pack";   // (Halo 1 Unlimited's map library's own folder)
    return o.empty() ? L"Pack" : o;
}
// A campaign pack's level folders leave room for their pieces' (" Open", " End", " P2").
static const size_t kPieceChars = 5;
static PackLayout pack_layout() {
    PackLayout l;
    l.root = fs::path(get_text(ID_B_XBOX_OUT));
    std::error_code ec;
    if (!l.root.empty() && !fs::is_directory(l.root, ec)) l.root.clear();
    l.crossplay = fit_name(ini_get(L"layout_crossplay", L"Crossplay"), kPackChars);
    l.ce = ini_get(L"layout_ce", L"Custom Edition");
    l.mcc = ini_get(L"layout_mcc", L"MCC");
    l.xbox = fit_name(ini_get(L"layout_xbox", L"Xbox"), kPackChars);
    if (l.crossplay.empty()) l.crossplay = L"Crossplay";
    if (l.xbox.empty()) l.xbox = L"Xbox";
    return l;
}
// How long a loose map's folder can be (it moves between the Xbox and Crossplay packs).
static size_t loose_folder_chars(const PackLayout &l) { return kMapListChars - 1 - std::max(l.crossplay.size(), l.xbox.size()); }
static std::wstring fit_loose_folder(const std::wstring &folder) { return fit_name(folder, loose_folder_chars(pack_layout())); }
// The Build tab's Xbox folder, as a conversion's folder: its Xbox pack folder (any other folder: itself).
static fs::path xbox_pack_dir(const fs::path &dir) {
    const PackLayout l = pack_layout();
    return !l.root.empty() && same_path(dir, l.root) ? l.xbox_dir() : dir;
}
static bool move_folder(const fs::path &from, const fs::path &to) {
    std::error_code ec;
    fs::remove_all(to, ec);
    fs::create_directories(to.parent_path(), ec);
    fs::rename(from, to, ec);
    if (!ec) return true;
    ec.clear();
    fs::copy(from, to, fs::copy_options::recursive | fs::copy_options::overwrite_existing, ec);
    if (ec) return false;
    fs::remove_all(from, ec);
    return true;
}
// A conversion built into the Xbox pack folder (<root>\<xbox>\<map folder>\), put where it belongs once it's done:
// linked, its folder moves to the crossplay pack and the Custom Edition map it's linked to is copied beside the
// others; converted but not linked, it stays; failed, nothing of it is left (and none of an earlier run's, in any of
// the three), and a protected map's original moves into "Map Protected (Fail)" beside it (not one in Steam's or the
// Xbox app's folders, which the game reads it from). Returns where the map is
// now (`built` when it isn't under the layout). `where` says which, for the report.
// A map that failed, at <folder>\<map>.map: its folder and its pieces' and parts' beside it (<folder> Open, <folder>
// End, <folder> P2...) taken away, unless they hold its map from before this conversion (an earlier run's, every map
// in them older than `started`: kept as it was). True if they were kept.
static bool clear_failed(const fs::path &out, fs::file_time_type started) {
    std::vector<fs::path> folders;
    {
        std::set<std::wstring> seen;
        auto add = [&](const fs::path &m) { if (seen.insert(lower(m.parent_path().wstring())).second) folders.push_back(m.parent_path()); };
        for (auto &m : campaign_outputs(out)) add(m);
        for (auto &m : campaign_part_outputs(out, kMostParts)) add(m);
    }
    std::error_code ec;
    bool earlier = false, newer = false;
    for (auto &f : folders)
        for (auto &e : fs::directory_iterator(f, ec)) {
            if (!e.is_regular_file(ec) || lower(e.path().extension().wstring()) != L".map") continue;
            if (fs::last_write_time(e.path(), ec) < started) earlier = true;
            else newer = true;
        }
    std::error_code e2;
    if (earlier && !newer && fs::exists(out, e2)) return true;   // (the earlier run's map, whole)
    for (auto &f : folders) fs::remove_all(f, ec);
    return false;
}

static fs::path place_conversion(const PackLayout &l, const fs::path &in, const fs::path &built, Result &r, std::string &where,
                                 const Log &log, fs::file_time_type started = fs::file_time_type::min()) {
    where.clear();
    // (its folder under the Xbox pack, a pack's map folder too: CE Digsite Multiplayer\Albatross)
    if (l.root.empty()) return built;
    std::error_code ec;
    fs::path ce = l.ce_dir() / in.filename();
    // A pack's map (Copy to Xbox maps\<pack>\<map>\): it stays in its pack, linked or not; its PC map copied when linked.
    {
        const fs::path rel = built.parent_path().lexically_relative(l.maps());
        if (!rel.empty() && rel != "." && *rel.begin() != ".." && std::distance(rel.begin(), rel.end()) == 2 &&
            lower(rel.begin()->wstring()) != lower(l.xbox) && lower(rel.begin()->wstring()) != lower(l.crossplay)) {
            const std::wstring pack = rel.begin()->wstring();
            const std::string mcc_prefix = "mcc_maps\\";
            if (r.linked_pc_name.rfind(mcc_prefix, 0) == 0) {
                ce = l.mcc_dir() / W(r.linked_pc_name.substr(mcc_prefix.size()));
                ce += r.linked_ce.extension();
            }
            if (r.ok && !r.link.empty()) {
                fs::create_directories(ce.parent_path(), ec);
                fs::copy_file(r.linked_ce.empty() ? in : r.linked_ce, ce, fs::copy_options::overwrite_existing, ec);
                log("Linked: in the pack " + N(pack) + ", with the PC map in " + N(ce.parent_path().wstring()));
            } else if (!r.ok && clear_failed(built, started)) {
                log("Kept the map converted before in " + N(built.parent_path().wstring()) + " (this conversion failed)");
            }
            where = N(pack);
            return built;
        }
    }
    const fs::path folder = built.parent_path().lexically_relative(l.xbox_dir());
    if (folder.empty() || folder == "." || *folder.begin() == "..") return built;
    if (!same_path(l.xbox_dir() / folder, built.parent_path())) return built;
    const fs::path xbox = l.xbox_dir() / folder, cross = l.cross_dir() / folder;
    // (an MCC map: in the MCC pack folder, laid out as OpenCE's mcc_maps folder: <package>\<level>.map)
    // (the package's own bitmaps.map / sounds.map go beside it when its link was hashed with them; MCC's own sets are
    // every OpenCE's)
    const std::string mcc_prefix = "mcc_maps\\";
    const bool mcc = r.linked_pc_name.rfind(mcc_prefix, 0) == 0;
    if (mcc) {
        ce = l.mcc_dir() / W(r.linked_pc_name.substr(mcc_prefix.size()));
        ce += r.linked_ce.extension();
    }
    if (r.ok && !r.link.empty()) {
        fs::remove_all(cross, ec);
        if (move_folder(xbox, cross)) {
            fs::create_directories(ce.parent_path(), ec);
            fs::copy_file(r.linked_ce.empty() ? in : r.linked_ce, ce, fs::copy_options::overwrite_existing, ec);   // (what the link names)
            if (mcc) {
                fs::path pkg = (r.linked_ce.empty() ? in : r.linked_ce).parent_path();
                if (lower(pkg.filename().wstring()) == L"maps") pkg = pkg.parent_path();
                for (auto &res : r.linked_resources) {
                    const fs::path rel = res.lexically_relative(pkg);
                    if (rel.empty() || *rel.begin() == "..") continue;   // (MCC's own: not the package's)
                    const fs::path to = ce.parent_path() / res.filename();
                    std::error_code e2;
                    if (fs::exists(to, e2) && fs::file_size(to, e2) == fs::file_size(res, e2)) continue;
                    fs::copy_file(res, to, fs::copy_options::overwrite_existing, e2);
                    if (e2) log("Couldn't copy " + N(res.wstring()) + " beside the MCC map: " + e2.message());
                }
            }
            r.link = cross / r.link.filename();
            r.output = cross / built.filename();
            where = N(l.crossplay);
            log("Linked: in " + N(l.cross_dir().wstring()) + ", with the PC map in " + N(ce.parent_path().wstring()));
            return r.output;
        }
        where = N(l.xbox);
        return built;
    }
    if (r.ok) {
        fs::remove_all(cross, ec);   // (an earlier run's, linked then)
        fs::remove(ce, ec);
        where = N(l.xbox);
        return built;
    }
    // (failed: what an earlier run made of it kept as it was, linked or not; else its folders taken away)
    const bool kept_x = clear_failed(built, started);
    fs::path linked_before;
    for (auto &f : fs::directory_iterator(cross, ec))
        if (lower(f.path().extension().wstring()) == L".map") linked_before = f.path();
    const bool kept_c = !linked_before.empty() && clear_failed(linked_before, started);
    if (!kept_c) {
        fs::remove_all(cross, ec);
        fs::remove(ce, ec);
    }
    if (kept_x || kept_c) log("Kept the map converted before in " + N((kept_c ? cross : xbox).wstring()) + " (this conversion failed)");
    // (not a map in a game's install or the Workshop's folder, which the game reads it from: Steam's, the Xbox app's)
    bool installed = false;
    for (auto &part : in) {
        const std::wstring p = lower(part.wstring());
        if (p == L"steamapps" || p == L"xboxgames" || p == L"windowsapps") installed = true;
    }
    if (installed && r.error.rfind("This map is protected", 0) == 0)
        log("Protected: the map stays where it is (it's in the game's or the Workshop's own folder, which moving it would break)");
    else if (r.error.rfind("This map is protected", 0) == 0 && lower(in.parent_path().filename().wstring()) == L"map protected (fail)")
        log("Protected: the map stays in \"Map Protected (Fail)\", where it is");
    else if (r.error.rfind("This map is protected", 0) == 0) {
        const fs::path jail = in.parent_path() / "Map Protected (Fail)" / in.filename();
        fs::create_directories(jail.parent_path(), ec);
        fs::remove(jail, ec);
        fs::rename(in, jail, ec);
        if (!ec) {
            where = "Map Protected (Fail)";
            log("Protected: the map moved to " + N(jail.wstring()));
        }
    }
    return built;
}

// A protected map's conversion fails before anything of it is made: the folder made for it (if it wasn't there
// before) is taken away again, with the map card's info.txt made in it.
static void drop_folder_if_protected(const Result &r, const fs::path &folder, bool existed) {
    if (r.ok || existed || folder.empty() || r.error.rfind("This map is protected", 0) != 0) return;
    std::error_code ec;
    for (auto &e : fs::directory_iterator(folder, ec))
        if (e.path().filename() != "info.txt") return;   // (something else in it: left as it is)
    fs::remove_all(folder, ec);
}

// A downloaded maps catalog near the map (mapcard::import_catalog_card): its "Processed Status" for the map set to
// how its conversion went (Converted, Protected, or Failed: and the reason's first line).
static void mark_in_catalog(const fs::path &in, const Result &r, const Log &log) {
    std::string st = "Converted";
    if (!r.ok) {
        std::string why = r.error.substr(0, r.error.find('\n'));
        if (why.rfind("This map is protected", 0) == 0) st = "Protected";
        else st = "Failed: " + (why.size() > 120 ? why.substr(0, 117) + "..." : why);
    }
    std::string err;
    if (!mapcard::catalog_set_status(in, st, err) && !err.empty()) log("Maps catalog: " + err);
}

// The Xbox tab's "drawing on stock.shared": a converted map with what stock.shared has (every texture and sound of the
// stock multiplayer maps and what three or more campaign levels use) left out, rewritten where it is (sharedfile.hpp;
// a map on its own has nothing to share with others, so no pack file). stock.shared isn't written beside it: it's the
// file Halo 1 Unlimited's installer builds on every Xbox (the one laid out from the Xbox maps folder is kept with the
// app's cache).
static void draw_on_stock(const Config &cfg, const fs::path &map, const Log &log) {
    if (cfg.xbox_maps_dir.empty() || sharedfile::stock_maps_in(cfg.xbox_maps_dir).empty()) {
        log("Not drawn on stock.shared: the Xbox maps folder in Settings needs the 13 stock multiplayer maps and the 10 "
            "campaign levels to lay it out from.");
        return;
    }
    static std::mutex one_at_a_time;   // (a batch's maps: stock.shared is laid out and kept once)
    std::lock_guard<std::mutex> g(one_at_a_time);
    log("");
    log("==== Leaving out what stock.shared has");
    const fs::path cache = cfg.cache_dir / "shared";
    sharedfile::Result s = sharedfile::make(map.parent_path(), N(map.stem().wstring()), {map}, cfg.xbox_maps_dir, cache, cache, log);
    log(s.ok ? s.report : "Not drawn on stock.shared: " + s.error);
}

// ---- MCC Workshop items in the batch: a map's card from the item's own .json (its title, description, picture), its
// file named for its title ("1.map" is Albatross: albatross.map), and an item with two or more Halo 1 maps a pack of its
// own (CE Digsite Multiplayer\Albatross\albatross.map), whose maps store what they share once, in its file.
struct MccItem { std::wstring title; int maps = 0; };
static MccItem mcc_item(const fs::path &root) {
    static std::mutex lock;
    static std::map<std::wstring, MccItem> known;
    {
        std::lock_guard<std::mutex> g(lock);
        auto it = known.find(lower(root.wstring()));
        if (it != known.end()) return it->second;
    }
    MccItem m;
    m.title = W(mapcard::mcc_mod_title(root));
    std::error_code ec;
    for (auto &e : fs::directory_iterator(root / L"maps", ec))
        if (lower(e.path().extension().wstring()) == L".map") {
            const Game g = detect_game(e.path());
            if (g == Game::CE || g == Game::MCC) m.maps++;
        }
    std::lock_guard<std::mutex> g(lock);
    return known[lower(root.wstring())] = m;
}
// The card's name as a map file's: "Blood Gulch 2.0" -> "blood_gulch_2_0" (letters, digits, _; 31 at most).
static std::wstring file_name_for(const std::string &title) {
    std::wstring o;
    for (unsigned char c : title) {
        if (isalnum(c)) o += (wchar_t)tolower(c);
        else if (!o.empty() && o.back() != L'_') o += L'_';
    }
    while (!o.empty() && o.back() == L'_') o.pop_back();
    if (o.size() > 31) o.resize(31);
    while (!o.empty() && o.back() == L'_') o.pop_back();
    return o;
}
// Where an MCC Workshop map goes under a folder of maps: [<pack>\]<card folder>\<file>.map, `pack` set for an item with
// two or more Halo 1 maps. False for any other map. Starts the map's card from the item's .json when it has none.
static bool mcc_place(const fs::path &in, const fs::path &card_dir, std::wstring &pack, fs::path &rel) {
    const fs::path root = mapcard::mcc_mod_root(in);
    if (root.empty()) return false;
    const std::string stem = N(lower(in.stem().wstring()));
    std::string what;
    mapcard::import_mcc_mod_card(card_dir, in, stem, what);
    mapcard::Card c = mapcard::load_card(card_dir, stem);
    std::wstring file = file_name_for(c.name);
    if (file.empty()) file = lower(in.stem().wstring());
    const MccItem item = mcc_item(root);
    pack.clear();
    if (item.maps >= 2) pack = W(mapcard::sanitize_folder(item.title.empty() ? N(root.filename().wstring()) : N(item.title)));
    rel = (pack.empty() ? fs::path() : fs::path(pack)) / W(c.folder.empty() ? stem : c.folder) / (file + L".map");
    return true;
}
// A pack's file name (<name>-<version>.shared, 21 characters of name at most): its title, without spaces when too long.
static std::wstring shared_name_for(const std::wstring &pack) {
    if (pack.size() <= 21) return pack;
    std::wstring o;
    for (wchar_t c : pack) if (iswalnum(c)) o += c;
    return o.empty() ? pack : o;
}

// A pack's maps converted now, with the ones already in its folder (Copy to Xbox maps\<pack>\<map>\<map>.map, converted
// before): what they share is stored once for all of them, so a map converted into a pack later joins its file.
static std::vector<fs::path> with_pack_folder(std::vector<fs::path> maps) {
    if (maps.empty()) return maps;
    std::set<std::wstring> have;
    for (auto &m : maps) have.insert(lower(m.wstring()));
    std::error_code ec;
    const fs::path pack = maps.front().parent_path().parent_path();
    std::vector<fs::path> more;
    for (auto &d : fs::directory_iterator(pack, ec)) {
        if (!d.is_directory(ec)) continue;
        for (auto &f : fs::directory_iterator(d.path(), ec))
            if (f.is_regular_file(ec) && lower(f.path().extension().wstring()) == L".map" && have.insert(lower(f.path().wstring())).second)
                more.push_back(f.path());
    }
    std::sort(more.begin(), more.end());
    maps.insert(maps.end(), more.begin(), more.end());
    return maps;
}
static bool gr_bad_one(const std::string &list) { return list.find(", ") == std::string::npos; }
static void finish_campaign(const Config &cfg, const std::wstring &name, const std::vector<fs::path> &maps, const Log &log);
// A pack's maps converted now: when the pack's other maps (converted before) all draw on one shared file of the pack's
// that's there, these draw on it as it is (sharedfile::update): the file and the other maps stay as they are, so an Xbox
// with the pack needs only these again (one spawn point moved in one map shouldn't mean the whole pack again). Else, or
// when that can't be done, what they all share is stored once again (finish_campaign, with the folder's other maps).
static void finish_pack(const Config &cfg, const std::wstring &name, const std::vector<fs::path> &maps, const Log &log) {
    if (maps.empty()) return;
    const fs::path folder = maps.front().parent_path().parent_path();
    const fs::path keep = sharedfile::pack_in_use(folder, maps);
    if (!keep.empty()) {
        log("");
        log("==== " + N(name) + ": " + std::to_string(maps.size()) + (maps.size() == 1 ? " map" : " maps") + " drawing on the pack's shared file as it is, " +
            N(keep.filename().wstring()) + " (its other maps aren't changed)");
        const fs::path cache = cfg.cache_dir / "shared";
        sharedfile::Result r = sharedfile::update(keep, maps, cfg.xbox_maps_dir, cache, cache, log);
        if (r.ok && r.left.empty()) { log(r.report); return; }
        log(r.ok ? r.report + "Some were left as they are: storing the pack's shared file again for all of them."
                 : "Not drawn on as it is (" + r.error + "): storing the pack's shared file again for all of them.");
    }
    finish_campaign(cfg, name, with_pack_folder(maps), log);
}
// A campaign's chapters converted in a batch (each in its own folder, a pack's way): what two or more of them use
// stored once, in the pack's file <campaign>-<version>.shared in the folder above theirs, the one Halo 1 Unlimited
// looks in after a map's own; drawing on stock.shared under it. Chapters that ended up in different pack folders
// (some linked, some not) make one file in each.
static void finish_campaign(const Config &cfg, const std::wstring &name, const std::vector<fs::path> &maps, const Log &log) {
    std::map<std::wstring, std::vector<fs::path>> by_place;
    for (auto &m : maps) by_place[lower(m.parent_path().parent_path().wstring())].push_back(m);
    static std::mutex one_at_a_time;
    std::lock_guard<std::mutex> g(one_at_a_time);
    for (auto &[k, ms] : by_place) {
        if (ms.size() < 2) continue;
        const fs::path folder = ms.front().parent_path().parent_path();
        log("");
        log("==== " + N(name) + ": storing what its " + std::to_string(ms.size()) + " maps share once, in " + N(folder.wstring()));
        const fs::path cache = cfg.cache_dir / "shared";
        sharedfile::Result r = sharedfile::make(folder, N(name), ms, cfg.xbox_maps_dir, cache, cache, log);
        log(r.ok ? r.report : "Not stored once (the maps are as they were): " + r.error);
    }
}

// `again`: the LODs window's "Convert again" (the same map and output, so no questions about replacing it).
static void start_convert(bool again = false) {
    if (card_only()) { save_map_card(); return; }
    fs::path in(get_text(ID_IN)), out(get_text(ID_OUT));
    Game from = combo_game(ID_FROM), to = combo_game(ID_TO);
    if (!fs::exists(in)) { MessageBoxW(g_wnd, L"Pick a map to convert first.", L"Halo Map Porter", MB_ICONINFORMATION); return; }
    if (out.empty()) { MessageBoxW(g_wnd, L"Choose where to save the converted map.", L"Halo Map Porter", MB_ICONINFORMATION); return; }
    if (fs::exists(out) && fs::equivalent(in, out)) {
        MessageBoxW(g_wnd, L"The output would overwrite the input map. Pick a different output file.", L"Halo Map Porter", MB_ICONWARNING);
        return;
    }
    std::wstring card_note;
    if (to == Game::Xbox && folder_mode()) {
        if (!check_card_folder(conv_card())) return;
    } else if (to == Game::Xbox && !again && find_map(out.stem().wstring()) < 0 &&
        MessageBoxW(g_wnd, (L"\"" + lower(out.stem().wstring()) + L"\" isn't in the " + map_list_name() +
                            L" map list, so the Xbox won't show it in place of a map.\n\nTo replace a map, pick it under "
                            L"\"Xbox name\". Convert under this name anyway?").c_str(),
                    L"Halo Map Porter", MB_YESNO | MB_ICONQUESTION) != IDYES)
        return;
    if (!again && fs::exists(out) && MessageBoxW(g_wnd, (out.filename().wstring() + L" already exists in that folder. Replace it?").c_str(),
                                      L"Halo Map Porter", MB_YESNO | MB_ICONQUESTION) != IDYES)
        return;
    if (to == Game::Xbox && folder_mode() && !write_card(conv_card_dir(), conv_card_name(), out, card_note)) return;
    save_settings();
    g_last_was_build = false;
    if (to == Game::Xbox) set_xbox_for(0);
    Config cfg = make_config();
    apply_xbox_options(cfg);
    if (to == Game::Xbox) {
        apply_map_picks(cfg, in);
        apply_shader_picks(cfg, in);
    }
    apply_user_scripts(cfg, in);   // (the scripts window's edits: for every game)
    bool share = checked(ID_SHARE), stock_shared = checked(ID_X_STOCK_SHARED);
    const PackLayout layout = pack_layout();
    set_busy(true);
    SetWindowTextW(g_log, L"");
    append_log(L"Converting " + in.filename().wstring() + L": " + W(game_name(from)) + L" -> " + W(game_name(to)));
    if (!card_note.empty()) append_log(card_note);
    std::string key = to == Game::Xbox ? contents_key(cfg, in) : std::string();
    Keys keys = to == Game::Xbox ? keys_for(cfg, in, true) : Keys{"", "", "", true};   // (another game's: the work folder's tags go)
    std::string lkey = to == Game::Xbox ? shaders_key(cfg, in) : std::string();
    fs::path card_dir = to == Game::Xbox && folder_mode() ? conv_card_dir() : fs::path();
    std::string card_name = N(conv_card_name());
    // Prepared before (Unpack, or a conversion) from this map with every option as it is now: built from those tags
    // (the models done again with their options now), not prepared again.
    fs::path prepared;
    if (to == Game::Xbox && !g_last_update.empty() && !g_last_build_key.empty() && g_last_build_key == keys.build) {
        std::string why;
        if (can_build_prepared(fs::path(g_last_update), out, share, why)) prepared = fs::path(g_last_update);
        else append_log(W("(Preparing the map again: the tags prepared before can't be built from: " + why + ".)"));
    }
    std::thread([=] {
        auto m = to == Game::Xbox && prepared.empty() ? std::make_shared<ContentAnalysis>() : nullptr;
        std::error_code ec;
        const bool existed = fs::exists(out.parent_path(), ec);
        const auto started = fs::file_time_type::clock::now();
        Result r = !prepared.empty() ? build_prepared(cfg, prepared, post_log) : convert_map(cfg, in, from, to, out, share, post_log, m.get());
        if (layout.root.empty() || !same_path(out.parent_path().parent_path(), layout.xbox_dir()))
            drop_folder_if_protected(r, out.parent_path(), existed);
        if (prepared.empty() && to == Game::Xbox) mark_in_catalog(in, r, post_log);
        keep_measurement(r, key, m);
        if (!lkey.empty()) shadersui::remember(lkey, r.shaders);
        if (r.ok && !card_dir.empty())
            if (std::string t = card_traits(cfg, card_dir, card_name, out, out.parent_path()); !t.empty()) post_log(t);
        if (r.ok && to == Game::Xbox && stock_shared) draw_on_stock(cfg, out, post_log);
        fs::path placed = out;
        if (to == Game::Xbox && prepared.empty()) {
            std::string where;
            placed = place_conversion(layout, in, out, r, where, post_log, started);
        }
        if (r.ok && to == Game::Xbox) {
            clear_previous_output(layout, in, placed, !r.link.empty(), post_log);
            remember_conversion(in, placed);
            remember_level(in, r.shaders);
        }
        finish(r, std::string("Converted to ") + game_name(to), keys);
    }).detach();
}

// ---- each campaign map's Campaign tab choices, and the campaign it belongs to (campaigns.txt beside the app's records:
// "<map>\t<campaign>\t<opening>\t<closing>\t<parts>", a line each, the last one for a map counting). A map with none
// saved takes the tab's last choices, and a campaign map (by its header) the campaign of the maps beside it, else
// its folder's name: a campaign's levels sit together in one folder (Lumoria_Full_Campaign). "-": in none.
struct CampaignPicks { bool saved = false; std::wstring name; bool open = true, close = true; int parts = 1;
                       std::vector<int> part_of; };   // ("Estimate parts"' plan: each BSP's part, for `parts`)
static fs::path campaigns_file() { return appdata_dir(CSIDL_LOCAL_APPDATA) / L"campaigns.txt"; }
static std::mutex g_campaigns_lock;
static std::map<std::wstring, CampaignPicks> load_campaigns() {
    std::lock_guard<std::mutex> g(g_campaigns_lock);
    std::map<std::wstring, CampaignPicks> m;
    std::ifstream f(campaigns_file(), std::ios::binary);
    for (std::string l; std::getline(f, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        std::vector<std::string> c;
        for (size_t a = 0;;) {
            size_t b = l.find('\t', a);
            c.push_back(l.substr(a, b == std::string::npos ? std::string::npos : b - a));
            if (b == std::string::npos) break;
            a = b + 1;
        }
        if (c.size() < 5 || c[0].empty()) continue;
        CampaignPicks p;
        p.saved = true;
        p.name = c[1] == "-" ? std::wstring() : W(c[1]);
        p.open = c[2] == "1";
        p.close = c[3] == "1";
        p.parts = std::clamp(std::atoi(c[4].c_str()), 1, kMostParts);
        if (c.size() > 5)
            for (size_t a = 0; a < c[5].size();) {
                size_t b = c[5].find(',', a);
                p.part_of.push_back(std::atoi(c[5].substr(a, b == std::string::npos ? std::string::npos : b - a).c_str()));
                if (b == std::string::npos) break;
                a = b + 1;
            }
        m[lower(W(c[0]))] = p;
    }
    return m;
}
static void save_campaign_picks(const fs::path &in, const CampaignPicks &p) {
    std::map<std::wstring, CampaignPicks> m = load_campaigns();
    CampaignPicks q = p;
    q.saved = true;
    m[lower(in.wstring())] = q;
    std::lock_guard<std::mutex> g(g_campaigns_lock);
    std::ofstream f(campaigns_file(), std::ios::binary | std::ios::trunc);
    for (auto &[k, v] : m) {
        f << N(k) << '\t' << (v.name.empty() ? std::string("-") : N(v.name)) << '\t' << (v.open ? 1 : 0) << '\t' << (v.close ? 1 : 0)
          << '\t' << v.parts << '\t';
        for (size_t i = 0; i < v.part_of.size(); i++) f << (i ? "," : "") << v.part_of[i];
        f << '\n';
    }
}
// "Campaign", "Multiplayer", "UI" from the map's header ("" if it can't be read).
static std::wstring map_kind(const fs::path &in) {
    std::ifstream f(in, std::ios::binary);
    char hd[0x64] = {};
    if (!f.read(hd, sizeof hd) || std::memcmp(hd, "daeh", 4) != 0) return std::wstring();
    const uint16_t t = (uint16_t)((unsigned char)hd[0x60] | (unsigned char)hd[0x61] << 8);
    return std::wstring(t == 0 ? L"Campaign" : t == 1 ? L"Multiplayer" : t == 2 ? L"UI" : L"");
}
// The map's choices: its own, else the tab's last ones (`defaults`) and its campaign worked out.
static CampaignPicks campaign_picks_for(const fs::path &in, const CampaignPicks &defaults,
                                        const std::map<std::wstring, CampaignPicks> &all) {
    auto it = all.find(lower(in.wstring()));
    if (it != all.end()) return it->second;
    CampaignPicks p = defaults;
    p.saved = false;
    p.name.clear();
    if (map_kind(in) != L"Campaign") return p;
    const std::wstring dir = lower(in.parent_path().wstring());
    for (auto &[k, v] : all)   // (the campaign another map of its folder is in)
        if (!v.name.empty() && lower(fs::path(k).parent_path().wstring()) == dir) { p.name = v.name; return p; }
    // An MCC mod's campaign maps: its campaign (the mod's title); any other folder called "maps" is a game's or a
    // folder of all sorts of maps, not one campaign's (you put a level in one here).
    if (const fs::path mod = mapcard::mcc_mod_root(in); !mod.empty()) {
        const MccItem item = mcc_item(mod);
        p.name = item.title.empty() ? mod.filename().wstring() : item.title;
        return p;
    }
    if (lower(in.parent_path().filename().wstring()) == L"maps") return p;
    p.name = in.parent_path().filename().wstring();
    return p;
}
// Every input converted for the Xbox and where it went last (conversions.txt).
static std::map<std::wstring, fs::path> latest_conversions() {
    std::map<std::wstring, fs::path> m;
    std::ifstream f(appdata_dir(CSIDL_LOCAL_APPDATA) / L"conversions.txt", std::ios::binary);
    for (std::string l; std::getline(f, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        size_t t = l.find('\t');
        if (t == std::string::npos) continue;
        m[lower(W(l.substr(0, t)))] = fs::path(W(l.substr(t + 1)));
    }
    return m;
}
// The built maps of a level converted to `out` with these choices: the level, then its pieces' that are there.
static std::vector<fs::path> level_and_pieces(const fs::path &out, const CampaignPicks &p) {
    std::vector<fs::path> v;
    std::error_code ec;
    if (!fs::exists(out, ec)) return v;
    v.push_back(out);
    const fs::path folder = out.parent_path(), root = folder.parent_path();
    const std::wstring name = folder.filename().wstring(), stem = out.stem().wstring();
    std::vector<fs::path> more;
    for (auto &m : campaign_outputs(out)) if (m != out && ((p.open && m.parent_path().filename().wstring() == name + L" Open") ||
                                                            (p.close && m.parent_path().filename().wstring() == name + L" End"))) more.push_back(m);
    for (auto &m : campaign_part_outputs(out, p.parts)) if (m != out) more.push_back(m);
    for (auto &m : more)
        if (fs::exists(m, ec)) v.push_back(m);
    return v;
}
// Every built map of a campaign's levels (each level where it was converted to last, and its pieces).
static std::vector<fs::path> campaign_maps(const std::wstring &campaign, const CampaignPicks &defaults) {
    std::vector<fs::path> v;
    if (campaign.empty()) return v;
    const auto all = load_campaigns();
    for (auto &[in, out] : latest_conversions()) {
        CampaignPicks p = campaign_picks_for(fs::path(in), defaults, all);
        if (lower(p.name) != lower(campaign)) continue;
        for (auto &m : level_and_pieces(out, p)) v.push_back(m);
    }
    return v;
}
// What a campaign's maps have in common stored once: <campaign>-<version>.shared in each folder holding their folders
// (Halo 1 Unlimited looks in the folder above a map's own); a level's own file from before (<level folder>-<version>
// .shared) goes once its maps draw on the campaign's.
static void store_campaign_shared(const std::wstring &campaign, const std::vector<fs::path> &maps, const fs::path &stock_maps,
                                  const fs::path &cache, const Log &log, std::string *text = nullptr) {
    std::map<std::wstring, std::vector<fs::path>> by_place;
    for (auto &m : maps) by_place[lower(m.parent_path().parent_path().wstring())].push_back(m);
    static std::mutex one_at_a_time;
    std::lock_guard<std::mutex> g(one_at_a_time);
    for (auto &[k, ms] : by_place) {
        if (ms.size() < 2) continue;
        const fs::path folder = ms.front().parent_path().parent_path();
        log("");
        log("==== " + N(campaign) + ": storing what its " + std::to_string(ms.size()) + " maps share once, in " + N(folder.wstring()));
        // (stock.shared kept with the app's cache, not written beside them: every Xbox's installer builds its own)
        sharedfile::Result r = sharedfile::make(folder, N(shared_name_for(campaign)), ms, stock_maps, cache, cache, log);
        const std::string t = r.ok ? r.report : "Not stored once (the maps are as they were): " + r.error;
        log(t);
        if (text) *text += t + "\n";
        if (!r.ok) continue;
        std::set<std::wstring> mine{lower(shared_name_for(campaign))};
        std::error_code ec;
        for (auto &m : ms) {
            const std::wstring lv = lower(shared_name_for(m.parent_path().filename().wstring()));
            if (mine.count(lv)) continue;
            for (auto &e : fs::directory_iterator(folder, ec)) {
                const std::wstring f = lower(e.path().filename().wstring());
                if (f.size() == lv.size() + 16 && f.compare(0, lv.size() + 1, lv + L"-") == 0 && f.compare(f.size() - 7, 7, L".shared") == 0) {
                    fs::remove(e.path(), ec);
                    if (!ec) log("  " + N(e.path().filename().wstring()) + " taken away: its maps draw on the campaign's file now");
                }
            }
        }
    }
}

// ---- the Campaign tab: a campaign level's opening and closing cutscenes, split off into maps of their own
// (campaign.hpp). The Convert tab's map, converted for the Xbox into map folders: the level in the Convert tab's
// folder, its opening cutscene in "<folder> Open" beside it, its closing one in "<folder> End". Each piece
// loads the next with map_name (Halo 1 Unlimited finds a folder beside it by name).
static void create_campaign_page() {
    const int P = 4;
    int y = 50;
    add(P, L"STATIC",
        L"A campaign level's opening and closing cutscenes can be maps of their own: each piece then needs only what it "
        L"uses of the Xbox's memory (a level over its 22 MB of tag memory may fit without them). The opening plays, "
        L"then loads the level; the level's end loads its closing cutscene, which ends as the level did. The map is the "
        L"Convert tab's, with its Xbox options; the pieces go in map folders beside the level's.",
        0, 26, y, 708, 64, ID_CA_HINT);
    y += 72;
    add(P, L"STATIC", L"", SS_PATHELLIPSIS, 26, y, 560, 20, ID_CA_MAP);
    button(P, L"Find the cutscenes", 594, y - 4, 140, ID_CA_FIND);
    y += 30;
    check(P, L"Split off the opening cutscene (the part a player can skip), as a map that plays before the level", 26, y, 708, ID_CA_OPEN);
    y += 26;
    check(P, L"Split off the closing cutscene (the level's last stretch, through the end), as a map that plays after it", 26, y, 708, ID_CA_CLOSE);
    y += 26;
    label(P, L"Gameplay parts:", 26, y, 110, ID_CA_PARTS_LBL);
    add(P, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 140, y, 360, 200, ID_CA_PARTS);
    for (int k = 1; k <= kMostParts; k++) {
        const std::wstring t = k == 1 ? L"1 (the level as one map)" : k == 2 ? L"2 (split at a BSP switch)" : std::to_wstring(k);
        SendDlgItemMessageW(g_wnd, ID_CA_PARTS, CB_ADDSTRING, 0, (LPARAM)t.c_str());
    }
    y += 30;
    label(P, L"Campaign:", 26, y, 110, ID_CA_GROUP_LBL);
    add(P, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWN | CBS_AUTOHSCROLL | WS_VSCROLL, 140, y, 360, 240, ID_CA_GROUP);
    y += 30;
    check(P, L"Store the textures and sounds the pieces (and the campaign's other levels) share once, in <campaign>-<version>.shared beside their folders (Halo 1 Unlimited v1.102)", 26, y, 708, ID_CA_SHARED);
    y += 26;
    check(P, L"And draw on stock.shared: what's in the stock maps and campaign (needs the Xbox maps folder in Settings)", 46, y, 688, ID_CA_STOCK);
    y += 32;
    button(P, L"Convert the pieces", 26, y, 160, ID_CA_CONVERT, true);
    button(P, L"Estimate parts", 196, y, 140, ID_CA_HALVES);
    y += 36;
    add(P, L"EDIT", L"", WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, 26, y, 708, 466 - y, ID_CA_REPORT, WS_EX_CLIENTEDGE);
}
// The tab's last choices (for a map with none of its own).
static CampaignPicks campaign_defaults() {
    CampaignPicks p;
    p.open = ini_get(L"ca_open", L"1") == L"1";
    p.close = ini_get(L"ca_close", L"1") == L"1";
    p.parts = std::clamp(_wtoi(ini_get(L"ca_parts", L"1").c_str()), 1, kMostParts);
    return p;
}
// Where the batch puts a map in the Xbox folder's layout (Copy to Xbox maps\Xbox\<card folder>\ or <pack>\<card
// folder>\: the same names whichever converts it), for a map the list had at `listed`. Empty: not in that layout,
// or a campaign level (the Campaign tab places those).
static fs::path planned_xbox_out(const fs::path &in, const std::wstring &item_pack, const fs::path &listed) {
    const PackLayout layout = pack_layout();
    if (layout.root.empty() || !folder_mode()) return {};
    const fs::path rel_listed = listed.lexically_relative(layout.maps());
    if (listed.empty() || rel_listed.empty() || *rel_listed.begin() == "..") return {};
    if (item_pack.empty() && !campaign_picks_for(in, campaign_defaults(), load_campaigns()).name.empty()) return {};
    const fs::path own = mapcard::card_dir(cards_root(), in);
    std::error_code ec;
    fs::path cd = fs::exists(own / "card.txt", ec) ? own : mapcard::find_card_by_output(cards_root(), listed);
    if (cd.empty()) cd = own;
    std::wstring pack;
    fs::path rel;
    const bool mcc = mcc_place(in, cd, pack, rel);
    if (!mcc) pack.clear();
    if (!item_pack.empty()) pack = item_pack;
    std::wstring folder = in.stem().wstring();
    fs::path file = lower(in.stem().wstring()) + L".map";
    if (mcc) {
        folder = rel.parent_path().filename().wstring();
        file = rel.filename();
    } else if (auto c = mapcard::load_card(cd, N(lower(in.stem().wstring()))); !c.folder.empty()) folder = W(c.folder);
    if (pack.empty()) return layout.xbox_dir() / fit_name(folder, loose_folder_chars(layout)) / file;
    const std::wstring pf = pack_folder_for(pack);
    return layout.maps() / pf / fit_name(folder, kMapListChars - 1 - pf.size()) / file;
}
static std::wstring g_campaign_map;   // (the map the tab shows the choices of)
static void campaign_page_shown() {
    fs::path in(get_text(ID_IN));
    set_text(ID_CA_MAP, in.empty() ? L"(pick a map on the Convert tab)" : L"Map: " + in.wstring());
    g_campaign_map = in.wstring();
    const auto all = load_campaigns();
    CampaignPicks p = campaign_picks_for(in, campaign_defaults(), all);
    set_check(ID_CA_OPEN, p.open);
    set_check(ID_CA_CLOSE, p.close);
    SendDlgItemMessageW(g_wnd, ID_CA_PARTS, CB_SETCURSEL, (WPARAM)(p.parts - 1), 0);
    HWND c = GetDlgItem(g_wnd, ID_CA_GROUP);
    SendMessageW(c, CB_RESETCONTENT, 0, 0);
    std::set<std::wstring> names;
    for (auto &[k, v] : all)
        if (!v.name.empty()) names.insert(v.name);
    if (!p.name.empty()) names.insert(p.name);
    SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)L"(none)");
    for (auto &n : names) SendMessageW(c, CB_ADDSTRING, 0, (LPARAM)n.c_str());
    SetWindowTextW(c, p.name.empty() ? L"(none)" : p.name.c_str());
}
// The tab's choices, kept for its map (and as the last ones).
static void save_campaign_tab() {
    if (g_campaign_map.empty() || g_campaign_map != get_text(ID_IN)) return;
    CampaignPicks p;
    p.open = checked(ID_CA_OPEN);
    p.close = checked(ID_CA_CLOSE);
    p.parts = std::max(0, (int)sel(ID_CA_PARTS)) + 1;
    HWND c = GetDlgItem(g_wnd, ID_CA_GROUP);
    std::wstring name;
    LRESULT i = SendMessageW(c, CB_GETCURSEL, 0, 0);
    if (i != CB_ERR) {
        wchar_t b[256] = {};
        SendMessageW(c, CB_GETLBTEXT, (WPARAM)i, (LPARAM)b);
        name = b;
    } else {
        name = get_text(ID_CA_GROUP);
    }
    while (!name.empty() && iswspace(name.back())) name.pop_back();
    while (!name.empty() && iswspace(name.front())) name.erase(0, 1);
    if (name == L"(none)") name.clear();
    p.name = name;
    {   // (the plan "Estimate parts" made, while it's for as many parts)
        const auto all = load_campaigns();
        auto it = all.find(lower(g_campaign_map));
        if (it != all.end() && it->second.parts == p.parts) p.part_of = it->second.part_of;
    }
    save_campaign_picks(fs::path(g_campaign_map), p);
}
static void campaign_report(const std::string &text) {
    std::wstring t;
    for (wchar_t c : W(text)) { if (c == L'\n') t += L"\r\n"; else t += c; }
    set_text(ID_CA_REPORT, t);
}
// The pieces' maps: [0] the level (the Convert tab's output), [1] the opening's, [2] the closing's.
// A piece's map file: the level's name and the piece's, 31 characters at most (a map's name, which its scenario is
// built with, can't be longer), the level's cut to leave room.
static fs::path piece_file(const std::wstring &stem, const std::wstring &suffix) {
    std::wstring s = stem.substr(0, stem.size() + suffix.size() > 31 ? 31 - std::min<size_t>(31, suffix.size()) : stem.size());
    while (!s.empty() && s.back() == L'_') s.pop_back();
    return s + suffix + L".map";
}
static std::array<fs::path, 3> campaign_outputs(const fs::path &out) {
    const fs::path folder = out.parent_path(), root = folder.parent_path();
    const std::wstring name = folder.filename().wstring(), stem = out.stem().wstring();
    return {out, root / (name + L" Open") / piece_file(stem, L"_opening"), root / (name + L" End") / piece_file(stem, L"_ending")};
}
// The gameplay parts' maps: part 1 is the level's (the Convert tab's output), part k "<folder> Pk".
static std::vector<fs::path> campaign_part_outputs(const fs::path &out, int parts) {
    const fs::path folder = out.parent_path(), root = folder.parent_path();
    const std::wstring name = folder.filename().wstring(), stem = out.stem().wstring();
    std::vector<fs::path> v{out};
    for (int k = 2; k <= parts; k++)
        v.push_back(root / (name + L" P" + std::to_wstring(k)) / piece_file(stem, L"_part" + std::to_wstring(k)));
    return v;
}
static bool campaign_ready(fs::path &in, fs::path &out, Game &from) {
    in = fs::path(get_text(ID_IN));
    out = fs::path(get_text(ID_OUT));
    from = combo_game(ID_FROM);
    if (!fs::exists(in)) { MessageBoxW(g_wnd, L"Pick the campaign map on the Convert tab first.", L"Halo Map Porter", MB_ICONINFORMATION); return false; }
    if (combo_game(ID_TO) != Game::Xbox || !folder_mode()) {
        MessageBoxW(g_wnd, L"The pieces are Xbox map folders: on the Convert tab, convert to the Xbox, with map folders (Xbox tab).",
                    L"Halo Map Porter", MB_ICONINFORMATION);
        return false;
    }
    if (out.empty() || !out.has_parent_path()) { MessageBoxW(g_wnd, L"Choose where the converted map goes on the Convert tab.", L"Halo Map Porter", MB_ICONINFORMATION); return false; }
    return true;
}
// The plan an estimate's report ends with ("HMP_PARTS:" and each BSP's part), taken out of `text`.
static bool take_plan(std::string &text, std::vector<int> &part_of, int &most) {
    size_t at = text.find("HMP_PARTS:");
    if (at == std::string::npos) return false;
    part_of.clear();
    most = -1;
    for (size_t a = at + 10; a < text.size() && text[a] != '\n';) {
        size_t b = text.find_first_of(",\n", a);
        if (b == std::string::npos) b = text.size();
        part_of.push_back(std::atoi(text.substr(a, b - a).c_str()));
        most = std::max(most, part_of.back());
        a = b < text.size() && text[b] == ',' ? b + 1 : b;
    }
    text.erase(at);
    return true;
}
static Config campaign_config(const fs::path &in) {
    Config cfg = make_config();
    apply_xbox_options(cfg);
    apply_map_picks(cfg, in);
    apply_shader_picks(cfg, in);
    apply_user_scripts(cfg, in);
    return cfg;
}
static void start_campaign_find() {
    fs::path in, out;
    Game from;
    if (!campaign_ready(in, out, from)) return;
    save_settings();
    Config cfg = campaign_config(in);
    cfg.campaign_split = 0;
    cfg.xbox_prepare_only = true;
    set_busy(true);
    SetWindowTextW(g_log, L"");
    campaign_report("Finding the cutscenes (the map is prepared for the Xbox first: this takes as long as an Unpack)...");
    append_log(L"Finding " + in.filename().wstring() + L"'s cutscenes...");
    std::thread([=] {
        fs::path dummy = cfg.cache_dir / "campaign" / (in.stem().u8string() + ".map");
        Result r = convert_map(cfg, in, from, Game::Xbox, dummy, false, post_log, nullptr);
        auto *text = new std::string(r.ok ? (r.campaign.empty() ? std::string("Not a campaign level (its scenario is a multiplayer one), or it has no scripts.")
                                                                 : r.campaign)
                                          : "Couldn't prepare the map: " + r.error);
        PostMessageW(g_wnd, WM_APP_CAMPAIGN, 0, (LPARAM)text);
        finish(r, "Prepared the map", Keys{"", "", "", true}, false, true);
    }).detach();
}
// "Estimate halves": the level (without the cutscenes ticked) prepared, then built as two halves at each place its
// BSPs switch, for what each would need of the tag memory (Config::campaign_halves). Nothing is written to the output.
static void start_campaign_halves() {
    fs::path in, out;
    Game from;
    if (!campaign_ready(in, out, from)) return;
    save_settings();
    Config cfg = campaign_config(in);
    const bool opening = checked(ID_CA_OPEN), closing = checked(ID_CA_CLOSE);
    cfg.campaign_split = (opening ? 1 : 0) | (closing ? 2 : 0);
    cfg.campaign_piece = 0;
    cfg.campaign_level_folder = N(out.parent_path().filename().wstring());
    cfg.campaign_closing_folder = N(campaign_outputs(out)[2].parent_path().filename().wstring());
    cfg.campaign_halves = true;
    cfg.work_tag = "halves";
    set_busy(true);
    SetWindowTextW(g_log, L"");
    campaign_report("Estimating the parts (the map is prepared as for Convert, then each BSP built quickly on its own, then the parts planned: this takes a while)...");
    append_log(L"Estimating " + in.filename().wstring() + L" in parts...");
    std::thread([=] {
        fs::path dummy = cfg.cache_dir / "campaign" / (in.stem().u8string() + ".map");
        Result r = convert_map(cfg, in, from, Game::Xbox, dummy, false, post_log, nullptr);
        std::string text = r.ok ? r.campaign : "Couldn't prepare the map: " + r.error;
        // (the plan, kept for the map: Convert the pieces builds those parts)
        std::vector<int> part_of;
        int most = -1;
        if (r.ok && take_plan(text, part_of, most)) {
            if (most >= 0 && most < kMostParts) {
                const auto all = load_campaigns();
                CampaignPicks p = campaign_picks_for(in, campaign_defaults(), all);
                p.open = opening;
                p.close = closing;
                p.parts = most + 1;
                p.part_of = part_of;
                save_campaign_picks(in, p);
                PostMessageW(g_wnd, WM_APP_CAMPAIGN, 1, (LPARAM) new std::string());
            }
        }
        PostMessageW(g_wnd, WM_APP_CAMPAIGN, 0, (LPARAM) new std::string(text));
        finish(r, "Estimated the parts (the Campaign tab shows them)", Keys{}, false, false, true);
    }).detach();
}
// A level converted as pieces (the Campaign tab's choices `p`): its opening and closing cutscenes as maps of their own,
// and its gameplay parts (the first in the level's folder `out`, each loading the next). `failed`: the pieces that
// didn't build. Returns the level's (its first part's) result.
static Result convert_level_pieces(const Config &cfg_in, const fs::path &in, Game from, const fs::path &out, const CampaignPicks &p,
                                   bool share, const std::string &title, const fs::path &card_dir, const std::string &card_name,
                                   std::string &failed) {
    const bool opening = p.open, closing = p.close;
    int parts = p.parts;
    Config cfg = cfg_in;
    const auto outs = campaign_outputs(out);
    cfg.campaign_split = (opening ? 1 : 0) | (closing ? 2 : 0);
    cfg.campaign_level_folder = N(out.parent_path().filename().wstring());
    cfg.campaign_closing_folder = N(outs[2].parent_path().filename().wstring());
    std::vector<int> plan = (int)p.part_of.size() > 0 && p.parts > 1 ? p.part_of : std::vector<int>();
    if (parts > 1 && plan.empty()) {
        // No plan for these parts yet ("Estimate parts" not run for them): the estimate first, and its plan built.
        post_log("");
        post_log("==== No plan for the parts yet: estimating them first (as \"Estimate parts\" does)");
        Config e = cfg;
        e.campaign_piece = 0;
        e.campaign_halves = true;
        e.work_tag = "halves";
        const fs::path dummy = cfg.cache_dir / "campaign" / (in.stem().u8string() + ".map");
        Result er = convert_map(e, in, from, Game::Xbox, dummy, false, post_log, nullptr);
        std::string text = er.ok ? er.campaign : er.error;
        int most = -1;
        if (text.find("The level has one BSP") != std::string::npos) {
            // (parts picked for a level with one BSP: nothing to split, so it's one map, with its cutscene pieces if
            // picked; the choice saved as that, so it isn't tried again)
            post_log("  The level has one BSP, so it can't be split into parts: it's converted as one map" +
                     std::string(opening || closing ? " (with its cutscene pieces)" : ""));
            parts = 1;
            plan.clear();
            CampaignPicks keep = campaign_picks_for(in, campaign_defaults(), load_campaigns());
            keep.parts = 1;
            keep.part_of.clear();
            save_campaign_picks(in, keep);
            PostMessageW(g_wnd, WM_APP_CAMPAIGN, 1, (LPARAM) new std::string());
        } else if (!er.ok || !take_plan(text, plan, most) || most < 0) {
            failed += "the parts: they couldn't be planned: " + (text.empty() ? std::string("no plan came out") : text) + "\n";
            return Result();
        }
        if (parts > 1) post_log(text);
        if (parts > 1 && most >= kMostParts) {
            failed += "the parts: the plan needs " + std::to_string(most + 1) + " parts, more than the " + std::to_string(kMostParts) + " a level can have\n";
            return Result();
        }
        if (parts > 1) {
            if (most + 1 != parts) post_log("  (the plan makes " + std::to_string(most + 1) + " parts, not the " + std::to_string(parts) + " picked: its parts are built)");
            parts = most + 1;
            CampaignPicks keep = campaign_picks_for(in, campaign_defaults(), load_campaigns());
            keep.open = opening;
            keep.close = closing;
            keep.parts = parts;
            keep.part_of = plan;
            save_campaign_picks(in, keep);
            PostMessageW(g_wnd, WM_APP_CAMPAIGN, 1, (LPARAM) new std::string());
        }
    }
    const auto part_outs = campaign_part_outputs(out, parts);
    Config cfg2 = cfg;
    cfg2.campaign_parts = parts;
    if (!plan.empty()) cfg2.campaign_part_of = plan;
    // (a level in parts isn't the Custom Edition map any more: no Perfect Conversion, nothing linked to play with it)
    if (parts > 1) cfg2.xbox_perfect = false;
    for (auto &po : part_outs) cfg2.campaign_part_folders.push_back(N(po.parent_path().filename().wstring()));
    // the pieces first (each its own map folder, with an info.txt naming it), then the level
    for (int piece : {1, 2}) {
        if ((piece == 1 && !opening) || (piece == 2 && !closing)) continue;
        Config c = cfg;
        c.campaign_piece = piece;
        c.work_tag = piece == 1 ? "opening" : "ending";   // (its own work folder: kept for a look if it fails)
        const fs::path o = outs[(size_t)piece];
        std::error_code ec;
        fs::create_directories(o.parent_path(), ec);
        post_log("");
        post_log(std::string("==== ") + (piece == 1 ? "The opening cutscene" : "The closing cutscene") + " -> " + N(o.wstring()));
        Result r = convert_map(c, in, from, Game::Xbox, o, share, post_log, nullptr);
        if (r.no_piece) {   // (none in the level: it starts, or ends, without one)
            post_log(std::string("  ") + (piece == 1 ? "No opening" : "No closing") + " cutscene found in the level's scripts, so there's no piece to make: "
                     "the level " + (piece == 1 ? "starts the campaign" : "ends") + " itself.");
            std::error_code ec;
            if (fs::exists(o, ec)) fs::remove(o, ec);   // (one from an earlier conversion would still be loaded)
            fs::remove(o.parent_path(), ec);              // (its folder, when that leaves it empty)
            continue;
        }
        if (!r.ok) {   // (a level's pieces go together: the rest aren't built)
            failed += std::string(piece == 1 ? "the opening" : "the closing") + ": " + r.error + "\n";
            post_log("  (the level's other pieces aren't built: its pieces go together)");
            return Result();
        }
        mapcard::Card card;
        card.name = (title.empty() ? N(out.parent_path().filename().wstring()) : title) + (piece == 1 ? " (opening)" : " (ending)");
        card.desc = piece == 1 ? "The level's opening cutscene: plays, then loads the level." : "The level's closing cutscene.";
        std::string err;
        if (!mapcard::write_info_txt(card, o.parent_path(), err)) post_log("Map card: " + err);
    }
    // The level, or its gameplay parts one after another (the first in the level's folder, each loading the next).
    Result r;
    for (int part = parts - 1; part >= 0; part--) {
        const fs::path o = part_outs[(size_t)part];
        post_log("");
        post_log(parts > 1 ? "==== Part " + std::to_string(part + 1) + " of " + std::to_string(parts) + " of the level -> " + N(o.wstring())
                           : "==== The level -> " + N(out.wstring()));
        Config c = cfg2;
        c.campaign_piece = 0;
        c.campaign_part = part;
        if (part > 0) c.work_tag = "part" + std::to_string(part + 1);
        std::error_code ec;
        fs::create_directories(o.parent_path(), ec);
        Result pr = convert_map(c, in, from, Game::Xbox, o, share, post_log, nullptr);
        if (part > 0) {
            if (!pr.ok) {
                failed += "part " + std::to_string(part + 1) + ": " + pr.error + "\n";
                post_log("  (the level's other parts aren't built: its pieces go together)");
                return Result();
            }
            mapcard::Card card;
            card.name = (title.empty() ? N(out.parent_path().filename().wstring()) : title) + " (part " + std::to_string(part + 1) + ")";
            card.desc = "Part " + std::to_string(part + 1) + " of the level: the part before loads it, carrying the player over.";
            std::string err;
            if (!mapcard::write_info_txt(card, o.parent_path(), err)) post_log("Map card: " + err);
            continue;
        }
        r = pr;
        if (r.ok) {
            std::string t = card_traits(c, card_dir, card_name, out, out.parent_path());
            if (!t.empty()) post_log(t);
            remember_conversion(in, out);
        }
    }
    return r;
}

static void start_campaign_convert() {
    fs::path in, out;
    Game from;
    if (!campaign_ready(in, out, from)) return;
    const bool opening = checked(ID_CA_OPEN), closing = checked(ID_CA_CLOSE);
    const int parts = std::max(0, (int)sel(ID_CA_PARTS)) + 1;
    if (!opening && !closing && parts < 2) {
        MessageBoxW(g_wnd, L"Tick the cutscenes to split off, or choose gameplay parts (or convert the whole level on the Convert tab).",
                    L"Halo Map Porter", MB_ICONINFORMATION);
        return;
    }
    if (!check_card_folder(conv_card())) return;
    // A level of a campaign, converted into the Build tab's Xbox folder: in the campaign's pack (Copy to Xbox maps\<pack>\).
    const PackLayout layout = pack_layout();
    const std::wstring campaign_name = campaign_picks_for(in, campaign_defaults(), load_campaigns()).name;
    if (!layout.root.empty() && !campaign_name.empty()) {
        const fs::path above = out.parent_path().parent_path();
        const std::wstring pack = pack_folder_for(campaign_name);
        if (same_path(above, layout.xbox_dir()) || same_path(above, layout.maps() / pack) || same_path(above, layout.root))
            out = layout.maps() / pack / fit_name(out.parent_path().filename().wstring(), kMapListChars - 1 - pack.size() - kPieceChars) /
                  out.filename();
    }
    std::wstring card_note;
    if (!write_card(conv_card_dir(), conv_card_name(), out, card_note)) return;
    save_settings();
    const Config cfg = campaign_config(in), cfg_in = cfg;
    const auto outs = campaign_outputs(out);
    const auto part_outs = campaign_part_outputs(out, parts);
    const fs::path card_dir = conv_card_dir();
    const std::string card_name = N(conv_card_name());
    const std::string title = mapcard::load_card(card_dir, card_name).name;
    const bool share = checked(ID_SHARE), store_shared = checked(ID_CA_SHARED), use_stock = checked(ID_CA_STOCK);
    const CampaignPicks defaults = campaign_defaults();
    set_busy(true);
    SetWindowTextW(g_log, L"");
    append_log(L"Converting " + in.filename().wstring() + L" as pieces: " + (opening ? L"its opening cutscene, " : L"") +
               (parts > 1 ? L"the level in " + std::to_wstring(parts) + L" parts" : L"the level") + (closing ? L", its closing cutscene" : L""));
    if (!card_note.empty()) append_log(card_note);
    std::thread([=] {
        std::string failed;
        CampaignPicks pk;
        pk.open = opening;
        pk.close = closing;
        pk.parts = parts;
        {   // (the plan "Estimate parts" made for it)
            const auto all = load_campaigns();
            auto it = all.find(lower(in.wstring()));
            if (it != all.end() && it->second.parts == parts) pk.part_of = it->second.part_of;
        }
        const auto started = fs::file_time_type::clock::now();
        Result r = convert_level_pieces(cfg_in, in, from, out, pk, share, title, card_dir, card_name, failed);
        if (!failed.empty()) {
            r.ok = false;
            r.error = "Pieces that didn't build:\n" + failed + (r.error.empty() ? "" : "the level: " + r.error);
        }
        if (!layout.root.empty() && (r.ok ? !campaign_name.empty() : true)) {   // (linked: its PC map copied beside the others;
            std::string where;                                                 // failed: its folders taken away, but an earlier run's)
            place_conversion(layout, in, out, r, where, post_log, started);
        }
        // What the pieces have in common stored once (sharedfile.hpp), in <level folder>-<version>.shared beside their
        // folders: every piece there, converted now or before (one drawing on it is read through it, and draws on the new
        // one).
        std::string campaign = r.campaign;
        if (store_shared && r.ok && !campaign_name.empty()) {
            // (the campaign's: every level of it converted, and their pieces)
            std::string text;
            store_campaign_shared(campaign_name, campaign_maps(campaign_name, defaults), use_stock ? cfg.xbox_maps_dir : fs::path(),
                                  cfg.cache_dir / "shared", post_log, &text);
            campaign += (campaign.empty() ? "" : "\n") + std::string("Shared files:\n") + text;
        } else if (store_shared && r.ok) {
            std::vector<fs::path> pieces;
            std::error_code ec;
            for (size_t k : {1, 0, 2})
                if (fs::exists(outs[k], ec)) pieces.push_back(outs[k]);
            for (size_t k = 1; k < part_outs.size(); k++)
                if (fs::exists(part_outs[k], ec)) pieces.push_back(part_outs[k]);
            const fs::path folder = out.parent_path().parent_path();
            post_log("");
            post_log("==== Storing what the pieces share once, in " + N(folder.wstring()));
            sharedfile::Result s = sharedfile::make(folder, N(out.parent_path().filename().wstring()), pieces,
                                                    use_stock ? cfg.xbox_maps_dir : fs::path(), cfg.cache_dir / "shared",
                                                    cfg.cache_dir / "shared", post_log);
            const std::string text = s.ok ? s.report : "Not stored once: " + s.error + "\n";
            post_log(text);
            campaign += (campaign.empty() ? "" : "\n") + std::string("Shared files:\n") + text;
        }
        PostMessageW(g_wnd, WM_APP_CAMPAIGN, 0, (LPARAM) new std::string(campaign));
        finish(r, "Converted the level and its cutscenes", Keys{"", "", "", true});
    }).detach();
}

// ---- the batch window (batch_win.hpp): earlier conversions to the Xbox, converted again one after another

// A map converted somewhere other than last time (added to a pack, or moved out of one): its earlier output taken
// away, so the Xbox doesn't list it twice. Only a folder under Copy to Xbox maps that holds just that map (no other
// map converted to it last), and only what a conversion writes there (the map, its link files, info.txt,
// preview.bin, bots.txt, showcase.txt): the folder goes when that leaves it empty. The Xbox's learned bot paths
// (bots_learned.txt) move to the new folder when it has none. A linked map's PC copy goes too when the new one
// isn't linked (the old one's, beside the other PC maps). Call before remember_conversion records the new output.
static void clear_previous_output(const PackLayout &l, const fs::path &in, const fs::path &now, bool linked_now, const Log &log) {
    if (l.root.empty() || now.empty()) return;
    const auto latest = latest_conversions();
    auto it = latest.find(lower(in.wstring()));
    if (it == latest.end()) return;
    const fs::path prev = it->second, dir = prev.parent_path();
    std::error_code ec;
    if (same_path(dir, now.parent_path()) || !fs::is_directory(dir, ec)) return;
    const fs::path rel = dir.lexically_relative(l.maps());
    if (rel.empty() || rel == "." || *rel.begin() == ".." || std::distance(rel.begin(), rel.end()) < 2) return;
    for (auto &[other_in, other_out] : latest)   // (another map's folder now)
        if (other_in != it->first && same_path(other_out.parent_path(), dir)) return;
    const bool was_linked = [&] {
        for (auto &e : fs::directory_iterator(dir, ec))
            if (lower(e.path().extension().wstring()) == L".h1ulink") return true;
        return false;
    }();
    static const std::set<std::wstring> made{L"info.txt", L"preview.bin", L"bots.txt", L"showcase.txt"};
    int removed = 0;
    std::vector<fs::path> files;
    for (auto &e : fs::directory_iterator(dir, ec)) files.push_back(e.path());
    for (auto &f : files) {
        const std::wstring name = lower(f.filename().wstring()), ext = lower(f.extension().wstring());
        std::error_code e2;
        if (name == L"bots_learned.txt") {
            const fs::path to = now.parent_path() / f.filename();
            if (!fs::exists(to, e2)) fs::rename(f, to, e2);
            continue;
        }
        if (same_path(f, prev) || ext == L".h1ulink" || made.count(name)) {
            fs::remove(f, e2);
            if (!e2) removed++;
        }
    }
    std::error_code e3;
    const bool gone = fs::is_empty(dir, e3) && fs::remove(dir, e3);
    if (was_linked && !linked_now) {
        std::error_code e4;
        const fs::path ce = l.ce_dir() / in.filename();
        if (fs::exists(ce, e4) && fs::remove(ce, e4)) removed++;
    }
    if (removed || gone)
        log("Took away its earlier output in " + N(dir.wstring()) + (gone ? "" : " (the folder kept: it holds other files)") +
            ", now that it's in " + N(now.parent_path().wstring()));
}

// The H1U Map Releases sheet's Picks (Dec 2026: it runs on this PC, map_tracker\tracker.py, and rewrites
// map_tracker\picks.json every time a call changes): {"maps": [folder keys ("+CE Digsite/Deathtrap", the Xbox map's folder under Copy to Xbox maps), or .map base names for
// maps not converted yet], "packs": [pack folder names]}, in
// map_tracker beside this program (H:\HaloMapPorter is the same folder) or H:\HaloMapPorter\map_tracker. Only read.
// The strings of each array named, as JSON writes them; false when there's no such file.
static bool read_picks(std::set<std::wstring> &w) {
    std::vector<fs::path> where;
    wchar_t exe[MAX_PATH] = {};
    if (GetModuleFileNameW(nullptr, exe, MAX_PATH)) where.push_back(fs::path(exe).parent_path() / L"map_tracker" / L"picks.json");
    where.push_back(L"H:\\HaloMapPorter\\map_tracker\\picks.json");
    std::string t;
    for (auto &p : where) {
        std::ifstream f(p, std::ios::binary);
        if (!f) continue;
        t.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
        break;
    }
    if (t.empty()) return false;
    auto strings_of = [&](const char *key, const std::wstring &prefix) {
        size_t k = t.find(std::string("\"") + key + "\"");
        if (k == std::string::npos) return;
        size_t i = t.find('[', k), end = i == std::string::npos ? i : t.find(']', i);
        if (i == std::string::npos || end == std::string::npos) return;
        while ((i = t.find('"', i + 1)) != std::string::npos && i < end) {
            std::string v;
            size_t j = i + 1;
            for (; j < t.size() && t[j] != '"'; j++) {
                if (t[j] == '\\' && j + 1 < t.size()) {
                    char c = t[++j];
                    if (c == 'u' && j + 4 < t.size()) {   // (\uXXXX: as UTF-8)
                        unsigned u = (unsigned)strtoul(t.substr(j + 1, 4).c_str(), nullptr, 16);
                        j += 4;
                        if (u < 0x80) v += (char)u;
                        else if (u < 0x800) { v += (char)(0xC0 | (u >> 6)); v += (char)(0x80 | (u & 0x3F)); }
                        else { v += (char)(0xE0 | (u >> 12)); v += (char)(0x80 | ((u >> 6) & 0x3F)); v += (char)(0x80 | (u & 0x3F)); }
                    } else {
                        v += c == 'n' ? '\n' : c == 't' ? '\t' : c;
                    }
                } else {
                    v += t[j];
                }
            }
            if (!v.empty()) w.insert(prefix + lower(W(v)));
            i = j;
            end = t.find(']', i);   // (a ']' inside a name moved the end on)
            if (end == std::string::npos) break;
        }
    };
    strings_of("maps", L"");
    strings_of("packs", L"pack:");
    return true;
}

// The working set: the release sheet's Picks (read_picks), or else working_set.txt beside the app's other files (one
// map name a line, "cliffhanger", and packs as "pack:<name>" lines: what the sheet wrote when it ran on claude.ai, through
// the hmp helper). Lower case. Read when the batch window opens and at its "refresh" (the working set again).
static std::set<std::wstring> read_working_set() {
    std::set<std::wstring> w;
    if (read_picks(w)) return w;
    std::ifstream f(appdata_dir(CSIDL_LOCAL_APPDATA) / L"working_set.txt", std::ios::binary);
    for (std::string l; std::getline(f, l);) {
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        if (l.empty() || l[0] == '#') continue;
        w.insert(lower(W(l)));
    }
    return w;
}

// "Stage for the Xbox": the working set in one folder laid out as the Xbox's maps folder, <Save to>\To Xbox\maps\:
// each map on its own (Crossplay or Xbox) in maps\Working\<its folder>\, a pack's maps with their pack, the whole pack
// folder (its .shared and every map in it) as maps\<pack>\. Made again each time (files hard-linked where they can be:
// no copying). staged.txt keeps what went in; "Delete these on the Xbox.txt" lists what the last staging had and this
// one doesn't (an updated pack's old .shared, a map that moved or left the working set).
static const wchar_t *kWorkingPack = L"Working";
static std::wstring stage_for_xbox(HWND owner, const std::vector<batchui::Item> &items, const std::vector<std::wstring> &packs) {
    const PackLayout l = pack_layout();
    if (l.root.empty()) return L"Staging needs the batch's \"Save to\" folder (it stages from Copy to Xbox maps there).";
    const fs::path stage = l.root / L"To Xbox", maps = stage / L"maps";
    std::error_code ec;
    // What to put where: (source folder, its place under maps\), whole folders.
    std::vector<std::pair<fs::path, fs::path>> plan;
    std::set<std::wstring> planned;
    std::vector<std::wstring> missing;
    for (size_t i = 0; i < items.size(); i++) {
        const fs::path out(items[i].out), dir = out.parent_path();
        if (!fs::exists(out, ec)) { missing.push_back(fs::path(items[i].in).filename().wstring()); continue; }
        const fs::path rel = dir.lexically_relative(l.maps());
        fs::path from, to;
        if (!rel.empty() && *rel.begin() != ".." && std::distance(rel.begin(), rel.end()) == 2 &&
            (same_path(*rel.begin(), l.crossplay) || same_path(*rel.begin(), l.xbox))) {
            from = dir;
            to = fs::path(kWorkingPack) / dir.filename();
        } else if (!rel.empty() && *rel.begin() != ".." && std::distance(rel.begin(), rel.end()) == 2) {
            from = l.maps() / *rel.begin();   // (a pack: all of it)
            to = *rel.begin();
        } else {
            from = dir;   // (saved somewhere of its own: as a map on its own)
            to = fs::path(kWorkingPack) / dir.filename();
        }
        (void)packs;
        if (planned.insert(lower(to.wstring())).second) plan.push_back({from, to});
    }
    if (plan.empty()) return L"Nothing staged: the working set's maps aren't converted yet" +
                             (missing.empty() ? std::wstring(L".") : L" (" + std::to_wstring(missing.size()) + L" not found).");
    // What the last staging had.
    std::set<std::wstring> before, now;
    {
        std::ifstream f(stage / L"staged.txt", std::ios::binary);
        for (std::string s; std::getline(f, s);) {
            if (!s.empty() && s.back() == '\r') s.pop_back();
            if (!s.empty()) before.insert(W(s));
        }
    }
    // Made again: the old maps folder away, each planned folder linked (or copied) in.
    fs::remove_all(maps, ec);
    fs::create_directories(maps, ec);
    long long bytes = 0;
    int files = 0;
    for (auto &[from, to] : plan)
        for (auto it = fs::recursive_directory_iterator(from, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
            if (!it->is_regular_file(ec)) continue;
            const fs::path rel = it->path().lexically_relative(from), dst = maps / to / rel;
            std::error_code e2;
            fs::create_directories(dst.parent_path(), e2);
            fs::create_hard_link(it->path(), dst, e2);
            if (e2) { e2.clear(); fs::copy_file(it->path(), dst, fs::copy_options::overwrite_existing, e2); }
            if (e2) continue;
            now.insert((fs::path(L"maps") / to / rel).wstring());
            bytes += (long long)fs::file_size(it->path(), e2);
            files++;
        }
    // What to delete on the Xbox: last time's files not staged now (whole folders when nothing of one is staged now).
    std::vector<std::wstring> gone;
    {
        std::set<std::wstring> now_dirs;
        for (auto &n : now) now_dirs.insert(lower(fs::path(n).parent_path().wstring()));
        std::set<std::wstring> dirs_listed;
        for (auto &b : before) {
            if (now.count(b)) continue;
            const fs::path d = fs::path(b).parent_path();
            if (!now_dirs.count(lower(d.wstring()))) {   // (its folder isn't staged now: the folder)
                if (dirs_listed.insert(lower(d.wstring())).second) gone.push_back(d.wstring() + L"\\  (the whole folder)");
            } else gone.push_back(b);
        }
    }
    {
        std::ofstream f(stage / L"staged.txt", std::ios::binary | std::ios::trunc);
        for (auto &n : now) f << N(n) << "\r\n";
    }
    {
        std::ofstream f(stage / L"Delete these on the Xbox.txt", std::ios::binary | std::ios::trunc);
        f << "# Delete these from the Xbox's E:\\...\\maps folder before copying To Xbox\\maps over it (they were staged last time\r\n"
             "# and aren't now: an updated pack's old shared file, a map that moved or left the working set).\r\n";
        if (gone.empty()) f << "# (nothing)\r\n";
        for (auto &g : gone) f << N(g) << "\r\n";
    }
    ShellExecuteW(owner, L"open", stage.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    wchar_t mb[32];
    swprintf(mb, 32, L"%.1f MB", bytes / 1048576.0);
    return L"Staged " + std::to_wstring(plan.size()) + L" folder" + (plan.size() == 1 ? L"" : L"s") + L" (" + std::to_wstring(files) +
           L" files, " + mb + L") in " + stage.wstring() + L"\\maps" +
           (gone.empty() ? L"; nothing to delete on the Xbox" : L"; " + std::to_wstring(gone.size()) + L" to delete on the Xbox first (see its list)") +
           (missing.empty() ? L"." : L"; " + std::to_wstring(missing.size()) + L" not converted yet.");
}

// Every map converted for the Xbox, "input\toutput" lines (newest last), for the batch window.
static fs::path history_file() { return appdata_dir(CSIDL_LOCAL_APPDATA) / L"conversions.txt"; }
static std::mutex g_history_lock;
// qc.txt beside an Xbox map: its showcase QC for the H1U Map Releases page (read by hmp_helper): "showcase\t" pass,
// fix, unchecked (no QC yet) or changed (QC'd, but the flythrough there isn't the one QC'd), and the note.
static void write_qc(const fs::path &in, const fs::path &folder) {
    std::error_code ec;
    if (folder.empty() || !fs::is_directory(folder, ec)) return;
    const shadersui::Picks picks = load_shader_picks(in);
    std::string shots;
    {
        std::ifstream sc(folder / L"showcase.txt", std::ios::binary);
        if (sc) shots.assign((std::istreambuf_iterator<char>(sc)), std::istreambuf_iterator<char>());
        else shots = picks.showcase;
    }
    std::string state = picks.showcase_qc.empty() ? "unchecked"
                        : !shots.empty() && shadersui::shots_fingerprint(shots) != picks.showcase_qc_shots ? "changed"
                                                                                                           : picks.showcase_qc;
    std::string note = picks.showcase_qc_note;
    for (auto &c : note) if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    std::ofstream f(folder / L"qc.txt", std::ios::binary | std::ios::trunc);
    f << "showcase\t" << state << "\r\n";
    if (!note.empty()) f << "showcase_note\t" << note << "\r\n";
}
// The folder of a map's latest conversion (conversions.txt). Empty: none.
static fs::path latest_output_folder(const fs::path &in) {
    std::lock_guard<std::mutex> g(g_history_lock);
    std::ifstream f(history_file(), std::ios::binary);
    const std::wstring key = lower(in.wstring());
    fs::path out;
    for (std::string l; std::getline(f, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        size_t tab = l.find('\t');
        if (tab != std::string::npos && lower(W(l.substr(0, tab))) == key) out = fs::path(W(l.substr(tab + 1)));
    }
    return out.empty() ? out : out.parent_path();
}
// A pack's order.txt (the menu order of its maps on the Xbox), for a pack of an MCC mod's maps: the order the mod lists
// them in (CampaignInfo.json's levels first to last, then ModInfo.json's multiplayer maps), each map's source found by
// the conversions list; what isn't one of its after, by folder name. Written when one of the pack's maps comes from a
// mod that lists its maps, and order.txt isn't there, is this one's, or is a plain list (one with # notes of its own
// stays as it is).
static void write_pack_order(const fs::path &pack) {
    static std::mutex one_at_a_time;   // (a batch's maps finish at once)
    std::lock_guard<std::mutex> g1(one_at_a_time);
    std::error_code ec;
    if (!fs::is_directory(pack, ec) || lower(pack.parent_path().filename().wstring()) != L"copy to xbox maps") return;
    std::map<std::wstring, fs::path> source;   // (a map's output, lowercase: what it was made from; the latest)
    {
        std::lock_guard<std::mutex> g(g_history_lock);
        std::ifstream f(history_file(), std::ios::binary);
        std::string line;
        while (std::getline(f, line)) {
            while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
            const size_t t = line.find('\t');
            if (t != std::string::npos) source[lower(W(line.substr(t + 1)))] = fs::path(W(line.substr(0, t)));
        }
    }
    struct Item { std::wstring folder; int rank; bool part = false; };   // (part: a split level's later part)
    std::vector<Item> items;
    std::map<std::wstring, std::vector<std::vector<std::string>>> orders;   // (by mod folder)
    bool any = false;
    for (auto &de : fs::directory_iterator(pack, ec)) {
        if (!de.is_directory(ec)) continue;
        fs::path map;
        for (auto &f : fs::directory_iterator(de.path(), ec))
            if (f.is_regular_file(ec) && lower(f.path().extension().wstring()) == L".map") { map = f.path(); break; }
        if (map.empty()) continue;
        Item it{de.path().filename().wstring(), INT_MAX};
        {   // (a .map name ending in part2 or higher: _part2, _part_3, " part 4")
            static const std::wregex later(L"(^|[ _])part[ _]?0*([2-9]|[1-9][0-9]+)$", std::regex::icase);
            it.part = std::regex_search(map.stem().wstring(), later);
        }
        auto src = source.find(lower(map.wstring()));
        if (src != source.end()) {
            const fs::path mod = mapcard::mcc_mod_root(src->second);
            if (!mod.empty()) {
                auto o = orders.find(lower(mod.wstring()));
                if (o == orders.end()) o = orders.emplace(lower(mod.wstring()), mapcard::mcc_mod_order(mod)).first;
                const std::string stem = N(lower(src->second.stem().wstring()));
                for (size_t k = 0; k < o->second.size() && it.rank == INT_MAX; k++)
                    for (auto &n : o->second[k]) if (n == stem) { it.rank = (int)k; any = true; break; }
            }
        }
        items.push_back(it);
    }
    if (!any) return;
    const fs::path file = pack / L"order.txt";
    const std::string mark = "(Halo Map Porter wrote this: the order the mod lists its maps in)";
    std::set<std::wstring> hidden;   // (the folders order.txt hides already: "-" before the name)
    if (fs::exists(file, ec)) {
        std::ifstream f(file, std::ios::binary);
        std::string line;
        while (std::getline(f, line)) {
            while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
            if (!line.empty() && line[0] == '#' && line.find(mark) == std::string::npos) return;   // (notes of its own: someone's)
            if (line.size() > 1 && line[0] == '-') hidden.insert(lower(W(line.substr(1))));
        }
    }
    std::stable_sort(items.begin(), items.end(), [](const Item &a, const Item &b) {
        return a.rank != b.rank ? a.rank < b.rank : lower(a.folder) < lower(b.folder);
    });
    std::string txt = "# " + N(pack.filename().wstring()) + " - the order its maps appear in the menu " + mark + "\r\n";
    txt += "# A leading \"-\" hides a level from the game's lists (Halo 1 Unlimited 1.250): a split level's later parts, so a "
           "campaign starts at its beginning (opence.ini show_campaign_parts = 1 shows them)\r\n";
    for (auto &i : items) txt += (i.part || hidden.count(lower(i.folder)) ? "-" : "") + N(i.folder) + "\r\n";
    std::string was;
    {
        std::ifstream f(file, std::ios::binary);
        was.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    }
    if (was == txt) return;
    std::ofstream o(file, std::ios::binary | std::ios::trunc);
    o << txt;
}
static void remember_conversion(const fs::path &in, const fs::path &out) {
    {
        std::lock_guard<std::mutex> g(g_history_lock);
        std::error_code ec;
        fs::create_directories(history_file().parent_path(), ec);
        std::ofstream f(history_file(), std::ios::binary | std::ios::app);
        f << N(in.wstring()) << '\t' << N(out.wstring()) << '\n';
    }
    write_qc(in, out.parent_path());
    write_pack_order(out.parent_path().parent_path());
}
// Which map each level file a conversion leaves (levels\<scenario>.lsh, the Level window's) was made from: the
// Showcase window opens on it at once instead of measuring the map again ("input\tlevel file", newest last; a file
// another map's conversion wrote over since is that map's).
static fs::path made_from_file() { return appdata_dir(CSIDL_LOCAL_APPDATA) / L"levels" / L"made_from.txt"; }
static void remember_level(const fs::path &in, const fs::path &lsh) {
    if (lsh.empty()) return;
    std::lock_guard<std::mutex> g(g_history_lock);
    std::ofstream f(made_from_file(), std::ios::binary | std::ios::app);
    f << N(in.wstring()) << '\t' << N(lsh.wstring()) << '\n';
}
static fs::path level_made_from(const fs::path &in) {
    std::unique_lock<std::mutex> g(g_history_lock);
    std::ifstream f(made_from_file(), std::ios::binary);
    const std::wstring key = lower(in.wstring());
    fs::path mine;
    std::map<std::wstring, std::wstring> last_input;   // level file -> the map that wrote it last
    for (std::string l; std::getline(f, l);) {
        if (!l.empty() && l.back() == '\r') l.pop_back();
        const size_t tab = l.find('\t');
        if (tab == std::string::npos) continue;
        const std::wstring i = lower(W(l.substr(0, tab))), file = W(l.substr(tab + 1));
        last_input[lower(file)] = i;
        if (i == key) mine = fs::path(file);
    }
    g.unlock();   // (latest_output_folder takes it)
    std::error_code ec;
    if (!mine.empty() && last_input[lower(mine.wstring())] != key) return {};   // (another map's conversion wrote over it)
    if (mine.empty()) {
        // (a conversion from before the record: the file named for the map's scenario, as its header names it,
        // written in the half hour before its latest Xbox map, and no other map's recorded since)
        char name[33] = {};
        std::ifstream m(in, std::ios::binary);
        if (!m.seekg(0x20) || !m.read(name, 32)) return {};
        if (!name[0]) return {};
        for (const char *c = name; *c; c++)
            if ((unsigned char)*c < 0x20 || strchr("\\/:*?\"<>|", *c)) return {};
        mine = appdata_dir(CSIDL_LOCAL_APPDATA) / L"levels" / (W(name) + L".lsh");
        if (last_input.count(lower(mine.wstring()))) return {};
        const fs::path out_dir = latest_output_folder(in);
        fs::file_time_type newest{};
        for (auto &e : fs::directory_iterator(out_dir, ec))
            if (lower(e.path().extension().wstring()) == L".map") newest = std::max(newest, e.last_write_time(ec));
        const auto made = fs::last_write_time(mine, ec);
        if (ec || newest == fs::file_time_type{} || made > newest || newest - made > std::chrono::minutes(30)) return {};
    }
    if (!fs::is_regular_file(mine, ec)) return {};
    if (fs::last_write_time(mine, ec) < fs::last_write_time(in, ec)) return {};   // (the map changed since)
    return mine;
}

// The maps converted for the Xbox before: the app's record of them (from this version on), then the maps whose map
// card (Halo Universal XBE map folders) or report names an Xbox output, found among the maps in your Custom Edition
// and MCC maps folders and the folders you converted from.
static std::vector<batchui::Item> find_earlier_conversions() {
    std::vector<batchui::Item> found;
    std::set<std::wstring> outs;
    std::error_code ec;
    auto add_item = [&](const fs::path &in, const fs::path &out) {
        if (in.empty() || out.empty() || !fs::exists(in, ec) || !fs::exists(out.parent_path(), ec)) return;
        if (lower(in.wstring()) == lower(out.wstring())) return;
        if (!outs.insert(lower(out.wstring())).second) return;
        found.push_back({in.wstring(), out.wstring(), true, L""});
    };
    std::set<std::wstring> dirs;   // where inputs are looked for
    {
        std::lock_guard<std::mutex> g(g_history_lock);
        std::ifstream f(history_file(), std::ios::binary);
        std::vector<std::pair<fs::path, fs::path>> h;
        std::string l;
        while (std::getline(f, l)) {
            if (!l.empty() && l.back() == '\r') l.pop_back();
            size_t t = l.find('\t');
            if (t != std::string::npos) h.push_back({fs::path(W(l.substr(0, t))), fs::path(W(l.substr(t + 1)))});
        }
        for (auto it = h.rbegin(); it != h.rend(); ++it) {   // (the newest conversion to an output wins)
            add_item(it->first, it->second);
            dirs.insert(it->first.parent_path().wstring());
        }
    }
    Config cfg = make_config();
    if (!cfg.ce_dir.empty()) dirs.insert((cfg.ce_dir / "maps").wstring());
    if (!cfg.mcc_maps_dir.empty()) {
        dirs.insert(cfg.mcc_maps_dir.wstring());
        dirs.insert((cfg.mcc_maps_dir / "custom_edition").wstring());
        dirs.insert(cfg.mcc_maps_dir.parent_path().wstring());
    }
    fs::path last(get_text(ID_IN));
    if (!last.empty()) dirs.insert(last.parent_path().wstring());
    std::map<std::wstring, fs::path> by_card, by_stem;   // card folder name / lower-case file stem -> input map
    for (auto &d : dirs)
        for (auto &e : fs::directory_iterator(fs::path(d), ec)) {
            if (!e.is_regular_file(ec) || lower(e.path().extension().wstring()) != L".map") continue;
            Game g = detect_game(e.path());
            if (g != Game::CE && g != Game::MCC) continue;   // (Xbox maps aren't converted to the Xbox)
            by_card[mapcard::card_dir(cards_root(), e.path()).filename().wstring()] = e.path();
            by_stem.emplace(lower(e.path().stem().wstring()), e.path());
        }
    // Map cards: one per input map (its folder named for the input's path), with the output it was written beside.
    for (auto &e : fs::directory_iterator(cards_root(), ec)) {
        auto it = by_card.find(e.path().filename().wstring());
        if (it == by_card.end()) continue;
        mapcard::Card c = mapcard::load_card(e.path(), "");
        if (!c.output.empty()) add_item(it->second, fs::u8path(c.output));
    }
    // Reports: "<map> - Xbox.txt", with "Output: <path>" (an input with the output's name).
    for (auto &e : fs::directory_iterator(appdata_dir(CSIDL_LOCAL_APPDATA) / L"reports", ec)) {
        std::wstring n = e.path().filename().wstring();
        if (n.size() < 11 || n.compare(n.size() - 11, 11, L" - Xbox.txt") != 0) continue;
        std::ifstream f(e.path(), std::ios::binary);
        std::string l;
        while (std::getline(f, l)) {
            if (l.rfind("Output: ", 0) != 0) continue;
            if (!l.empty() && l.back() == '\r') l.pop_back();
            fs::path out = fs::u8path(l.substr(8));
            auto it = by_stem.find(lower(out.stem().wstring()));
            if (it != by_stem.end()) add_item(it->second, out);
            break;
        }
    }
    std::sort(found.begin(), found.end(), [](const batchui::Item &a, const batchui::Item &b) {
        return lower(fs::path(a.in).filename().wstring()) < lower(fs::path(b.in).filename().wstring());
    });
    return found;
}

static std::atomic<bool> g_batch_stop{false};

static void open_batch() {
    if (g_busy) return;
    save_settings();
    batchui::Hooks h;
    h.find = find_earlier_conversions;
    h.working_set = [] { return read_working_set(); };
    h.stage = [](HWND owner, const std::vector<batchui::Item> &items, const std::vector<std::wstring> &packs) {
        return stage_for_xbox(owner, items, packs);
    };
    h.current = [](batchui::Item &it) {
        fs::path in(get_text(ID_IN)), out(get_text(ID_OUT));
        if (in.empty() || out.empty() || !fs::exists(in) || combo_game(ID_TO) != Game::Xbox) return false;
        it = {in.wstring(), out.wstring(), true, L""};
        return true;
    };
    h.game_of = [](const std::wstring &in) {
        Game g = detect_game(fs::path(in));
        return g == Game::Unknown ? std::wstring(L"?") : W(game_name(g));
    };
    // (the map's kind, from its header: Custom Edition's and MCC's keep it at 0x60)
    h.kind_of = [](const std::wstring &in) {
        std::ifstream f(fs::path(in), std::ios::binary);
        char hd[0x64] = {};
        if (!f.read(hd, sizeof hd) || std::memcmp(hd, "daeh", 4) != 0) return std::wstring();
        const uint16_t t = (uint16_t)((unsigned char)hd[0x60] | (unsigned char)hd[0x61] << 8);
        return std::wstring(t == 0 ? L"Campaign" : t == 1 ? L"Multiplayer" : t == 2 ? L"UI" : L"");
    };
    h.stop = [] { g_batch_stop = true; };
    // (each map's card: the one last written beside its Xbox map, else its own; every card read once, again after an edit)
    auto by_out = std::make_shared<std::map<std::string, fs::path>>(mapcard::cards_by_output(cards_root()));
    auto dir_of = [by_out](const batchui::Item &it) {
        // (its own card first, as the batch converts it: another map's card can name the same folder)
        const fs::path own = mapcard::card_dir(cards_root(), fs::path(it.in));
        std::error_code ec;
        if (fs::exists(own / "card.txt", ec)) return own;
        auto c = by_out->find(mapcard::output_key(fs::path(it.out)));
        return c != by_out->end() ? c->second : own;
    };
    auto name_of = [](const batchui::Item &it) { return N(lower(fs::path(it.in).stem().wstring())); };
    // (the batch's packs: an MCC Workshop item with two or more Halo 1 maps; or maps whose cards name the same folder,
    // which the batch builds as one campaign)
    h.packs = [dir_of, name_of](const std::vector<batchui::Item> &items) {
        std::vector<std::wstring> out(items.size());
        std::map<std::wstring, std::set<std::wstring>> by_folder;   // card folder -> the maps naming it
        std::vector<std::wstring> folder(items.size());
        for (size_t i = 0; i < items.size(); i++) {
            const fs::path in(items[i].in);
            if (!items[i].pack.empty()) { out[i] = items[i].pack; continue; }   // (a pack you put it in)
            const fs::path root = mapcard::mcc_mod_root(in);
            if (!root.empty()) {
                const MccItem m = mcc_item(root);
                if (m.maps >= 2)
                    out[i] = W(mapcard::sanitize_folder(m.title.empty() ? N(root.filename().wstring()) : N(m.title)));
                continue;
            }
            std::error_code ec;
            const fs::path d = dir_of(items[i]);
            if (!fs::exists(d / "card.txt", ec)) continue;
            const mapcard::Card c = mapcard::load_card(d, name_of(items[i]));
            if (c.folder.empty()) continue;
            folder[i] = lower(W(c.folder));
            by_folder[folder[i]].insert(lower(in.filename().wstring()));
        }
        for (size_t i = 0; i < items.size(); i++)
            if (out[i].empty() && !folder[i].empty() && by_folder[folder[i]].size() >= 2) {
                const mapcard::Card c = mapcard::load_card(dir_of(items[i]), name_of(items[i]));
                out[i] = W(c.folder);
            }
        // (a campaign the Campaign tab names: its levels together, when two or more of them are here; a campaign of one
        // level is no pack, and one you put a map in stays its pack)
        const auto campaigns = load_campaigns();
        const CampaignPicks defaults = campaign_defaults();
        std::vector<std::wstring> camp(items.size());
        std::map<std::wstring, int> camp_n;
        for (size_t i = 0; i < items.size(); i++) {
            if (!items[i].pack.empty()) continue;
            const CampaignPicks p = campaign_picks_for(fs::path(items[i].in), defaults, campaigns);
            if (!p.name.empty()) camp_n[lower(camp[i] = p.name)]++;
        }
        for (size_t i = 0; i < items.size(); i++)
            if (!camp[i].empty() && camp_n[lower(camp[i])] >= 2) out[i] = camp[i];
        return out;
    };
    h.card_of = [dir_of, name_of](const batchui::Item &it) -> std::wstring {
        fs::path d = dir_of(it);
        std::error_code ec;
        if (!fs::exists(d / "card.txt", ec)) return L"";
        mapcard::Card c = mapcard::load_card(d, name_of(it));
        std::wstring s;   // (what you made: a conversion's own player counts, game types and genres don't count)
        if (!c.name.empty() && lower(W(c.name)) != lower(fs::path(it.in).stem().wstring())) s = W(c.name) + L": ";
        const size_t named = s.size();
        if (!c.image.empty()) s += L"Picture";
        if (!c.desc.empty()) s += std::wstring(s.size() == named ? L"" : L", ") + L"Description";
        if (!c.edited.empty()) s += std::wstring(s.size() == named ? L"" : L", ") + L"Details";
        return s;
    };
    h.use = [](const batchui::Item &it) {
        set_text(ID_IN, it.in);
        g_last_in.clear();   // (taken as a newly picked map, even the same one)
        on_input_chosen();
        // In the Xbox folder's layout: where the batch puts it now (its card's folder name, its pack), not the place
        // the list last had for it, which can be stale ("Crash Site\TrainingDay" for Training Day); else where it was
        // saved, as picked with "Save as".
        const fs::path planned = planned_xbox_out(fs::path(it.in), it.pack, fs::path(it.out));
        set_text(ID_OUT, planned.empty() ? it.out : planned.wstring());
        g_out_manual = true;
        sync_conv_name_from_out();
        update_conv_hint();
        save_settings();
    };
    // A pack you name in the list: its folder in Copy to Xbox maps is its name, so it has to fit one.
    h.pack_problem = [](const std::wstring &name) -> std::wstring {
        if (name.size() > kPackChars)
            return L"Keep it to " + std::to_wstring(kPackChars) + L" characters (the Xbox's map list fits a pack's name, a slash and a map's in " +
                   std::to_wstring(kMapListChars) + L").";
        if (W(mapcard::sanitize_folder(N(name))) != name) return L"The Xbox drive can't store some of these characters.";
        const PackLayout l = pack_layout();
        if (lower(name) == lower(l.xbox) || lower(name) == lower(l.crossplay)) return L"That's the folder for maps on their own.";
        if (lower(name) == L"library") return L"That's the folder Halo 1 Unlimited's map library keeps its single maps in.";
        for (auto *st : mappack::kStockSlots)
            if (lower(name) == W(st)) return L"That's a stock map's name.";
        return L"";
    };
    // "Store <pack>'s shared file again": every map in the pack's folder, as it is (one drawing on an earlier file of
    // the pack's, or another pack's, is read through it), what they share stored once in a new file.
    h.train_bots = [](HWND owner, const std::vector<batchui::Item> &items) {
        std::vector<std::wstring> maps;
        std::wstring missing;
        for (auto &it : items) {
            std::error_code ec;
            if (fs::is_regular_file(it.out, ec)) maps.push_back(it.out);
            else missing += (missing.empty() ? L"" : L", ") + fs::path(it.out).stem().wstring();
        }
        if (maps.empty()) {
            MessageBoxW(owner, L"None of these has been converted yet: convert it first, then train its bots.", L"Train bots", MB_OK | MB_ICONINFORMATION);
            return;
        }
        if (!missing.empty())
            MessageBoxW(owner, (L"Not converted yet, so left out: " + missing).c_str(), L"Train bots", MB_OK | MB_ICONINFORMATION);
        trainbots::open(owner, maps);
    };
    h.reshare = [](const std::wstring &pack) -> bool {
        const PackLayout l = pack_layout();
        if (l.root.empty()) {
            MessageBoxW(g_wnd, L"Pick the batch's \"Save to\" folder first: a pack's folder is in its Copy to Xbox maps.", L"Halo Map Porter", MB_ICONINFORMATION);
            return false;
        }
        const fs::path folder = l.maps() / pack_folder_for(pack);
        std::vector<fs::path> maps;
        std::error_code ec;
        for (auto &d : fs::directory_iterator(folder, ec)) {
            if (!d.is_directory(ec)) continue;
            for (auto &f : fs::directory_iterator(d.path(), ec))
                if (f.is_regular_file(ec) && lower(f.path().extension().wstring()) == L".map") maps.push_back(f.path());
        }
        std::sort(maps.begin(), maps.end());
        if (maps.size() < 2) {
            MessageBoxW(g_wnd, (folder.wstring() + L" has " + (maps.empty() ? L"no maps" : L"one map") +
                                L" converted yet: a pack's shared file is what two or more of its maps use.").c_str(),
                        L"Halo Map Porter", MB_ICONINFORMATION);
            return false;
        }
        Config cfg = make_config();
        apply_xbox_options(cfg);
        const bool stock = checked(ID_X_STOCK_SHARED);
        std::thread([pack, folder, maps, cfg, stock] {
            post_log("");
            post_log("==== " + N(pack) + ": storing what its " + std::to_string(maps.size()) + " maps share once again, in " +
                     N(folder.wstring()) + " (none converted)");
            const fs::path cache = cfg.cache_dir / "shared";
            sharedfile::Result r = sharedfile::make(folder, N(shared_name_for(pack)), maps, stock ? cfg.xbox_maps_dir : fs::path(), cache, cache, post_log);
            post_log(r.ok ? r.report : "Not stored once (the maps are as they were): " + r.error);
            batchui::done(r.ok ? L"Stored " + pack + L"'s shared file again, for its " + std::to_wstring(maps.size()) + L" maps" +
                                     (r.pack_file.empty() ? L"" : L": " + W(r.pack_file)) + L" (the log has the sizes)."
                               : L"Not stored again: " + W(r.error.substr(0, r.error.find('\n'))));
        }).detach();
        return true;
    };
    // "Store every map on its own again": each map in the Xbox and Crossplay folders, as it is (one drawing on stock.shared
    // already is read through it), drawing on stock.shared again (and on stocktags.shared, format 4, with the Xbox tab's
    // box ticked): for maps converted with the box off, or before format 4. Their sizes before and after in the log.
    h.restock = []() -> bool {
        const PackLayout l = pack_layout();
        if (l.root.empty()) {
            MessageBoxW(g_wnd, L"Pick the batch's \"Save to\" folder first: the maps on their own are in its Copy to Xbox maps.", L"Halo Map Porter", MB_ICONINFORMATION);
            return false;
        }
        if (!checked(ID_X_STOCK_SHARED)) {
            MessageBoxW(g_wnd, L"Tick the Xbox tab's \"Save maps drawing on stock.shared and stocktags.shared\" first: that's what the maps are stored again with.",
                        L"Halo Map Porter", MB_ICONINFORMATION);
            return false;
        }
        Config cfg = make_config();
        if (cfg.xbox_maps_dir.empty() || sharedfile::stock_maps_in(cfg.xbox_maps_dir).empty()) {
            MessageBoxW(g_wnd, L"The Xbox maps folder in Settings needs the 13 stock multiplayer maps and the 10 campaign levels: stock.shared and the stock tag pool are made from them.",
                        L"Halo Map Porter", MB_ICONINFORMATION);
            return false;
        }
        std::vector<fs::path> maps;
        std::error_code ec;
        for (const fs::path &dir : {l.xbox_dir(), l.cross_dir()})
            for (auto &d : fs::directory_iterator(dir, ec)) {
                if (!d.is_directory(ec)) continue;
                std::vector<fs::path> found;
                for (auto &f : fs::directory_iterator(d.path(), ec))
                    if (f.is_regular_file(ec) && lower(f.path().extension().wstring()) == L".map") found.push_back(f.path());
                std::sort(found.begin(), found.end());
                if (!found.empty()) maps.push_back(found.front());
            }
        if (maps.empty()) {
            MessageBoxW(g_wnd, (L"No maps on their own in " + l.xbox_dir().wstring() + L" or " + l.cross_dir().wstring() + L" yet.").c_str(),
                        L"Halo Map Porter", MB_ICONINFORMATION);
            return false;
        }
        if (MessageBoxW(g_wnd, (L"Store the " + std::to_wstring(maps.size()) + L" maps on their own again, as they are (none converted)?\n\n"
                                L"Each is rewritten where it is, drawing on stock.shared and stocktags.shared (format 4). The maps in packs "
                                L"aren't touched (right-click one of a pack's maps for its pack). The log has each map's size before and after.").c_str(),
                        L"Halo Map Porter", MB_OKCANCEL | MB_ICONQUESTION) != IDOK)
            return false;
        std::thread([maps, cfg] {
            const fs::path cache = cfg.cache_dir / "shared";
            uint64_t before = 0, after = 0;
            int done = 0, failed = 0;
            for (size_t i = 0; i < maps.size(); i++) {
                const fs::path &m = maps[i];
                std::error_code ec;
                const uint64_t b = fs::file_size(m, ec);
                post_log("");
                post_log("==== " + std::to_string(i + 1) + " of " + std::to_string(maps.size()) + ": " + N(m.parent_path().filename().wstring()));
                sharedfile::Result s = sharedfile::make(m.parent_path(), N(m.stem().wstring()), {m}, cfg.xbox_maps_dir, cache, cache, post_log);
                post_log(s.ok ? s.report : "Not stored again (the map is as it was): " + s.error);
                const uint64_t a = fs::file_size(m, ec);
                before += b;
                after += ec ? b : a;
                if (s.ok) done++; else failed++;
            }
            auto mb = [](uint64_t v) { wchar_t t[32]; swprintf(t, 32, L"%.1f MB", v / 1048576.0); return std::wstring(t); };
            std::wstring sum = L"Stored " + std::to_wstring(done) + L" maps on their own again: " + mb(before) + L" -> " + mb(after);
            if (before) { wchar_t t[32]; swprintf(t, 32, L" (%.0f%% smaller)", 100.0 * (1.0 - (double)after / (double)before)); sum += t; }
            if (failed) sum += L"; " + std::to_wstring(failed) + L" not (the log says why)";
            post_log("");
            post_log(N(sum));
            batchui::done(sum + L".");
        }).detach();
        return true;
    };
    h.open_card = [dir_of, name_of, by_out](HWND owner, const batchui::Item &it) {
        fs::path d = dir_of(it), out(it.out);
        std::string name = name_of(it);
        mapcard::edit_card(owner, d, name, out.filename().wstring(), L"Map card - " + fs::path(it.in).filename().wstring(),
                           [out](const mapcard::Card &) { return card_where(out, L"when this map is converted again."); });
        // (its files beside the Xbox map now, when it's there and the maps are map folders: as a conversion writes them)
        std::error_code ec;
        if (folder_mode() && fs::exists(out, ec)) refresh_card_files(d, W(name), out);
        *by_out = mapcard::cards_by_output(cards_root());
    };
    // A map added with "Browse...": where it was saved before, else beside the Convert tab's "Save as" (each map in a
    // folder of its own, named for it, when the map list is map folders).
    auto earlier = std::make_shared<std::map<std::wstring, std::wstring>>();
    auto looked = std::make_shared<bool>(false);
    h.default_out = [earlier, looked](const std::wstring &in) -> std::wstring {
        if (!*looked) {
            *looked = true;
            for (auto &it : find_earlier_conversions()) earlier->emplace(lower(it.in), it.out);
        }
        auto e = earlier->find(lower(in));
        if (e != earlier->end()) return e->second;
        fs::path save(get_text(ID_OUT));
        if (save.empty()) return L"";
        // (an MCC Workshop map: named for its title, in its item's pack when the item has more maps)
        std::wstring pack;
        fs::path rel;
        if (mcc_place(fs::path(in), mapcard::card_dir(cards_root(), fs::path(in)), pack, rel))
            return (folder_mode() ? save.parent_path().parent_path() / rel : save.parent_path() / rel.filename()).wstring();
        std::wstring stem = fs::path(in).stem().wstring();
        if (folder_mode()) return (save.parent_path().parent_path() / stem / (lower(stem) + L".map")).wstring();
        return (save.parent_path() / (lower(stem) + L".map")).wstring();
    };
    // (about one map per two processor cores, at most 4, unless changed)
    unsigned cores = std::max(1u, std::thread::hardware_concurrency());
    h.at_once = std::clamp(_wtoi(ini_get(L"batch_at_once", std::to_wstring(std::clamp(cores / 2, 1u, 4u)).c_str()).c_str()), 1, batchui::kMaxAtOnce);
    h.at_once_changed = [](int n) { ini_set(L"batch_at_once", std::to_wstring(n)); };
    {
        const PackLayout l = pack_layout();
        h.root = get_text(ID_B_XBOX_OUT);
        h.crossplay = l.crossplay;
        h.crossplay_ce = l.ce;
        h.crossplay_mcc = l.mcc;
        h.xbox = l.xbox;
    }
    // (the Build tab's Xbox folder is the batch's "Save to")
    h.layout_changed = [](const std::wstring &root, const std::wstring &cross, const std::wstring &ce, const std::wstring &mcc,
                          const std::wstring &xbox) {
        set_text(ID_B_XBOX_OUT, root);
        ini_set(L"layout_crossplay", cross.empty() ? L"Crossplay" : cross);
        ini_set(L"layout_ce", ce.empty() ? L"Custom Edition" : ce);
        ini_set(L"layout_mcc", mcc.empty() ? L"MCC" : mcc);
        ini_set(L"layout_xbox", xbox.empty() ? L"Xbox" : xbox);
        save_settings();
    };
    h.pick_folder = [](HWND, const std::wstring &start) { return pick_folder(start); };
    // (MCC's Workshop items: steamapps\workshop\content\976730 in the Steam library MCC is in, else the folder picked
    // before or now; every Halo 1 map in them, told from Halo 2, 3 and Reach maps by its header)
    h.workshop = [](HWND, std::wstring &note) {
        std::vector<std::wstring> files;
        std::error_code ec;
        fs::path dir(ini_get(L"mcc_workshop"));
        if (dir.empty() || !fs::is_directory(dir, ec)) {
            dir.clear();
            Config cfg = make_config();
            for (fs::path p = cfg.mcc_maps_dir; !p.empty() && p != p.parent_path(); p = p.parent_path())
                if (lower(p.filename().wstring()) == L"steamapps") {
                    fs::path w = p / L"workshop" / L"content" / L"976730";
                    if (fs::is_directory(w, ec)) dir = w;
                    break;
                }
        }
        if (dir.empty()) {
            dir = fs::path(pick_folder(L""));
            if (dir.empty()) { note = L"Pick MCC's Workshop folder (steamapps\\workshop\\content\\976730) to add its maps."; return files; }
        }
        ini_set(L"mcc_workshop", dir.wstring());
        save_settings();
        int other = 0;
        std::set<std::wstring> items;
        for (auto it = fs::recursive_directory_iterator(dir, fs::directory_options::skip_permission_denied, ec);
             !ec && it != fs::recursive_directory_iterator(); it.increment(ec)) {
            if (!it->is_regular_file(ec) || lower(it->path().extension().wstring()) != L".map") continue;
            const Game g = detect_game(it->path());
            if (g == Game::CE || g == Game::MCC) {
                files.push_back(it->path().wstring());
                fs::path rel = fs::relative(it->path(), dir, ec);
                items.insert(rel.empty() ? L"" : rel.begin()->wstring());
                ec.clear();
                continue;
            }
            const std::wstring n = lower(it->path().filename().wstring());
            if (n != L"bitmaps.map" && n != L"sounds.map" && n != L"loc.map" && g != Game::Xbox) other++;
        }
        // (each item's maps together, in the order of their titles: the item's .json names "1.map" Albatross)
        std::vector<std::pair<std::wstring, std::wstring>> keyed;
        for (auto &f : files) {
            const fs::path in(f);
            std::wstring pack;
            fs::path rel;
            std::wstring key = lower(in.wstring());
            if (mcc_place(in, mapcard::card_dir(cards_root(), in), pack, rel))
                key = lower(mapcard::mcc_mod_root(in).wstring()) + L"\x01" + lower(rel.wstring());
            keyed.push_back({key, f});
        }
        std::sort(keyed.begin(), keyed.end());
        files.clear();
        for (auto &k : keyed) files.push_back(k.second);
        if (files.empty()) {
            note = L"No Halo 1 maps in " + dir.wstring() + (other ? L" (" + std::to_wstring(other) + L" other games' maps)." : L".");
            return files;
        }
        note = L" (" + std::to_wstring(items.size()) + L" items" +
               (other ? L"; " + std::to_wstring(other) + L" Halo 2, 3 and Reach maps left out" : std::wstring()) + L")";
        return files;
    };
    // (the report on every map converted so far, written beside its records and opened in the browser)
    h.stats = [](HWND owner) {
        Config cfg = make_config();
        int maps = 0;
        std::string html = stats::report_html(cfg.cache_dir / "stats", 10, maps);
        if (maps == 0) {
            MessageBoxW(owner, L"No maps recorded yet: every Custom Edition or MCC map converted from now on is counted.",
                        L"Map stats", MB_ICONINFORMATION);
            return;
        }
        const fs::path page = cfg.cache_dir / "stats" / "Map stats.html";
        std::ofstream(page, std::ios::binary | std::ios::trunc) << html;
        ShellExecuteW(owner, L"open", page.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    };
    // "Showcase & bots only": each ticked map's showcase.txt and bots.txt made from the map it was converted from and
    // written beside its Xbox map (write_extras), one after another; the Xbox maps aren't built or touched.
    h.extras = [](const std::vector<batchui::Item> &items, const std::vector<int> &which) {
        struct One { int index; fs::path in, out; Game from; Config cfg; };
        auto ones = std::make_shared<std::vector<One>>();
        Config base = make_config();
        apply_xbox_options(base);
        for (int i : which) {
            const auto &it = items[(size_t)i];
            One o{i, fs::path(it.in), fs::path(it.out), detect_game(fs::path(it.in)), base};
            apply_map_picks(o.cfg, o.in);
            apply_shader_picks(o.cfg, o.in);
            o.cfg.work_tag = "x";
            ones->push_back(std::move(o));
        }
        g_batch_stop = false;
        set_busy(true);
        SetWindowTextW(g_log, L"");
        append_log(L"Batch: writing the showcase flythrough and bot file beside " + std::to_wstring(ones->size()) +
                   L" Xbox maps (the maps themselves aren't built again or changed).");
        std::thread([ones] {
            int wrote = 0, failed = 0;
            for (auto &o : *ones) {
                if (g_batch_stop) break;
                batchui::progress(o.index, L"Making its showcase and bots...");
                post_log("");
                post_log("==== " + N(o.in.filename().wstring()) + ": showcase and bots for " + N(o.out.wstring()));
                std::string report, error;
                bool ok = false;
                std::error_code ec;
                if (!fs::exists(o.in, ec)) error = "The map it was converted from isn't there any more: " + N(o.in.wstring());
                else {
                    try {
                        ok = write_extras(o.cfg, o.in, o.from, o.out, report, error, post_log);
                    } catch (const std::exception &e) {
                        error = std::string("The app hit an error: ") + e.what();
                    }
                }
                post_log(ok ? "Wrote " + report : "Not written: " + error);
                if (ok) wrote++; else failed++;
                batchui::progress(o.index, ok ? W("Showcase & bots: " + report) : W("Showcase & bots failed: " + error));
            }
            std::wstring sum = L"Showcase & bots written beside " + std::to_wstring(wrote) + L" maps" +
                               (failed ? L", " + std::to_wstring(failed) + L" failed" : L"") + (g_batch_stop ? L" (stopped)" : L"") + L".";
            batchui::done(sum);
            Result r;
            r.ok = wrote > 0;
            if (!r.ok) r.error = "No showcase or bot file was written (the log says why).";
            finish(r, N(sum.substr(0, sum.size() - 1)), Keys{}, false, false, true);
        }).detach();
        return true;
    };
    h.start = [](const std::vector<batchui::Item> &items, const std::vector<int> &which, int at_once) {
        // Each map's options, worked out here (they read the windows' saved picks; the worker reads nothing of the
        // window): the Xbox tab's as they are, then the map's own.
        struct Job1 { int index; fs::path in, out; Game from; Config cfg; Keys keys; fs::path card_dir; std::string card_name;
                      fs::path same_as;      // (the same file as an earlier map of the batch: converted once)
                      std::wstring group;    // (a campaign: maps under one map card, each in its own folder; "" none)
                      bool campaign = false; // (the group is a campaign the Campaign tab names: all of its levels share)
                      CampaignPicks picks;   // (the Campaign tab's choices saved for it)
                      bool pieces = false; }; // (converted as pieces with them)
        auto jobs = std::make_shared<std::vector<Job1>>();
        const auto campaigns = load_campaigns();
        const CampaignPicks ca_defaults = campaign_defaults();
        const bool ca_shared = checked(ID_CA_SHARED), ca_stock = checked(ID_CA_STOCK);
        Config base = make_config();
        apply_xbox_options(base);
        // (a map still over the standard Xbox's 47 MB after every shrink: built for the big-map limit, as shrunk)
        if (base.xbox_max_mb <= 0) base.xbox_overflow_mb = 115;   // (make_config's too)
        bool share = checked(ID_SHARE), stock_shared = checked(ID_X_STOCK_SHARED);
        const PackLayout layout = pack_layout();
        std::map<std::wstring, std::wstring> folder_group;   // (a pack folder: the pack going in it, so two never share one)
        for (int i : which) {
            const auto &it = items[(size_t)i];
            Job1 j;
            j.index = i;
            j.in = fs::path(it.in);
            j.out = fs::path(it.out);
            j.from = detect_game(j.in);
            j.cfg = base;
            apply_map_picks(j.cfg, j.in);
            apply_shader_picks(j.cfg, j.in);
            apply_user_scripts(j.cfg, j.in);
            j.keys = keys_for(j.cfg, j.in, true);
            j.cfg.work_tag = "b" + std::to_string(i);   // (its own work folders: maps converted at once)
            // A map folder (Halo Universal XBE): its card, written again beside the map (its next version when it changed).
            if (folder_mode()) {
                // (its own card, the one made for this map, first: another map's card can name the same folder)
                const fs::path own = mapcard::card_dir(cards_root(), j.in);
                std::error_code ce;
                j.card_dir = fs::exists(own / "card.txt", ce) ? own : mapcard::find_card_by_output(cards_root(), j.out);
                if (j.card_dir.empty()) j.card_dir = own;
                j.card_name = N(lower(j.in.stem().wstring()));
                // (started from a downloaded maps catalog near the map and its screenshot, when you haven't filled it in)
                std::string what;
                if (mapcard::import_catalog_card(j.card_dir, j.in, j.card_name, what))
                    post_log("[" + N(j.in.stem().wstring()) + "] " + what);
            }
            // An MCC Workshop map: its card from the item's .json, named for its title, and an item with more maps a
            // pack of its own (Job1::group: what they share stored once, in the pack's file).
            std::wstring pack;
            fs::path rel;
            const bool mcc = mcc_place(j.in, j.card_dir.empty() ? mapcard::card_dir(cards_root(), j.in) : j.card_dir, pack, rel);
            if (mcc && !pack.empty()) j.group = pack;
            if (!it.pack.empty()) j.group = it.pack;   // (a pack you named in the list)
            // A campaign the Campaign tab names (its levels' folder's, or the one picked): its levels share one file; and a
            // level with its choices saved there converted as its pieces.
            // A level you put in a pack goes in that pack and shares its file, not its campaign's.
            j.picks = campaign_picks_for(j.in, ca_defaults, campaigns);
            if (!j.picks.name.empty() && it.pack.empty()) { j.group = j.picks.name; j.campaign = true; }
            j.pieces = j.picks.saved && (j.picks.open || j.picks.close || j.picks.parts > 1);
            if (j.pieces) j.cfg.xbox_perfect = false;   // (its pieces stay together, in the Xbox pack folder)
            // (a campaign level isn't a Perfect Conversion unless the Config says so: Config::xbox_perfect_campaign)
            if (j.cfg.xbox_perfect && !j.cfg.xbox_perfect_campaign && map_is_campaign(j.in)) j.cfg.xbox_perfect = false;
            // Built into the Xbox pack folder, in a folder of the card's name (else the map's), and put where it
            // belongs once it's done (place_conversion).
            // A pack's maps (a campaign's levels, an MCC item's maps) in a folder of its own: Copy to Xbox maps\<pack>\<map>\.
            if (!layout.root.empty()) {
                std::wstring folder = j.in.stem().wstring();
                fs::path file = lower(j.in.stem().wstring()) + L".map";
                if (mcc) {
                    folder = rel.parent_path().filename().wstring();
                    file = rel.filename();
                } else if (!j.card_dir.empty()) {
                    if (auto c = mapcard::load_card(j.card_dir, j.card_name); !c.folder.empty()) folder = W(c.folder);
                }
                const std::wstring pack = j.campaign ? pack_folder_for(j.group) : !j.group.empty() ? pack_folder_for(j.group) : std::wstring();
                if (!pack.empty()) {
                    auto fg = folder_group.emplace(lower(pack), j.group).first;
                    if (fg->second != j.group && !j.campaign) j.group = fg->second;
                }
                if (pack.empty()) {
                    j.out = layout.xbox_dir() / fit_name(folder, loose_folder_chars(layout)) / file;
                } else {
                    j.out = layout.maps() / pack / fit_name(folder, kMapListChars - 1 - pack.size() - (j.campaign || j.pieces ? kPieceChars : 0)) / file;
                }
            }
            jobs->push_back(std::move(j));
        }
        // Two maps going to the same folder (the same name from two folders, or a campaign's chapters under one map
        // card): the same file twice is converted once; different maps each get their own folder ("Crap", "Crap
        // (crap)"), or the one finished first would be moved away (or written over) while the other is still made.
        {
            auto same_bytes = [](const fs::path &a, const fs::path &b) {
                std::error_code e1, e2;
                if (fs::file_size(a, e1) != fs::file_size(b, e2) || e1 || e2) return false;
                std::ifstream fa(a, std::ios::binary), fb(b, std::ios::binary);
                std::vector<char> x(1 << 20), y(1 << 20);
                while (fa && fb) {
                    fa.read(x.data(), (std::streamsize)x.size());
                    fb.read(y.data(), (std::streamsize)y.size());
                    if (fa.gcount() != fb.gcount() || memcmp(x.data(), y.data(), (size_t)fa.gcount()) != 0) return false;
                }
                return true;
            };
            std::map<std::wstring, size_t> first_at;
            for (size_t a = 0; a < jobs->size(); a++) {
                Job1 &j = (*jobs)[a];
                const std::wstring key = lower(j.out.parent_path().wstring());
                auto it = first_at.find(key);
                if (it == first_at.end()) { first_at[key] = a; continue; }
                if (same_bytes((*jobs)[it->second].in, j.in)) { j.same_as = (*jobs)[it->second].in; continue; }
                // (a campaign when they came from one map card: its chapters share a pack file at the end; not maps
                // already in a pack, an MCC item's or yours)
                if (!j.card_dir.empty() && j.card_dir == (*jobs)[it->second].card_dir && j.group.empty() && (*jobs)[it->second].group.empty())
                    j.group = (*jobs)[it->second].group = (*jobs)[it->second].out.parent_path().filename().wstring();
                // (named for the map: a campaign's chapters share one map card's name, "Wintersmith Campain (wintersmith4)")
                const fs::path above = j.out.parent_path().parent_path();
                const size_t most = layout.root.empty() ? 64
                                    : same_path(above, layout.xbox_dir()) ? loose_folder_chars(layout)
                                    : kMapListChars - 1 - above.filename().wstring().size() - (j.campaign ? kPieceChars : 0);
                for (int n = 2;; n++) {
                    const std::wstring tail = L" " + std::to_wstring(n);
                    fs::path dir = above / (fit_name(j.out.parent_path().filename().wstring(), most > tail.size() ? most - tail.size() : 1) + tail);
                    if (first_at.count(lower(dir.wstring()))) continue;
                    first_at[lower(dir.wstring())] = a;
                    j.out = dir / j.out.filename();
                    break;
                }
            }
        }
        // (each map's card written beside it, once its folder is settled: the card says where its map went)
        if (folder_mode())
            for (auto &j : *jobs) {
                std::wstring note;
                if (!j.card_dir.empty() && !write_card(j.card_dir, W(j.card_name), j.out, note)) j.card_dir.clear();
            }
        const bool keep_logs = checked(ID_S_KEEP_FAILED);
        // A campaign's chapters (Job1::group): what two or more of them use stored once, in the pack's file
        // (<campaign>-<version>.shared) in the folder above theirs, once the last of them is done; with stock.shared
        // under it, so on when the Xbox tab draws maps on stock.shared.
        // A pack or a campaign keeps the maps that converted when one fails, and they share what they have in common
        // with the maps already in its folder (one converted later joins them: a campaign's levels converted before
        // too). A campaign is linked only when all of it is (a level in gameplay parts can't be, so then none of it is
        // built to be).
        struct Group { int left = 0; std::vector<fs::path> maps, pc_copies; bool finished = false, campaign = false, failed = false,
                       unlinked = false; std::vector<std::string> bad, not_linked; std::set<std::wstring> inputs; };
        auto groups = std::make_shared<std::map<std::wstring, Group>>();
        for (auto &j : *jobs)
            if (!j.group.empty() && j.same_as.empty()) {
                (*groups)[j.group].left++;
                (*groups)[j.group].campaign = (*groups)[j.group].campaign || j.campaign;
                (*groups)[j.group].inputs.insert(lower(j.in.wstring()));
            }
        {
            std::set<std::wstring> in_parts;
            for (auto &j : *jobs)
                if (j.campaign && j.pieces && j.picks.parts > 1) in_parts.insert(j.group);
            for (auto &j : *jobs)
                if (j.campaign && in_parts.count(j.group) && j.cfg.xbox_perfect) {
                    j.cfg.xbox_perfect = false;
                    post_log("[" + N(j.in.stem().wstring()) + "] Not a Perfect Conversion: a level of its campaign (" + N(j.group) +
                             ") is in gameplay parts, so none of the campaign can be linked.");
                }
        }
        g_batch_stop = false;
        set_busy(true);
        SetWindowTextW(g_log, L"");
        at_once = std::clamp(at_once, 1, (int)std::max<size_t>(1, jobs->size()));
        append_log(L"Batch: converting " + std::to_wstring(jobs->size()) + L" maps for the Xbox" +
                   (base.xbox_perfect ? L" (Perfect Conversion)" : L"") +
                   (at_once > 1 ? L", " + std::to_wstring(at_once) + L" at once (each line starts with its map)" : L"") + L".");
        const fs::path cache = base.cache_dir;
        std::thread([jobs, share, stock_shared, at_once, layout, keep_logs, cache, groups, ca_shared, ca_stock, ca_defaults] {
            std::mutex group_lock;
            auto group_done = [&](Job1 &j, const Result &r, const Log &log) {   // (the last chapter: the campaign's file)
                if (j.group.empty()) return;
                const bool ok = r.ok;
                std::vector<fs::path> maps, pc_copies;
                bool unlink = false;
                std::string bad, not_linked;
                {
                    std::lock_guard<std::mutex> g(group_lock);
                    Group &gr = (*groups)[j.group];
                    if (ok)
                        for (auto &m : j.pieces ? level_and_pieces(j.out, j.picks) : std::vector<fs::path>{j.out}) gr.maps.push_back(m);
                    if (!ok) gr.bad.push_back(N(j.in.stem().wstring()));   // (its folders: place_conversion)
                    if (ok && !r.link.empty()) {
                        const std::string mcc_prefix = "mcc_maps\\";
                        fs::path ce = layout.ce_dir() / j.in.filename();
                        if (r.linked_pc_name.rfind(mcc_prefix, 0) == 0) {
                            ce = layout.mcc_dir() / W(r.linked_pc_name.substr(mcc_prefix.size()));
                            ce += r.linked_ce.extension();
                        }
                        gr.pc_copies.push_back(ce);
                    } else if (ok) {
                        gr.not_linked.push_back(N(j.in.stem().wstring()));
                    }
                    if (--gr.left > 0 || gr.finished) return;
                    gr.finished = true;
                    maps = gr.maps;
                    pc_copies = gr.pc_copies;
                    for (auto &b : gr.bad) bad += (bad.empty() ? "" : ", ") + b;
                    for (auto &b : gr.not_linked) not_linked += (not_linked.empty() ? "" : ", ") + b;
                    unlink = gr.unlinked = gr.campaign && !gr.pc_copies.empty() && !gr.not_linked.empty();
                }
                std::error_code ec;
                if (!bad.empty())
                    log("[pack] " + N(j.group) + ": " + bad + " didn't convert; the " + (j.campaign ? "campaign's" : "pack's") +
                        " other maps are kept (convert " + (gr_bad_one(bad) ? "it" : "them") + " again and " +
                        (gr_bad_one(bad) ? "it joins" : "they join") + " the shared file).");
                if (unlink) {   // (a campaign some of whose levels didn't link: none of it is, a campaign is played whole)
                    for (auto &m : maps)
                        for (auto &e : fs::directory_iterator(m.parent_path(), ec))
                            if (lower(e.path().extension().wstring()) == L".h1ulink") fs::remove(e.path(), ec);
                    for (auto &c : pc_copies) fs::remove(c, ec);
                    log("[pack] " + N(j.group) + ": " + not_linked + " didn't link, so none of the campaign is linked (it's played whole).");
                }
                if (j.campaign) {   // (with the campaign's levels converted before, and their pieces)
                    if (!ca_shared) return;
                    std::set<std::wstring> have;
                    for (auto &m : maps) have.insert(lower(m.wstring()));
                    for (auto &m : campaign_maps(j.group, ca_defaults))
                        if (have.insert(lower(m.wstring())).second) maps.push_back(m);
                    store_campaign_shared(j.group, maps, ca_stock || stock_shared ? j.cfg.xbox_maps_dir : fs::path(),
                                          j.cfg.cache_dir / "shared", log);
                    return;
                }
                if (stock_shared && !maps.empty()) finish_pack(j.cfg, shared_name_for(j.group), maps, log);
            };
            clear_batch_work(cache);   // (earlier batches' work folders: none in use; here, as it can take a while)
            std::atomic<int> ok{0}, linked{0}, failed{0}, done{0};
            std::mutex report_lock;   // (the batch report: a row for each map, written when the batch is over)
            std::vector<std::array<std::string, 5>> report;
            std::atomic<size_t> next{0};
            std::mutex last_lock;   // (the map finished last: the one the Xbox tab's windows build from)
            Result last;
            Keys last_keys;
            std::string last_what;
            struct Kept { std::string tag; std::wstring map; bool failed = false; } kept;   // (the latest's work, kept)
            auto worker = [&] {
            for (size_t k; !g_batch_stop && (k = next++) < jobs->size();) {
                auto &j = (*jobs)[k];
                if (!j.same_as.empty()) {   // (the same file as an earlier one: converted there)
                    post_log("[" + N(j.in.stem().wstring()) + "] Skipped: the same map (the same file) as " + N(j.same_as.wstring()) +
                             ", converted once.");
                    batchui::progress(j.index, L"Skipped: the same map as another in the batch");
                    done++;
                    continue;
                }
                batchui::progress(j.index, L"Converting...");
                // (several at once: each line says which map it's about)
                std::string tag = at_once > 1 ? "[" + N(j.in.stem().wstring()) + "] " : "";
                Log log = [tag](const std::string &l) { post_log(l.empty() || tag.empty() ? l : tag + l); };
                post_log("");
                log("==== " + N(j.in.filename().wstring()) + " -> " + N(j.out.wstring()));
                Result r;
                std::error_code ex;
                fs::file_time_type started = fs::file_time_type::clock::now();   // (what it writes is newer: a failure keeps only what's older)
                // (one an earlier batch found protected goes back where it was, to be tried again: from 1.201 the common
                // kind converts, and one that's still protected goes back into "Map Protected (Fail)")
                if (!fs::exists(j.in, ex) && fs::exists(j.in.parent_path() / L"Map Protected (Fail)" / j.in.filename(), ex)) {
                    fs::rename(j.in.parent_path() / L"Map Protected (Fail)" / j.in.filename(), j.in, ex);
                    if (!ex) log("Found protected by an earlier batch: moved back from \"Map Protected (Fail)\" to be tried again");
                }
                if (!fs::exists(j.in, ex)) {   // (gone since it was listed: a protected one an earlier batch moved, say)
                    const bool jailed = fs::exists(j.in.parent_path() / L"Map Protected (Fail)" / j.in.filename(), ex);
                    r.error = jailed ? "Found protected by an earlier batch: it's in \"Map Protected (Fail)\" beside where it was."
                                     : "The map isn't there any more: " + N(j.in.wstring());
                } else if (j.from == Game::Unknown || j.from == Game::Xbox) {
                    r.error = "Not a Custom Edition or MCC map.";
                } else {
                    std::error_code ec;
                    const bool existed = fs::exists(j.out.parent_path(), ec);
                    fs::create_directories(j.out.parent_path(), ec);
                    started = fs::file_time_type::clock::now();
                    // (a map that runs the app out of memory, or hits an error nothing else caught, fails on its own)
                    try {
                        if (j.pieces) {
                            log("As pieces (the Campaign tab's choices for it): " + std::string(j.picks.open ? "its opening cutscene, " : "") +
                                (j.picks.parts > 1 ? "the level in " + std::to_string(j.picks.parts) + " parts" : std::string("the level")) +
                                (j.picks.close ? ", its closing cutscene" : ""));
                            std::string bad;
                            r = convert_level_pieces(j.cfg, j.in, j.from, j.out, j.picks, share,
                                                     mapcard::load_card(j.card_dir, j.card_name).name, j.card_dir, j.card_name, bad);
                            if (!bad.empty()) {
                                r.ok = false;
                                r.error = "Pieces that didn't build:\n" + bad + (r.error.empty() ? "" : "the level: " + r.error);
                            }
                        } else {
                            r = convert_map(j.cfg, j.in, j.from, Game::Xbox, j.out, share, log, nullptr);
                            // A campaign level over the Xbox's tag memory as one map: converted again in gameplay parts
                            // (as the Campaign tab's "Estimate parts" plans them, then its parts built; the plan's
                            // kept for it). Not a Perfect Conversion's: a level in parts isn't the PC map any more.
                            if (!r.ok && !j.cfg.xbox_perfect && !g_batch_stop && map_is_campaign(j.in) &&
                                r.error.find("needs more memory than") != std::string::npos) {
                                log("");
                                log("Over the Xbox's tag memory as one map: converting it in gameplay parts instead (planned as the "
                                    "Campaign tab's \"Estimate parts\" plans them)");
                                CampaignPicks p = j.picks;
                                p.open = p.close = false;
                                p.parts = 2;   // (more than one: the plan says how many)
                                p.part_of.clear();
                                std::string bad;
                                Result pr = convert_level_pieces(j.cfg, j.in, j.from, j.out, p, share,
                                                                 mapcard::load_card(j.card_dir, j.card_name).name, j.card_dir, j.card_name, bad);
                                if (bad.empty() && pr.ok) r = pr;
                                else r.error += "\nIn gameplay parts it doesn't either: " + (bad.empty() ? pr.error : bad);
                            }
                        }
                    } catch (const std::bad_alloc &) {
                        r = Result();
                        r.error = "The app ran out of memory converting it (with " + std::to_string(at_once) +
                                  " maps at once: try it on its own, or fewer at once).";
                    } catch (const std::exception &e) {
                        r = Result();
                        r.error = std::string("The app hit an error converting it: ") + e.what();
                    }
                    if (layout.root.empty()) drop_folder_if_protected(r, j.out.parent_path(), existed);
                    mark_in_catalog(j.in, r, log);
                }
                done++;
                std::string where;
                std::wstring st, size = L"\x01";
                if (r.ok) {
                    // (its size as the Xbox's limit counts it: uncompressed, from invader-info)
                    std::smatch sm;
                    static const std::regex unc(R"(Uncompressed size:\s+([\d.]+))");
                    if (std::regex_search(r.info, sm, unc)) size = W(sm[1].str()) + L" MB";
                    ok++;
                    if (!j.card_dir.empty())
                        if (std::string t = card_traits(j.cfg, j.card_dir, j.card_name, j.out, j.out.parent_path()); !t.empty()) log(t);
                    if (stock_shared) draw_on_stock(j.cfg, j.out, log);
                    j.out = place_conversion(layout, j.in, j.out, r, where, log);
                    clear_previous_output(layout, j.in, j.out, !r.link.empty(), log);
                    remember_conversion(j.in, j.out);
                    remember_level(j.in, r.shaders);
                    if (!r.link.empty()) { linked++; st = L"Done, linked"; }
                    else if (j.cfg.xbox_perfect && !r.pair_check.empty()) st = L"Done, not linked: see its pair check";
                    else if (!j.cfg.xbox_perfect && map_is_campaign(j.in)) st = L"Done (a campaign level: not linked)";
                    else if (!j.cfg.xbox_perfect) st = L"Done, not linked: Perfect Conversion is off";
                    else st = L"Done, not linked";
                    for (auto &c : r.changes)
                        if (c.rfind("[size]", 0) == 0) st += L" (big-map limit: over 47 MB)";
                    log("Done: " + N(j.out.wstring()) + (r.link.empty() ? "" : " (linked: " + N(r.link.wstring()) + ")"));
                } else {
                    failed++;
                    // (the line that says what went wrong, and the tag: the first line is often only "Build failed")
                    std::string e = r.error.substr(0, r.error.find('\n')), tag;
                    std::istringstream es(r.error);
                    for (std::string l; std::getline(es, l);) {
                        if (l.rfind("Error: ", 0) == 0) e = l.substr(7);
                        else if (l.rfind("Tag: ", 0) == 0) tag = l.substr(5);
                        else if (l.rfind("FATAL ERROR: ", 0) == 0 && e.rfind("Build failed", 0) == 0) e = l.substr(13);
                    }
                    st = L"Failed: " + W(e) + (tag.empty() ? L"" : L" (" + W(tag) + L")");
                    log("FAILED: " + r.error);
                    place_conversion(layout, j.in, j.out, r, where, log, started);
                    if (where == "Map Protected (Fail)") st = L"Protected: moved to Map Protected (Fail)";
                }
                batchui::progress(j.index, st, r.ok ? size : std::wstring(), r.ok ? j.out.wstring() : std::wstring(L"\x01"));
                group_done(j, r, log);
                {
                    std::lock_guard<std::mutex> g(report_lock);
                    report.push_back({N(j.in.stem().wstring()), N(j.in.wstring()),
                                      r.ok ? (r.link.empty() ? "Converted" : "Converted, linked") : where == "Map Protected (Fail)" ? "Protected" : "Failed",
                                      r.ok ? N(j.out.wstring()) : where, r.ok ? std::string() : N(st)});
                }
                std::lock_guard<std::mutex> g(last_lock);
                last = r;
                last_keys = j.keys;
                last_what = "Batch: " + N(j.in.filename().wstring());
                // (this map's work kept, as the latest; the one kept before it taken away)
                if (!kept.tag.empty()) tidy_work(j.cfg.cache_dir, kept.tag, kept.map, kept.failed, keep_logs);
                kept = {j.cfg.work_tag, j.in.stem().wstring(), !r.ok};
            }
            };
            std::vector<std::thread> more;
            for (int t = 1; t < at_once; t++) more.emplace_back(worker);
            worker();
            for (auto &t : more) t.join();
            if (kept.failed) tidy_work(jobs->front().cfg.cache_dir, kept.tag, kept.map, true, keep_logs);   // (a failure's isn't built from)
            // (a campaign some of whose chapters the batch was stopped before: the ones it made)
            for (auto &[name, gr] : *groups) {
                if (gr.finished || gr.maps.empty()) continue;
                gr.finished = true;
                if (gr.campaign && ca_shared) {
                    std::vector<fs::path> maps = gr.maps;
                    std::set<std::wstring> have;
                    for (auto &m : maps) have.insert(lower(m.wstring()));
                    for (auto &m : campaign_maps(name, ca_defaults))
                        if (have.insert(lower(m.wstring())).second) maps.push_back(m);
                    const Config &c0 = jobs->front().cfg;
                    store_campaign_shared(name, maps, ca_stock || stock_shared ? c0.xbox_maps_dir : fs::path(), c0.cache_dir / "shared", post_log);
                } else if (!gr.campaign && stock_shared && !gr.maps.empty()) {
                    finish_pack(jobs->front().cfg, shared_name_for(name), gr.maps, post_log);
                }
            }
            // (a pack that failed: each of its maps failed with it, in the list and the report; a campaign not linked whole)
            for (auto &j : *jobs) {
                if (j.group.empty() || !groups->count(j.group)) continue;
                const Group &gr = (*groups)[j.group];
                if (!gr.failed && !gr.unlinked) continue;
                std::string why;
                for (auto &b : gr.failed ? gr.bad : gr.not_linked) why += (why.empty() ? "" : ", ") + b;
                const std::string st = gr.failed ? "Failed: the pack " + N(j.group) + " failed (" + why + " didn't convert)"
                                                 : "Converted, not linked: the campaign isn't linked whole (" + why + " didn't link)";
                bool was_ok = false;
                for (auto &row : report)
                    if (lower(W(row[1])) == lower(j.in.wstring()) && row[2].rfind("Converted", 0) == 0) {
                        was_ok = true;
                        if (row[2] == "Converted, linked") linked--;
                        if (gr.failed) { row[2] = "Failed"; row[3] = N(j.group); ok--; failed++; }
                        else row[2] = "Converted";
                        row[4] = st;
                    }
                if (was_ok) batchui::progress(j.index, W(st), gr.failed ? std::wstring() : L"\x01", L"\x01");
            }
            std::wstring sum = std::to_wstring(ok) + L" converted" + (linked ? L" (" + std::to_wstring(linked) + L" linked)" : L"") +
                               (failed ? L", " + std::to_wstring(failed) + L" failed" : L"") +
                               (done < (int)jobs->size() ? L", stopped before " + std::to_wstring(jobs->size() - done) + L" more" : L"") + L".";
            batchui::done(sum);
            // (every pack of an MCC mod's maps gets its menu order, packs made before this version too: write_pack_order)
            if (!layout.root.empty()) {
                std::error_code ec;
                for (auto &de : fs::directory_iterator(layout.maps(), ec))
                    if (de.is_directory(ec)) write_pack_order(de.path());
            }
            // The batch report: each map's result, where it went and why it failed (beside the pack folders).
            if (!layout.root.empty() && !report.empty()) {
                auto q = [](std::string v) {
                    std::string o = "\"";
                    for (char c : v) o += c == '"' ? std::string("\"\"") : std::string(1, c);
                    return o + "\"";
                };
                std::sort(report.begin(), report.end());
                std::ofstream f(layout.root / "Batch report.csv", std::ios::binary | std::ios::trunc);
                f << "\xEF\xBB\xBFMap,Input,Result,Where,Reason\r\n";
                for (auto &row : report) f << q(row[0]) << ',' << q(row[1]) << ',' << q(row[2]) << ',' << q(row[3]) << ',' << q(row[4]) << "\r\n";
                if (f) post_log("Batch report: " + N((layout.root / "Batch report.csv").wstring()));
            }
            // (the last map's conversion is the one the Xbox tab's windows and "Convert" can build from now)
            if (done > 0) {
                last.changes.clear();
                finish(last, last_what + " (batch: " + N(sum) + ")", last_keys);
            } else {
                Result none;
                none.error = "Stopped before any map was converted.";
                finish(none, "Batch");
            }
        }).detach();
        return true;
    };
    batchui::open(g_wnd, appdata_dir(CSIDL_LOCAL_APPDATA) / L"batch.txt", h);
}

// The Convert tab's "Unpack": the map's tags extracted (or the ones extracted before reused) and prepared for the Xbox
// with the options as they are, without building it, then measured from those tags for the Xbox tab's windows (the
// weapons & vehicles window's measurement when no picks are applied; the Level window's). The windows open on them,
// and Convert builds from them while the map and every option they were prepared with stay the same.
static void start_unpack() {
    fs::path in(get_text(ID_IN)), out(get_text(ID_OUT));
    Game from = combo_game(ID_FROM);
    if (!fs::exists(in)) { MessageBoxW(g_wnd, L"Pick a map to convert first.", L"Halo Map Porter", MB_ICONINFORMATION); return; }
    if (combo_game(ID_TO) != Game::Xbox || card_only()) {
        MessageBoxW(g_wnd, card_only() ? L"This map is already an Xbox map: there's nothing to unpack (it's used as it is)."
                                       : L"Unpack prepares a map for the Xbox: set \"To game\" to Xbox first.",
                    L"Halo Map Porter", MB_ICONINFORMATION);
        return;
    }
    if (out.empty()) { MessageBoxW(g_wnd, L"Choose where to save the converted map first.", L"Halo Map Porter", MB_ICONINFORMATION); return; }
    if (fs::exists(out) && fs::equivalent(in, out)) {
        MessageBoxW(g_wnd, L"The output would overwrite the input map. Pick a different output file.", L"Halo Map Porter", MB_ICONWARNING);
        return;
    }
    save_settings();
    g_last_was_build = false;
    set_xbox_for(0);
    Config cfg = make_config();
    apply_xbox_options(cfg);
    apply_map_picks(cfg, in);
    apply_shader_picks(cfg, in);
    apply_user_scripts(cfg, in);
    cfg.xbox_prepare_only = true;
    bool share = checked(ID_SHARE);
    Keys keys = keys_for(cfg, in, true);
    std::string ckey = contents_key(cfg, in), lkey = shaders_key(cfg, in);
    set_busy(true);
    SetWindowTextW(g_log, L"");
    append_log(L"Unpacking " + in.filename().wstring() + L": its tags prepared for the Xbox with the options as they are, "
               L"for the Xbox tab's windows and Convert (nothing built yet)");
    std::thread([=] {
        Result r = convert_map(cfg, in, from, Game::Xbox, out, share, post_log);
        if (r.ok) shadersui::remember(lkey, r.shaders);
        // The weapons & vehicles window's measurement, from the same tags (it measures the map without your picks: with
        // some, it measures when it opens).
        if (r.ok && !r.update.empty() && cfg.xbox_replace.empty()) {
            auto m = std::make_shared<ContentAnalysis>();
            if (measure_prepared(cfg, r.update, *m, post_log)) contentsui::remember(ckey, m);
            else post_log("  (not measured for the weapons & vehicles window: " + m->error + " It measures when it opens.)");
        }
        finish(r, "Unpacked " + in.filename().u8string(), keys, false, true);
    }).detach();
}

static void start_build() {
    fs::path scen(get_text(ID_SCEN));
    if (!fs::exists(scen)) { MessageBoxW(g_wnd, L"Pick your .scenario tag first.", L"Halo Map Porter", MB_ICONINFORMATION); return; }
    std::vector<std::pair<Game, fs::path>> targets;
    if (checked(ID_B_MCC)) targets.push_back({Game::MCC, fs::path(get_text(ID_B_MCC_OUT))});
    if (checked(ID_B_CE)) targets.push_back({Game::CE, fs::path(get_text(ID_B_CE_OUT))});
    if (checked(ID_B_XBOX)) targets.push_back({Game::Xbox, fs::path(get_text(ID_B_XBOX_OUT))});
    if (targets.empty()) { MessageBoxW(g_wnd, L"Tick at least one game to build for.", L"Halo Map Porter", MB_ICONINFORMATION); return; }
    for (auto &t : targets)
        if (t.second.empty() || !fs::is_directory(t.second)) {
            MessageBoxW(g_wnd, (L"Choose an existing output folder for " + W(game_name(t.first)) + L".").c_str(),
                        L"Halo Map Porter", MB_ICONINFORMATION);
            return;
        }
    save_settings();
    g_last_was_build = true;
    if (checked(ID_B_XBOX)) set_xbox_for(1);
    Config cfg = make_config();
    apply_xbox_options(cfg);
    apply_map_picks(cfg, scen);   // used by the Xbox build only
    apply_shader_picks(cfg, scen);
    apply_user_scripts(cfg, scen);
    bool share = checked(ID_B_SHARE);
    std::wstring xbox_name = chosen_map(ID_B_XBOX_NAME); // empty = the scenario's own name
    std::wstring xbox_note, xbox_folder;
    if (checked(ID_B_XBOX) && folder_mode()) {
        mapcard::Card card = build_card();
        if (!check_card_folder(card)) return;
        xbox_name.clear();
        xbox_folder = W(card.folder);
        fs::path out = fs::path(get_text(ID_B_XBOX_OUT)) / xbox_folder / (build_map_name() + L".map");
        if (!write_card(build_card_dir(), build_map_name(), out, xbox_note)) return;
    } else if (checked(ID_B_XBOX) && xbox_name.empty() && find_map(scen.stem().wstring()) < 0)
        xbox_note = L"Note: \"" + lower(scen.stem().wstring()) + L"\" isn't in the " + map_list_name() +
                    L" map list, so the Xbox won't show it in place of a map. To replace one, pick it next to the "
                    L"Xbox folder.";
    set_busy(true);
    SetWindowTextW(g_log, L"");
    if (!xbox_note.empty()) append_log(xbox_note);
    std::string key = contents_key(cfg, scen), lkey = shaders_key(cfg, scen);
    Keys pkey = keys_for(cfg, scen, false);
    fs::path card_dir = xbox_folder.empty() ? fs::path() : build_card_dir();
    std::string card_name = N(build_map_name());
    std::thread([=] {
        Result last;
        std::string summary;
        bool all_ok = true;
        fs::path xbox_update;
        for (auto &t : targets) {
            post_log(std::string("=== ") + game_name(t.first) + " ===");
            std::wstring name = scen.stem().wstring();
            if (t.first == Game::Xbox && !xbox_name.empty()) name = xbox_name;
            fs::path out = t.second / (name + L".map");
            if (t.first == Game::Xbox && !xbox_folder.empty()) out = t.second / xbox_folder / (lower(name) + L".map");
            auto m = t.first == Game::Xbox ? std::make_shared<ContentAnalysis>() : nullptr;
            Result r = build_from_tags(cfg, scen, t.first, out, share, post_log, m.get());
            keep_measurement(r, key, m);
            if (t.first == Game::Xbox) xbox_update = r.update;
            if (t.first == Game::Xbox) shadersui::remember(lkey, r.shaders);
            if (r.ok && t.first == Game::Xbox && !card_dir.empty())
                if (std::string tr = card_traits(cfg, card_dir, card_name, out, out.parent_path()); !tr.empty()) post_log(tr);
            if (r.ok)
                post_log("OK: " + u8(out) + "  (" + std::to_string(r.changes.size()) + " fixes, " +
                         std::to_string(r.warnings.size()) + " warnings)");
            else
                post_log(std::string("FAILED: ") + game_name(t.first) + " failed:\n" + r.error);
            all_ok = all_ok && r.ok;
            if (r.ok || last.output.empty()) last = r;
            if (!r.ok) last.error = r.error;
        }
        last.ok = all_ok;
        last.update = xbox_update;
        finish(last, all_ok ? "Build finished" : "Build", pkey);
    }).detach();
}

// ---------------------------------------------------------------- Invader download
static std::string read_file(const fs::path &p) {
    std::ifstream f(p, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

static void start_download() {
    set_busy(true);
    SetWindowTextW(g_log, L"");
    fs::path dest = appdata_dir(CSIDL_LOCAL_APPDATA) / L"invader";
    std::thread([dest] {
        auto fail = [](const std::string &why) {
            Result r;
            r.error = why + "\nYou can download it yourself from https://github.com/SnowyMouse/invader/releases, "
                            "unzip it, and point the Invader folder setting at it.";
            finish(r, "Invader download");
        };
        post_log("Looking up the latest Invader release on GitHub...");
        fs::path tmp = appdata_dir(CSIDL_LOCAL_APPDATA) / L"release.json";
        if (URLDownloadToFileW(nullptr, L"https://api.github.com/repos/SnowyMouse/invader/releases/latest", tmp.c_str(), 0, nullptr) != S_OK)
            return fail("Couldn't reach GitHub.");
        std::string json = read_file(tmp);
        std::regex url_re("\"browser_download_url\"\\s*:\\s*\"([^\"]+\\.zip)\"");
        std::string best;
        int best_score = -1;
        for (std::sregex_iterator it(json.begin(), json.end(), url_re), end; it != end; ++it) {
            std::string u = (*it)[1], l = u;
            for (auto &c : l) c = (char)tolower(c);
            int score = (l.find("win") != std::string::npos) * 4 + (l.find("64") != std::string::npos) * 2 +
                        (l.find("x86_64") != std::string::npos || l.find("amd64") != std::string::npos);
            if (l.find("source") != std::string::npos || l.find("src") != std::string::npos) score -= 10;
            if (score > best_score) { best = u; best_score = score; }
        }
        if (best.empty()) return fail("The latest release has no Windows download.");
        post_log("Downloading " + best);
        fs::path zip = appdata_dir(CSIDL_LOCAL_APPDATA) / L"invader.zip";
        if (URLDownloadToFileW(nullptr, W(best).c_str(), zip.c_str(), 0, nullptr) != S_OK)
            return fail("Download failed.");
        std::error_code ec;
        fs::remove_all(dest, ec);
        fs::create_directories(dest, ec);
        post_log("Unpacking...");
        std::string out;
        wchar_t sys[MAX_PATH];
        GetSystemDirectoryW(sys, MAX_PATH);
        run_process({N(fs::path(sys) / L"tar.exe"), "-xf", u8(zip), "-C", u8(dest)}, out);
        fs::remove(zip, ec);
        for (auto &e : fs::recursive_directory_iterator(dest, ec)) {
            if (e.path().filename() == L"invader-build.exe") {
                Result r;
                r.ok = true;
                r.output = e.path().parent_path();
                PostMessageW(g_wnd, WM_APP_LOG, 1, (LPARAM) new std::wstring(r.output.wstring()));
                finish(r, "Invader installed");
                return;
            }
        }
        fail("Unpacked the download but couldn't find invader-build.exe in it.");
    }).detach();
}

// ---------------------------------------------------------------- window
// ---------------------------------------------------------------- map packs
// A mod pack's maps + its ui.map -> maps\<Pack>\<Map>\ folders for the Halo Universal XBE (see mappack.hpp).
static mappack::Pack g_pack;
static bool g_pack_loaded = false, g_pk_filling = false, g_pk_folders_edited = false;
static int g_pk_sel = -1;
static std::wstring g_pk_last_in;
static mapcard::Image g_logo;
static bool g_logo_menu = false;            // g_logo came from the pack's main menu
static std::wstring g_pk_logo_for;          // the pack the logo was last picked (or suggested) for
static std::string g_series;
static const std::wstring kFromMenu = L"ui.map: ";   // the logo box holds "ui.map: <bitmap>" for a menu logo
static const int kLogoSizes[] = {24, 32, 48, 64};
static HWND pk_list() { return GetDlgItem(g_wnd, ID_PK_LIST); }
static std::string pk_name() { return N(get_text(ID_PK_NAME)); }
static std::wstring crlf(const std::string &s) {
    std::wstring w = W(s), o;
    for (wchar_t c : w) { if (c == L'\n') o += L"\r\n"; else o += c; }
    return o;
}
static std::string no_cr(const std::wstring &w) {
    std::string s = N(w), o;
    for (char c : s) if (c != '\r') o += c;
    return o;
}

static void pk_update_series() {
    int k = sel(ID_PK_SIZE), c = sel(ID_PK_CORNER);
    g_series = g_logo.w > 0 ? mappack::series_bin(mappack::fit_logo(g_logo, kLogoSizes[k < 0 ? 1 : k], g_logo_menu), (mappack::Corner)(c < 0 ? 0 : c), 4)
                            : "";
    InvalidateRect(GetDlgItem(g_wnd, ID_PK_PIC), nullptr, FALSE);
}
static void pk_hint() {
    std::wstring t;
    if (!g_pack_loaded) t = L"Pick a mod pack: its folder, or the maps folder with its ui.map.";
    else {
        std::string why = mappack::pack_name_problem(pk_name(), g_pack);
        int n = 0;
        for (auto &e : g_pack.maps) n += e.include;
        t = !why.empty() ? W("Pack name: " + why)
                         : L"Writes maps\\" + get_text(ID_PK_NAME) + L"\\<folder>\\ for " + std::to_wstring(n) + (n == 1 ? L" map" : L" maps");
    }
    set_text(ID_PK_HINT, t);
}
static void pk_set_row(int i) {
    auto &e = g_pack.maps[i];
    std::string note = e.slot.empty() ? e.note : e.note.empty() ? "was " + e.slot : e.note + " (was " + e.slot + ")";
    std::wstring f = W(e.include ? e.folder : std::string()), n = W(e.name), t = W(note);
    ListView_SetItemText(pk_list(), i, 0, (LPWSTR)f.c_str());
    ListView_SetItemText(pk_list(), i, 1, (LPWSTR)n.c_str());
    ListView_SetItemText(pk_list(), i, 2, (LPWSTR)t.c_str());
}
static void pk_select(int i) {
    bool ok = i >= 0 && i < (int)g_pack.maps.size();
    g_pk_sel = ok ? i : -1;
    g_pk_filling = true;
    set_text(ID_PK_MNAME, ok ? W(g_pack.maps[i].name) : L"");
    set_text(ID_PK_DESC, ok ? crlf(g_pack.maps[i].desc) : L"");
    g_pk_filling = false;
    EnableWindow(GetDlgItem(g_wnd, ID_PK_MNAME), ok);
    EnableWindow(GetDlgItem(g_wnd, ID_PK_DESC), ok);
    InvalidateRect(GetDlgItem(g_wnd, ID_PK_PIC), nullptr, FALSE);
}
static void pk_fill() {
    HWND lv = pk_list();
    g_pk_filling = true;
    ListView_DeleteAllItems(lv);
    for (size_t i = 0; i < g_pack.maps.size(); i++) {
        LVITEMW it{};
        it.mask = LVIF_TEXT;
        it.iItem = (int)i;
        it.pszText = (LPWSTR)L"";
        ListView_InsertItem(lv, &it);
        ListView_SetCheckState(lv, (int)i, g_pack.maps[i].include);
        pk_set_row((int)i);
    }
    g_pk_filling = false;
    if (!g_pack.maps.empty()) ListView_SetItemState(lv, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    pk_select(g_pack.maps.empty() ? -1 : 0);
    pk_hint();
}
// a folder name for map i that no other included map uses
static void pk_auto_folder(int i) {
    std::string pn = pk_name();
    size_t max = mappack::KEY_MAX > pn.size() + 1 ? mappack::KEY_MAX - pn.size() - 1 : 1;
    auto &e = g_pack.maps[i];
    std::string base = mappack::clean_name(e.name, max);
    if (base.empty()) base = "Map";
    auto taken = [&](const std::string &f) {
        for (size_t k = 0; k < g_pack.maps.size(); k++)
            if ((int)k != i && g_pack.maps[k].include && _stricmp(g_pack.maps[k].folder.c_str(), f.c_str()) == 0) return true;
        return false;
    };
    std::string f = base;
    for (int n = 2; taken(f); n++) {
        std::string suffix = " " + std::to_string(n);
        f = mappack::clean_name(base, max > suffix.size() ? max - suffix.size() : 1) + suffix;
    }
    e.folder = f;
}
static bool pk_is_menu_text(const std::wstring &t) { return t.compare(0, kFromMenu.size(), kFromMenu) == 0; }
static int pk_menu_logo_index(const std::wstring &t) {   // which of this pack's menu logos the logo box names; -1 = none
    if (!pk_is_menu_text(t)) return -1;
    std::string tag = N(t.substr(kFromMenu.size()));
    for (size_t k = 0; k < g_pack.menu_logos.size(); k++)
        if (_stricmp(g_pack.menu_logos[k].tag.c_str(), tag.c_str()) == 0) return (int)k;
    return -1;
}
static void pk_load_logo(bool quiet) {
    std::wstring t = get_text(ID_PK_LOGO);
    g_logo = mapcard::Image();
    g_logo_menu = false;
    if (pk_is_menu_text(t)) {
        int k = pk_menu_logo_index(t);
        if (k >= 0) { g_logo = g_pack.menu_logos[k].image; g_logo_menu = true; }
        else if (!quiet && g_pack_loaded)
            MessageBoxW(g_wnd, (L"This pack's ui.map has no picture called " + t.substr(kFromMenu.size()) + L".").c_str(), L"Halo Map Porter", MB_ICONWARNING);
    } else {
        fs::path f(t);
        if (!f.empty() && !mapcard::load_image(f, g_logo, 1024, true) && !quiet)
            MessageBoxW(g_wnd, (L"Couldn't read " + f.filename().wstring() + L" as a picture.").c_str(), L"Halo Map Porter", MB_ICONWARNING);
    }
    pk_update_series();
}
static void pk_logo_chosen() {   // a logo (or none) was picked for the loaded pack: don't suggest over it next time
    if (!g_pack_loaded) return;
    g_pk_logo_for = get_text(ID_PK_IN);
    ini_set(L"pk_logo_for", g_pk_logo_for);
}
static void pk_use_menu_logo(int k, bool suggested) {
    const auto &m = g_pack.menu_logos[k];
    set_text(ID_PK_LOGO, kFromMenu + W(m.tag));
    pk_load_logo(true);
    size_t n = g_pack.menu_logos.size();
    std::wstring t = (suggested ? L"   Logo suggestion: " : L"Logo: ") + W(m.tag) + L", from the pack's main menu";
    if (n > 1) t += L" (" + std::to_wstring(k + 1) + L" of " + std::to_wstring(n) + L"; click \"Pack's logo\" again for the next)";
    append_log(t + L".");
    if (m.faded) append_log(L"   The menu draws it see-through, so the stamp keeps its lines solid. 48 or 64 pixels shows it best.");
    if (suggested) append_log(L"   \"No logo\" leaves the pictures as they are; Browse picks a PNG instead.");
}
// `quiet`: read on opening the tab, not asked for: the log is left as it is (a conversion's, say), and a pack that
// can't be read says so only when it's loaded on purpose.
static void pk_load(bool quiet = false) {
    fs::path in(get_text(ID_PK_IN));
    if (in.empty()) return;
    struct Quiet {
        bool was;
        explicit Quiet(bool q) : was(g_log_quiet) { g_log_quiet = g_log_quiet || q; }
        ~Quiet() { g_log_quiet = was; }
    } keep_log(quiet);
    HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    mappack::Pack p;
    std::string err;
    bool ok = mappack::read_pack(in, p, err);
    SetCursor(old);
    if (!ok) {
        g_pack = mappack::Pack();
        g_pack_loaded = false;
        pk_fill();
        pk_load_logo(true);
        append_log(W("Map pack: " + err));
        if (!quiet) MessageBoxW(g_wnd, W(err).c_str(), L"Halo Map Porter", MB_ICONWARNING);
        return;
    }
    g_pack = p;
    g_pack_loaded = true;
    g_pk_folders_edited = false;
    if (!same_path(in, fs::path(g_pk_last_in)) || get_text(ID_PK_NAME).empty()) set_text(ID_PK_NAME, W(p.suggested_name));
    g_pk_last_in = in.wstring();
    mappack::assign_folders(g_pack, pk_name());
    pk_fill();
    int n = 0;
    for (auto &e : g_pack.maps) n += e.include;
    if (!quiet) SetWindowTextW(g_log, L"");
    append_log(L"Map pack: " + W(g_pack.maps_dir.u8string()));
    for (auto &line : g_pack.info) append_log(L"   " + W(line));
    append_log(L"   " + std::to_wstring(g_pack.maps.size()) + L" maps found, " + std::to_wstring(n) +
               L" ticked. Click a map to see its picture and text; double-click a folder name to change it.");
    // suggest the logo from the pack's own main menu, unless a logo was already picked for this pack or a PNG is set
    std::wstring logo = get_text(ID_PK_LOGO);
    if (!same_path(in, fs::path(g_pk_logo_for)) && (logo.empty() || pk_is_menu_text(logo))) {
        if (!g_pack.menu_logos.empty()) pk_use_menu_logo(0, true);
        else set_text(ID_PK_LOGO, L"");
        pk_logo_chosen();
    } else if (!logo.empty() && !pk_is_menu_text(logo) && !g_pack.menu_logos.empty()) {
        append_log(L"   This pack's main menu has its own logo: click \"Pack's logo\" to stamp that instead of " + fs::path(logo).filename().wstring() + L".");
    }
    pk_load_logo(true);
}
static void pk_draw(const DRAWITEMSTRUCT *di) {
    RECT r = di->rcItem;
    HDC dc = di->hDC;
    bool has = g_pk_sel >= 0 && g_pk_sel < (int)g_pack.maps.size() && g_pack.maps[g_pk_sel].preview.size() == 16384;
    if (!has) {
        FillRect(dc, &r, dark::sysbrush(COLOR_BTNFACE));
        SetBkMode(dc, TRANSPARENT);
        SelectObject(dc, g_font);
        RECT t = r;
        InflateRect(&t, -S(8), -S(8));
        DrawTextW(dc, g_pk_sel < 0 ? L"" : L"No picture: the Xbox shows its \"unknown map\" picture", -1, &t,
                  DT_CENTER | DT_VCENTER | DT_WORDBREAK);
        return;
    }
    std::vector<uint8_t> rgba = mapcard::decode_preview(mappack::stamp_preview(g_pack.maps[g_pk_sel].preview, g_series));
    std::vector<uint8_t> bgra((size_t)mapcard::PIC_W * mapcard::PIC_H * 4);
    for (int y = 0; y < mapcard::PIC_H; y++)
        for (int x = 0; x < mapcard::PIC_W; x++) {
            const uint8_t *s = &rgba[((size_t)y * mapcard::TEX_W + x) * 4];
            uint8_t *d = &bgra[((size_t)y * mapcard::PIC_W + x) * 4];
            d[0] = s[2]; d[1] = s[1]; d[2] = s[0]; d[3] = 255;
        }
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = mapcard::PIC_W;
    bi.bmiHeader.biHeight = -mapcard::PIC_H;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    SetStretchBltMode(dc, HALFTONE);
    StretchDIBits(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, 0, 0, mapcard::PIC_W, mapcard::PIC_H, bgra.data(), &bi,
                  DIB_RGB_COLORS, SRCCOPY);
}
// A pack written (Create pack's work, and Many packs' for each pack; on a worker thread): each map's map list lines
// (gametypes, a player guess, genres) and its info.txt [Vehicles] (Halo 1 Unlimited's vehicle categories) read from it,
// the pack written into `out`, then what its maps share stored once (sharedfile.hpp) in <pack>\<pack>-<version>.shared:
// every map folder there, written now or before (one drawing on it already is read through it). `stock_dir`: where
// stock.shared is written. False: `err`.
struct PackDone {
    std::wstring needs = L"a Halo Universal XBE with map packs";
    bool used_stock = false;
    std::string shared;   // the pack's .shared file, "" none
    int maps = 0, texts = 0, extras = 0;   // (extras: maps with their showcase and bots written)
    size_t left = 0;                        // maps left at their size (they couldn't be read, or nothing was stored)
    std::string why;                        // (the first one's reason)
};
static bool pk_write(mappack::Pack &pack, const std::string &name, const fs::path &out, const std::string &series, const Config &cfg,
                     bool store_shared, bool use_stock, bool extras, const fs::path &stock_dir, PackDone &pd, std::string &err) {
    int n = 0, v = 0;
    for (auto &e : pack.maps) {
        if (!e.include) continue;
        pd.maps++;
        porter::MapTraits t;
        if (!porter::analyze_map_traits(cfg, e.map_file, t)) continue;
        mapcard::Card c;
        c.desc = e.desc;
        mapcard::apply_analysis(c, t.gametypes, t.pmin, t.pmax, t.genres);
        e.lines = mapcard::info_lines(c);
        e.vehicles.clear();
        for (auto &x : t.vehicle_categories) e.vehicles.push_back({x.tag, x.category});
        v += !e.vehicles.empty();
        n++;
    }
    if (n)
        post_log("Read each map's gametypes, spawn points and vehicles for the map list's sorts (" + std::to_string(n) + " maps; " +
                 std::to_string(v) + " with vehicles, in their info.txt's [Vehicles]).");
    pd.texts = (int)mappack::pack_texts(pack).size();
    if (!mappack::write_pack(pack, name, out, series, post_log, err)) return false;
    const fs::path root = out / W(name);
    // each map's showcase flythrough and bot file, made from the pack's own map (write_extras; the map isn't changed)
    if (extras)
        for (auto &e : pack.maps) {
            if (!e.include) continue;
            std::string report, why;
            bool ok = false;
            try {
                ok = write_extras(cfg, e.map_file, Game::Xbox, root / W(e.folder) / e.map_file.filename(), report, why, post_log);
            } catch (const std::exception &x) {
                why = std::string("the app hit an error: ") + x.what();
            }
            post_log(e.folder + ": " + (ok ? "wrote " + report : "no showcase or bots: " + why));
            pd.extras += ok;
        }
    if (!store_shared) return true;
    std::vector<fs::path> maps;
    std::error_code ec;
    for (auto &d : fs::directory_iterator(root, ec)) {
        if (!d.is_directory(ec)) continue;
        std::vector<fs::path> found;
        for (auto &f : fs::directory_iterator(d.path(), ec))
            if (f.is_regular_file(ec) && _wcsicmp(f.path().extension().c_str(), L".map") == 0) found.push_back(f.path());
        std::sort(found.begin(), found.end());
        if (!found.empty()) maps.push_back(found.front());
    }
    std::sort(maps.begin(), maps.end());
    post_log("");
    post_log("==== Storing what the pack's maps share once, in " + N(root.wstring()));
    sharedfile::Result s = sharedfile::make(root, name, maps, use_stock ? cfg.xbox_maps_dir : fs::path(), stock_dir, cfg.cache_dir / "shared", post_log);
    post_log(s.ok ? s.report : "Not stored once (the maps are as they were written): " + s.error);
    if (s.ok) { pd.needs += L" and Halo 1 Unlimited v1.102"; pd.shared = s.pack_file; pd.used_stock = s.used_stock; }
    pd.left = s.ok ? s.left.size() : (size_t)pd.maps;
    if (!s.ok) pd.why = "not stored once: " + s.error.substr(0, s.error.find('\n'));
    else if (!s.left.empty()) pd.why = s.left.front();
    return true;
}

// Map packs tab, "Many packs...": every mod pack in a folder (a few levels down), each made as Create pack makes one with
// what the tab has set (Logo size, Corner, Save into, the shared file), its maps as the pack has them (ticked as Create pack
// would list them), its own menu's logo (none when its menu has none) and its readme and credits beside them. Each
// pack's Xbox folder name is in packnames.txt in that folder: written with suggestions the first time (12 characters:
// "HMP7 - Halo Mappack v7" is HMP7) and read from then on, so one can be changed there. A pack that's another's copy (the
// same ui.map and maps) is made once. A folder already in Save into with a pack's name is replaced only when it's that
// pack's (its order.txt says so). stock.shared stays in the app's cache (Halo 1 Unlimited's installer builds it on every
// Xbox). "Mod packs report.csv" goes beside packnames.txt. Clicked again while it runs: stops after the pack it's on.
static std::atomic<bool> g_pk_many_stop{false};
static bool g_pk_many_running = false;
static void pk_many() {
    if (g_pk_many_running) {
        g_pk_many_stop = true;
        set_text(ID_PK_MANY, L"Stopping...");
        return;
    }
    if (g_busy) return;
    std::wstring src = pick_folder(ini_get(L"pk_many"));
    if (src.empty()) return;
    ini_set(L"pk_many", src);
    const fs::path from(src);
    HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    std::vector<fs::path> found = mappack::find_packs(from);
    SetCursor(old);
    if (found.empty()) {
        MessageBoxW(g_wnd, (L"No mod packs in " + src + L": a pack is a folder with ui.map in it, or in its maps folder.").c_str(),
                    L"Halo Map Porter", MB_ICONINFORMATION);
        return;
    }
    // a pack that's another's copy: the same files in its maps folder (names and sizes)
    auto ident = [](const fs::path &pack) {
        std::error_code ec;
        fs::path m = pack;
        bool ui = false;
        for (auto &e : fs::directory_iterator(pack, ec)) ui = ui || lower(e.path().filename().wstring()) == L"ui.map";
        if (!ui)
            for (auto &e : fs::directory_iterator(pack, ec))
                if (e.is_directory(ec) && lower(e.path().filename().wstring()) == L"maps") m = e.path();
        std::vector<std::wstring> v;
        for (auto &e : fs::directory_iterator(m, ec))
            if (e.is_regular_file(ec)) v.push_back(lower(e.path().filename().wstring()) + L"|" + std::to_wstring(e.file_size(ec)));
        std::sort(v.begin(), v.end());
        std::wstring o;
        for (auto &x : v) o += x + L"\n";
        return o;
    };
    auto rel = [&](const fs::path &p) { std::wstring r = p.lexically_relative(from).wstring(); return r.empty() || r == L"." ? p.filename().wstring() : r; };
    struct One { fs::path path; std::wstring rel; std::string name; };
    std::vector<One> packs;
    std::vector<std::wstring> copies;
    std::map<std::wstring, std::wstring> seen;
    for (auto &p : found) {
        std::wstring id = ident(p);
        if (auto it = seen.find(id); it != seen.end()) { copies.push_back(rel(p) + L" (the same as " + it->second + L")"); continue; }
        seen[id] = rel(p);
        packs.push_back({p, rel(p), ""});
    }
    // the names: packnames.txt ("<folder> = <name>"), the rest suggested
    const fs::path names_file = from / L"packnames.txt";
    std::map<std::wstring, std::string> named;
    {
        std::ifstream f(names_file, std::ios::binary);
        std::string l;
        while (std::getline(f, l)) {
            while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
            if (l.size() >= 3 && (unsigned char)l[0] == 0xEF) l.erase(0, 3);
            size_t eq = l.rfind(" = ");
            if (l.empty() || l[0] == '#' || eq == std::string::npos) continue;
            named[lower(W(l.substr(0, eq)))] = l.substr(eq + 3);
        }
    }
    std::vector<std::string> taken;
    for (auto &o : packs)
        if (auto it = named.find(lower(o.rel)); it != named.end()) { o.name = it->second; taken.push_back(o.name); }
    bool added = false;
    for (auto &o : packs)
        if (o.name.empty()) {
            o.name = mappack::short_pack_name(N(o.path.filename().wstring()), taken);
            taken.push_back(o.name);
            added = true;
        }
    if (added || !fs::exists(names_file)) {
        std::string t = "# Each mod pack's folder on the Xbox (12 characters at most). Halo Map Porter's \"Many packs...\" wrote this:\r\n"
                        "# change a name after the = and run it again.\r\n";
        for (auto &o : packs) t += N(o.rel) + " = " + o.name + "\r\n";
        std::ofstream(names_file, std::ios::binary | std::ios::trunc) << t;
    }
    fs::path out(get_text(ID_PK_OUT));
    if (out.empty()) {
        std::wstring f = pick_folder(L"");
        if (f.empty()) return;
        set_text(ID_PK_OUT, f);
        out = f;
    }
    // The packs an earlier run made whole (its Mod packs report.csv: "made", with maps, its folder still there) are
    // kept; the rest (failed, maps left at their size, none of its maps made) are made again.
    std::map<std::wstring, std::string> made_before;   // pack (its folder, lower case) -> its row
    {
        std::ifstream f(from / L"Mod packs report.csv", std::ios::binary);
        std::string line;
        std::getline(f, line);   // (the header)
        while (std::getline(f, line)) {
            while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
            std::vector<std::string> cells(1);
            bool q = false;
            for (size_t i = 0; i < line.size(); i++) {
                const char c = line[i];
                if (q) { if (c == '"' && i + 1 < line.size() && line[i + 1] == '"') { cells.back() += '"'; i++; } else if (c == '"') q = false; else cells.back() += c; }
                else if (c == '"') q = true;
                else if (c == ',') cells.emplace_back();
                else cells.back() += c;
            }
            if (cells.size() >= 4 && cells[2] == "made" && std::atoi(cells[3].c_str()) > 0 && fs::exists(out / W(cells[1]) / L"order.txt"))
                made_before[lower(W(cells[0]))] = line;
        }
    }
    size_t keep = 0;
    for (auto &o : packs) keep += made_before.count(lower(o.rel));
    std::wstring list;
    for (size_t i = 0; i < packs.size() && i < 45; i++) list += L"   " + W(packs[i].name) + L"   \x2190 " + packs[i].rel + L"\n";
    if (packs.size() > 45) list += L"   ... and " + std::to_wstring(packs.size() - 45) + L" more\n";
    if (!copies.empty()) list += L"\nMade once (copies): " + std::to_wstring(copies.size()) + L"\n";
    if (keep) list += L"\nMade whole before (Mod packs report.csv), kept: " + std::to_wstring(keep) + L" (delete a pack's folder to make it again)\n";
    if (MessageBoxW(g_wnd, (L"Make these " + std::to_wstring(packs.size()) + L" mod packs into " + out.wstring() + L"?\n\n" + list +
                            L"\nEach as the pack has it: its maps, menu names, descriptions and pictures, its own menu logo "
                            L"(Logo size and Corner as set here), its readme and credits beside them (\"About ...\"). The names are in " +
                            names_file.wstring() + L": change one there and click Many packs again.").c_str(),
                    L"Halo Map Porter", MB_OKCANCEL | MB_ICONQUESTION) != IDOK)
        return;
    save_settings();
    Config cfg = make_config();
    apply_xbox_options(cfg);   // (the showcase's and the bots' options)
    const bool store_shared = checked(ID_PK_SHARED), use_stock = checked(ID_PK_STOCK), extras = checked(ID_PK_EXTRAS);
    const int k = sel(ID_PK_SIZE), c = sel(ID_PK_CORNER);
    const int size = kLogoSizes[k < 0 ? 1 : k];
    const mappack::Corner corner = (mappack::Corner)(c < 0 ? 0 : c);
    set_busy(true);
    g_pk_many_running = true;
    g_pk_many_stop = false;
    set_text(ID_PK_MANY, L"Stop");
    EnableWindow(GetDlgItem(g_wnd, ID_PK_MANY), TRUE);
    SetWindowTextW(g_log, L"");
    append_log(L"Many packs: " + std::to_wstring(packs.size()) + L" mod packs from " + src + L" -> " + out.wstring());
    for (auto &x : copies) append_log(L"   Made once: " + x);
    std::thread([packs, copies, from, out, cfg, store_shared, use_stock, extras, size, corner, made_before]() mutable {
        auto csv = [](std::string v) {
            for (auto &ch : v) if (ch == '\n' || ch == '\r') ch = ' ';
            if (v.find_first_of(",\"") == std::string::npos) return v;
            std::string o = "\"";
            for (char ch : v) { if (ch == '"') o += '"'; o += ch; }
            return o + "\"";
        };
        std::string report = "Pack,Folder,Result,Maps,Left at their size,Logo,Text files,Showcase and bots,Shared file\r\n";
        int partly = 0;
        int made = 0, failed = 0;
        size_t at = 0;
        for (auto &o : packs) {
            if (g_pk_many_stop) break;
            at++;
            post_log("");
            post_log("==== Pack " + std::to_string(at) + " of " + std::to_string(packs.size()) + ": " + N(o.rel) + " -> " + o.name);
            if (auto kept = made_before.find(lower(o.rel)); kept != made_before.end()) {
                post_log("Made whole before (Mod packs report.csv): kept as it is.");
                report += kept->second + "\r\n";
                made++;
                continue;
            }
            mappack::Pack p;
            std::string err, logo = "none";
            PackDone pd;
            bool ok = mappack::read_pack(o.path, p, err);
            if (ok) for (auto &line : p.info) post_log("   " + line);
            if (ok && !(err = mappack::pack_name_problem(o.name, p)).empty()) { ok = false; err = "its name (" + o.name + " in packnames.txt): " + err; }
            const fs::path root = out / W(o.name);
            std::error_code ec;
            if (ok && fs::exists(root, ec)) {   // (replaced only when it's this pack's)
                std::ifstream f(root / L"order.txt", std::ios::binary);
                std::string t((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
                const std::string mark = "; from the mod pack: ", first = t.substr(0, t.find_first_of("\r\n"));
                const size_t m = first.find(mark), close = first.rfind(')');
                std::string was = m == std::string::npos || close == std::string::npos || close < m ? ""
                                                                                                     : first.substr(m + mark.size(), close - m - mark.size());
                if (!f || t.empty()) { ok = false; err = N(root.wstring()) + " is there already and isn't a mod pack made here: give this one another name in packnames.txt"; }
                else if (!was.empty() && lower(W(was)) != lower(p.folder.filename().wstring())) {
                    ok = false;
                    err = N(root.wstring()) + " is the mod pack " + was + "'s: give this one another name in packnames.txt";
                }
            }
            if (ok) {   // (a pack of campaign levels only, a game of its own: all of them)
                bool any = false;
                for (auto &e : p.maps) any = any || e.include;
                int n = 0;
                if (!any)
                    for (auto &e : p.maps)
                        if (e.note.rfind("a campaign map", 0) == 0) { e.include = true; n++; }
                if (n) post_log("Its maps are campaign levels (a game of its own): all " + std::to_string(n) + " of them made.");
            }
            if (ok) {
                mappack::assign_folders(p, o.name);
                std::string series;
                if (!p.menu_logos.empty()) {
                    series = mappack::series_bin(mappack::fit_logo(p.menu_logos[0].image, size, true), corner, 4);
                    logo = p.menu_logos[0].tag;
                }
                post_log(series.empty() ? "No logo: its menu has none of its own (the pictures stay as they are)."
                                        : "Logo: " + logo + ", from the pack's main menu.");
                ok = pk_write(p, o.name, out, series, cfg, store_shared, use_stock, extras, cfg.cache_dir / "shared", pd, err);
            }
            if (ok) made++; else { failed++; post_log("Not made: " + err); }
            if (ok && pd.left) partly++;
            report += csv(N(o.rel)) + "," + csv(o.name) + "," +
                      csv(!ok ? "failed: " + err : pd.left ? "made, " + std::to_string(pd.left) + " maps at their size (" + pd.why + ")" : "made") + "," +
                      std::to_string(pd.maps) + "," + std::to_string(pd.left) + "," +
                      csv(logo) + "," + std::to_string(pd.texts) + "," + (extras ? std::to_string(pd.extras) : std::string("-")) + "," +
                      csv(pd.shared) + "\r\n";
        }
        for (auto &x : copies) report += csv(N(x)) + ",,made once (a copy),,,,,,\r\n";
        std::ofstream(from / L"Mod packs report.csv", std::ios::binary | std::ios::trunc) << report;
        const bool stopped = g_pk_many_stop;
        std::wstring msg = std::wstring(failed || partly ? L"DONE, with failures: " : L"DONE: ") + std::to_wstring(made) + L" mod packs made in " +
                           out.wstring() + (failed ? L", " + std::to_wstring(failed) + L" failed" : L"") +
                           (partly ? L", " + std::to_wstring(partly) + L" with maps left at their size (the report says why)" : L"") +
                           (stopped ? L" (stopped)" : L"") +
                           L". Each pack's folder goes into the Xbox's maps folder. Mod packs report.csv in " + from.wstring() +
                           L" has each one.";
        auto *d = new Done{made > 0, msg, out.wstring(), (from / L"Mod packs report.csv").wstring()};
        PostMessageW(g_wnd, WM_APP_DONE, 0, (LPARAM)d);
    }).detach();
}
static void pk_create() {
    if (!g_pack_loaded) { MessageBoxW(g_wnd, L"Pick a mod pack first.", L"Halo Map Porter", MB_ICONINFORMATION); return; }
    std::string name = pk_name();
    if (std::string why = mappack::pack_name_problem(name, g_pack); !why.empty()) {
        MessageBoxW(g_wnd, W("Pack name: " + why).c_str(), L"Halo Map Porter", MB_ICONINFORMATION);
        return;
    }
    int n = 0;
    for (size_t i = 0; i < g_pack.maps.size(); i++) {
        n += g_pack.maps[i].include;
        if (std::string why = mappack::folder_problem(g_pack, name, i); !why.empty()) {
            MessageBoxW(g_wnd, W(g_pack.maps[i].name + ": " + why).c_str(), L"Halo Map Porter", MB_ICONINFORMATION);
            return;
        }
    }
    if (!n) { MessageBoxW(g_wnd, L"Tick at least one map.", L"Halo Map Porter", MB_ICONINFORMATION); return; }
    fs::path out(get_text(ID_PK_OUT));
    if (out.empty()) {
        std::wstring f = pick_folder(L"");
        if (f.empty()) return;
        set_text(ID_PK_OUT, f);
        out = f;
    }
    fs::path root = out / W(name);
    if (fs::exists(root) &&
        MessageBoxW(g_wnd, (root.wstring() + L" already exists. Write into it? Maps with the same folder names are replaced.").c_str(),
                    L"Halo Map Porter", MB_YESNO | MB_ICONQUESTION) != IDYES)
        return;
    save_settings();
    set_busy(true);
    SetWindowTextW(g_log, L"");
    append_log(L"Map pack " + W(name) + L" -> " + root.wstring());
    if (g_series.empty()) append_log(L"No logo: the pictures stay as they are.");
    else append_log(L"Logo: " + (g_logo_menu ? get_text(ID_PK_LOGO).substr(kFromMenu.size()) + L" from the pack's main menu" : get_text(ID_PK_LOGO)));
    mappack::Pack pack = g_pack;
    std::string series = g_series;
    Config cfg = make_config();
    apply_xbox_options(cfg);   // (the showcase's and the bots' options)
    const bool store_shared = checked(ID_PK_SHARED), use_stock = checked(ID_PK_STOCK), extras = checked(ID_PK_EXTRAS);
    std::thread([pack, name, out, series, root, cfg, store_shared, use_stock, extras]() mutable {
        std::string err;
        PackDone pd;
        // (stock.shared goes in the folder holding the pack's, the Xbox's maps folder)
        bool ok = pk_write(pack, name, out, series, cfg, store_shared, use_stock, extras, out, pd, err);
        const std::wstring left = ok && pd.left ? L"  BUT " + std::to_wstring(pd.left) + L" of its maps were left at their size: " + W(pd.why) : L"";
        auto *d = new Done{ok, ok ? (left.empty() ? L"DONE" : L"DONE, with failures") + std::wstring(L": Map pack written -> ") + root.wstring() + L"\\  (copy the " + W(name) +
                                        L" folder into the Xbox's maps folder" + (pd.used_stock ? L", and stock.shared beside it" : L"") +
                                        L"; it needs " + pd.needs + L")" + left
                                  : W("FAILED: " + err),
                           ok ? (root / L"order.txt").wstring() : L"", L""};
        PostMessageW(g_wnd, WM_APP_DONE, 0, (LPARAM)d);
    }).detach();
}
static void create_pack_page() {
    const int P = 3;
    int y = 48;
    label(P, L"Mod pack:", 26, y, 76, ID_PK_IN_LBL);
    edit(P, 104, y, 424, ID_PK_IN);
    button(P, L"Browse...", 534, y - 1, 96, ID_PK_IN_BROWSE);
    button(P, L"Many packs...", 638, y - 1, 96, ID_PK_MANY);
    y += 32;
    label(P, L"Pack name:", 26, y, 76, ID_PK_NAME_LBL);
    edit(P, 104, y, 110, ID_PK_NAME);
    label(P, L"Logo:", 226, y, 76, ID_PK_LOGO_LBL);
    edit(P, 304, y, 170, ID_PK_LOGO);
    button(P, L"Browse...", 480, y - 1, 76, ID_PK_LOGO_BROWSE);
    button(P, L"Pack's logo", 562, y - 1, 84, ID_PK_LOGO_MENU);
    button(P, L"No logo", 652, y - 1, 82, ID_PK_LOGO_NONE);
    y += 32;
    label(P, L"Logo size:", 26, y, 76, ID_PK_SIZE_LBL);
    list_combo(P, 104, y, 110, ID_PK_SIZE, {L"24 pixels", L"32 pixels", L"48 pixels", L"64 pixels"});
    label(P, L"Corner:", 226, y, 76, ID_PK_CORNER_LBL);
    list_combo(P, 304, y, 140, ID_PK_CORNER, {L"Bottom right", L"Bottom left", L"Top right", L"Top left"});
    add(P, L"STATIC", L"", SS_ENDELLIPSIS, 454, y + 3, 280, 20, ID_PK_HINT);
    y += 32;
    HWND lv = add(P, WC_LISTVIEWW, L"", WS_TABSTOP | WS_BORDER | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL | LVS_EDITLABELS,
                  26, y, 432, 246, ID_PK_LIST);
    ListView_SetExtendedListViewStyle(lv, LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    const struct { const wchar_t *t; int w; } cols[] = {{L"Folder", 140}, {L"Menu name", 120}, {L"Note", 150}};
    for (int i = 0; i < 3; i++) {
        LVCOLUMNW c{};
        c.mask = LVCF_TEXT | LVCF_WIDTH;
        c.pszText = (LPWSTR)cols[i].t;
        c.cx = S(cols[i].w);
        ListView_InsertColumn(lv, i, &c);
    }
    add(P, L"STATIC", L"", SS_OWNERDRAW, 470, y, 175, 143, ID_PK_PIC);   // 140x114, as on the Xbox (with the logo)
    HWND nm = add(P, L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, 470, y + 150, 264, 24, ID_PK_MNAME, WS_EX_CLIENTEDGE);
    SendMessageW(nm, EM_SETCUEBANNER, TRUE, (LPARAM)L"Menu name");
    add(P, L"EDIT", L"", WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN, 470, y + 178, 264, 68, ID_PK_DESC,
        WS_EX_CLIENTEDGE);
    add(P, L"STATIC", L"As the Xbox shows it, with the logo.", 0, 652, y + 2, 82, 60, ID_PK_MNAME_LBL);
    y += 254;
    label(P, L"Save into:", 26, y, 76, ID_PK_OUT_LBL);
    edit(P, 104, y, 340, ID_PK_OUT);
    button(P, L"Browse...", 450, y - 1, 76, ID_PK_OUT_BROWSE);
    button(P, L"Map list...", 532, y - 1, 114, ID_PK_MAPLIST);
    button(P, L"Create pack", 652, y - 1, 82, ID_PK_CREATE, true);
    y += 30;
    check(P, L"Store what the maps share once (<pack>.shared)", 26, y, 300, ID_PK_SHARED);
    check(P, L"And draw on stock.shared", 332, y, 172, ID_PK_STOCK);
    check(P, L"Showcase and bots for each map", 510, y, 224, ID_PK_EXTRAS);

    set_text(ID_PK_IN, ini_get(L"pk_in"));
    set_text(ID_PK_OUT, ini_get(L"pk_out"));
    set_text(ID_PK_LOGO, ini_get(L"pk_logo"));
    g_pk_logo_for = ini_get(L"pk_logo_for");
    SendDlgItemMessageW(g_wnd, ID_PK_SIZE, CB_SETCURSEL, std::clamp(_wtoi(ini_get(L"pk_size", L"1").c_str()), 0, 3), 0);
    SendDlgItemMessageW(g_wnd, ID_PK_CORNER, CB_SETCURSEL, std::clamp(_wtoi(ini_get(L"pk_corner", L"0").c_str()), 0, 3), 0);
    set_check(ID_PK_SHARED, ini_get(L"pk_shared", L"1") == L"1");
    set_check(ID_PK_STOCK, ini_get(L"pk_stock", L"1") == L"1");
    set_check(ID_PK_EXTRAS, ini_get(L"pk_extras", L"0") == L"1");
    pk_load_logo(true);
    pk_select(-1);
    pk_hint();
}
// map packs: WM_NOTIFY from the list (true = handled; *res = the result)
static bool pk_notify(NMHDR *nh, LRESULT *res) {
    if (nh->idFrom != ID_PK_LIST) return false;
    *res = 0;
    if (nh->code == LVN_ITEMCHANGED && !g_pk_filling) {
        auto *nv = (NMLISTVIEW *)nh;
        int i = nv->iItem;
        if (i < 0 || i >= (int)g_pack.maps.size()) return true;
        if ((nv->uChanged & LVIF_STATE) && ((nv->uNewState ^ nv->uOldState) & LVIS_STATEIMAGEMASK)) {
            bool on = ListView_GetCheckState(pk_list(), i) != 0;
            if (on != g_pack.maps[i].include) {
                g_pack.maps[i].include = on;
                if (on) pk_auto_folder(i);
                pk_set_row(i);
                pk_hint();
            }
        }
        if ((nv->uChanged & LVIF_STATE) && (nv->uNewState & LVIS_SELECTED) && !(nv->uOldState & LVIS_SELECTED)) pk_select(i);
        return true;
    }
    if (nh->code == LVN_BEGINLABELEDITW) {
        auto *di = (NMLVDISPINFOW *)nh;
        *res = di->item.iItem < 0 || di->item.iItem >= (int)g_pack.maps.size() || !g_pack.maps[di->item.iItem].include;
        return true;
    }
    if (nh->code == LVN_ENDLABELEDITW) {
        auto *di = (NMLVDISPINFOW *)nh;
        int i = di->item.iItem;
        if (!di->item.pszText || i < 0 || i >= (int)g_pack.maps.size()) return true;
        std::string old = g_pack.maps[i].folder;
        g_pack.maps[i].folder = mappack::clean_name(N(di->item.pszText), mappack::KEY_MAX);
        if (std::string why = mappack::folder_problem(g_pack, pk_name(), i); !why.empty()) {
            g_pack.maps[i].folder = old;
            MessageBoxW(g_wnd, W(why).c_str(), L"Halo Map Porter", MB_ICONINFORMATION);
        } else {
            g_pk_folders_edited = true;
        }
        pk_set_row(i);
        return true;
    }
    return false;
}
// map packs: WM_COMMAND (true = handled)
static bool pk_command(int id, int code) {
    switch (id) {
    case ID_PK_IN_BROWSE: {
        std::wstring f = pick_folder(get_text(ID_PK_IN));
        if (!f.empty()) { set_text(ID_PK_IN, f); pk_load(); save_settings(); }
        return true;
    }
    case ID_PK_IN:
        if (code == EN_KILLFOCUS && get_text(ID_PK_IN) != g_pk_last_in) pk_load();
        return true;
    case ID_PK_NAME:
        if (code == EN_CHANGE) pk_hint();
        if (code == EN_KILLFOCUS) {
            std::string clean = mappack::clean_name(pk_name(), 20);   // "CEX+" -> "CEX"
            if (clean != pk_name()) set_text(ID_PK_NAME, W(clean));
            if (g_pack_loaded && !g_pk_folders_edited) {             // folders fit the new name
                mappack::assign_folders(g_pack, pk_name());
                for (size_t i = 0; i < g_pack.maps.size(); i++) pk_set_row((int)i);
            }
            pk_hint();
        }
        return true;
    case ID_PK_LOGO_BROWSE: {
        std::wstring f = pick_file(get_text(ID_PK_LOGO), L"Pictures (*.png;*.bmp;*.gif;*.jpg;*.tif)\0*.png;*.bmp;*.gif;*.jpg;*.jpeg;*.tif;*.tiff\0All files\0*.*\0",
                                   false, L"png");
        if (!f.empty()) { set_text(ID_PK_LOGO, f); pk_load_logo(false); pk_logo_chosen(); save_settings(); }
        return true;
    }
    case ID_PK_LOGO:
        if (code == EN_KILLFOCUS) pk_load_logo(true);
        return true;
    case ID_PK_LOGO_MENU: {
        if (!g_pack_loaded) { MessageBoxW(g_wnd, L"Pick a mod pack first.", L"Halo Map Porter", MB_ICONINFORMATION); return true; }
        if (g_pack.menu_logos.empty()) {
            MessageBoxW(g_wnd, L"Couldn't find a logo on this pack's main menu (it may still show the HALO logo). Browse for a PNG instead.",
                        L"Halo Map Porter", MB_ICONINFORMATION);
            return true;
        }
        int k = pk_menu_logo_index(get_text(ID_PK_LOGO));
        pk_use_menu_logo(k < 0 ? 0 : (k + 1) % (int)g_pack.menu_logos.size(), false);
        pk_logo_chosen();
        save_settings();
        return true;
    }
    case ID_PK_LOGO_NONE:
        set_text(ID_PK_LOGO, L"");
        pk_load_logo(true);
        pk_logo_chosen();
        save_settings();
        return true;
    case ID_PK_SIZE: case ID_PK_CORNER:
        if (code == CBN_SELCHANGE) { pk_update_series(); save_settings(); }
        return true;
    case ID_PK_MNAME:
        if (code == EN_CHANGE && !g_pk_filling && g_pk_sel >= 0) { g_pack.maps[g_pk_sel].name = N(get_text(ID_PK_MNAME)); pk_set_row(g_pk_sel); }
        return true;
    case ID_PK_DESC:
        if (code == EN_CHANGE && !g_pk_filling && g_pk_sel >= 0) g_pack.maps[g_pk_sel].desc = no_cr(get_text(ID_PK_DESC));
        return true;
    case ID_PK_OUT_BROWSE: {
        std::wstring f = pick_folder(get_text(ID_PK_OUT));
        if (!f.empty()) { set_text(ID_PK_OUT, f); save_settings(); }
        return true;
    }
    case ID_PK_MAPLIST: {   // genres, stars, favorites and hidden maps for a whole maps folder at once
        std::wstring dir = ini_get(L"ml_dir"), stats = ini_get(L"ml_stats");
        if (dir.empty()) dir = get_text(ID_PK_OUT);
        Config cfg = make_config();
        maplist::edit_map_list(g_wnd, dir, stats, [cfg](const fs::path &map, maplist::Scan &out, std::string &err) {
            porter::MapTraits t;
            if (!porter::analyze_map_traits(cfg, map, t, &err)) return false;
            out.gametypes = t.gametypes;
            out.pmin = t.pmin;
            out.pmax = t.pmax;
            out.genres = t.genres;
            out.why = t.players_why;
            return true;
        });
        ini_set(L"ml_dir", dir);
        ini_set(L"ml_stats", stats);
        return true;
    }
    case ID_PK_CREATE:
        if (!g_busy) pk_create();
        return true;
    case ID_PK_MANY:
        pk_many();
        return true;
    }
    return false;
}

static void create_controls() {
    g_tab = CreateWindowExW(0, WC_TABCONTROLW, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, S(10), S(10), S(740), S(474),
                            g_wnd, (HMENU)ID_TAB, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(g_tab, WM_SETFONT, (WPARAM)g_font, TRUE);
    const wchar_t *tabs[] = {L"  Convert a map  ", L"  Build from my tags  ", L"  Xbox  ", L"  Map packs  ", L"  Campaign  ", L"  Settings  "};
    for (int i = 0; i < 6; i++) {
        TCITEMW ti{};
        ti.mask = TCIF_TEXT;
        ti.pszText = (LPWSTR)tabs[i];
        TabCtrl_InsertItem(g_tab, i, &ti);
    }

    // Convert page
    int y = 50;
    label(0, L"Map to convert:", 26, y, 110, ID_IN_LBL);
    edit(0, 140, y, 490, ID_IN);
    button(0, L"Browse...", 638, y - 1, 96, ID_IN_BROWSE);
    y += 36;
    label(0, L"From game:", 26, y, 110, ID_FROM_LBL);
    combo(0, 140, y, 220, ID_FROM);
    add(0, L"STATIC", L"", SS_ENDELLIPSIS, 372, y + 3, 360, 20, ID_DETECT);
    y += 36;
    label(0, L"To game:", 26, y, 110, ID_TO_LBL);
    combo(0, 140, y, 220, ID_TO);
    label(0, L"Xbox name:", 380, y, 70, ID_C_XNAME_LBL);
    {
        HWND c = add(0, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 454, y, 176, 400, ID_C_XNAME);
        SendMessageW(c, CB_SETDROPPEDWIDTH, S(230), 0);
    }
    button(0, L"Map card...", 380, y - 1, 250, ID_C_CARD);
    y += 36;
    label(0, L"Save as:", 26, y, 110, ID_OUT_LBL);
    edit(0, 140, y, 490, ID_OUT);
    button(0, L"Browse...", 638, y - 1, 96, ID_OUT_BROWSE);
    y += 34;
    check(0, L"Use Custom Edition's shared bitmaps / sounds / loc maps (much smaller map)", 140, y, 590, ID_SHARE);
    y += 28;
    add(0, L"STATIC", L"Xbox output uses the options on the Xbox tab (map list, size, Perfect Conversion; slots: Weapons && vehicles).", 0, 140, y + 3, 590, 20, ID_XSHRINK);
    y += 34;
    button(0, L"Unpack", 140, y, 140, ID_UNPACK);
    add(0, L"STATIC",
        L"Prepares the map for the Xbox without building it: the Xbox tab's windows open on it straight away, and Convert "
        L"builds from it.", 0, 292, y - 1, 440, 36, ID_UNPACK_HINT);
    y += 40;
    button(0, L"Convert", 140, y, 140, ID_CONVERT, true);
    add(0, L"STATIC", L"", 0, 292, y - 1, 440, 36, ID_CONV_HINT);
    y += 40;
    button(0, L"Batch...", 140, y, 140, ID_BATCH);
    add(0, L"STATIC", L"Converts a list of maps for the Xbox one after another, each to where you saved it before: your "
                      L"earlier ports again with the options as they are now.", 0, 292, y - 1, 440, 36, ID_BATCH_HINT);

    // Build page
    y = 50;
    label(1, L"Scenario tag:", 26, y, 110, ID_SCEN_LBL);
    edit(1, 140, y, 490, ID_SCEN);
    button(1, L"Browse...", 638, y - 1, 96, ID_SCEN_BROWSE);
    y += 40;
    check(1, L"MCC  \x2192", 26, y + 1, 110, ID_B_MCC);
    edit(1, 140, y, 490, ID_B_MCC_OUT);
    button(1, L"Folder...", 638, y - 1, 96, ID_B_MCC_BROWSE);
    y += 36;
    check(1, L"Custom Ed.  \x2192", 26, y + 1, 110, ID_B_CE);
    edit(1, 140, y, 490, ID_B_CE_OUT);
    button(1, L"Folder...", 638, y - 1, 96, ID_B_CE_BROWSE);
    y += 36;
    check(1, L"Xbox  \x2192", 26, y + 1, 110, ID_B_XBOX);
    edit(1, 140, y, 300, ID_B_XBOX_OUT);
    add(1, L"STATIC", L"named:", 0, 448, y + 3, 46, 20, ID_B_XBOX_NAME_LBL);
    {
        HWND c = add(1, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, 496, y, 134, 400, ID_B_XBOX_NAME);
        SendMessageW(c, CB_SETDROPPEDWIDTH, S(230), 0);
    }
    button(1, L"Map card...", 448, y - 1, 182, ID_B_CARD);
    button(1, L"Folder...", 638, y - 1, 96, ID_B_XBOX_BROWSE);
    y += 36;
    check(1, L"Use Custom Edition's shared bitmaps / sounds / loc maps for the CE build (much smaller map)", 140, y, 590, ID_B_SHARE);
    y += 28;
    add(1, L"STATIC", L"The Xbox build uses the options on the Xbox tab (map list, size, Perfect Conversion; slots: Weapons && vehicles).", 0, 140, y + 3, 590, 20, ID_B_XSHRINK);
    y += 34;
    button(1, L"Build", 140, y, 140, ID_BUILD, true);
    add(1, L"STATIC", L"Re-run after every change. Your tags folder is never modified.",
        0, 292, y + 5, 440, 20, ID_BUILD_HINT);
    y += 40;
    add(1, L"STATIC", L"Water at more than one height (a river between two lakes): in Sapien, put a trigger volume named "
        L"water_... (water_river) around each part that's underwater. Each build makes the clusters inside it underwater; "
        L"the log says which, and where a portal is needed for the water to stop at the volume's edge.",
        0, 140, y, 590, 52, ID_B_WATER_HINT);

    // Xbox page
    y = 44;
    label(2, L"Map:", 26, y, 60, ID_X_FOR_LBL);
    list_combo(2, 90, y - 1, 330, ID_X_FOR, {L"Convert tab", L"Build tab"});
    add(2, L"STATIC", L"The windows open on this map; the other options apply to both tabs.", 0, 432, y - 3, 196,
        34, ID_X_FOR_HINT);
    button(2, L"Scripts...", 638, y - 4, 96, ID_X_SCRIPTS);
    y += 32;
    check(2, L"Shrink textures to fit:", 26, y, 168, ID_X_SHRINK);
    list_combo(2, 196, y - 1, 194, ID_X_TARGET, {L"22 MB - Max", L"20 MB - Recommended", L"18 MB - Safe"});
    label(2, L"Size limit:", 410, y, 70, ID_X_LIMIT_LBL);
    list_combo(2, 484, y - 1, 250, ID_X_LIMIT, {L"Standard Xbox (47 MB)", L"Big maps (115 MB, modded Xbox)"});
    y += 30;
    label(2, L"Map names:", 26, y, 140, ID_X_MAPLIST_LBL);
    list_combo(2, 170, y, 220, ID_X_MAPLIST,
               {L"Standard (13 stock maps)", L"Expanded map pack (27 maps)", L"Map folders (Halo Universal XBE)"});
    add(2, L"STATIC", L"Which names the \"Xbox name\" lists offer. The map you port takes the name of the map it replaces.",
        0, 410, y, 324, 36, ID_X_MAPLIST_HINT);
    y += 34;
    check(2, L"Use the Xbox's own weapons, vehicles and player model (much smaller)", 26, y, 450, ID_X_STOCK);
    // (when the map's own content shrunk as far as it goes still isn't enough: Bungie's textures and long sounds too)
    check(2, L"Also shrink Bungie's content to fit", 490, y, 244, ID_X_SHRINK_STOCK);
    y += 27;
    label(2, L"Max texture size:", 26, y, 140, ID_X_TEX_LBL);
    list_combo(2, 170, y, 220, ID_X_TEX, {L"Stock-like budget (smoothest)", L"512 max (sharper)", L"1024", L"No limit"});
    label(2, L"Lightmaps:", 410, y, 70, ID_X_LM_LBL);
    list_combo(2, 484, y, 250, ID_X_LM, {L"Keep their size", L"Max 512", L"Max 256 (like stock maps)",
                                          L"Keep their size, compressed (DXT1)", L"Max 512, compressed (DXT1)"});
    y += 29;
    check(2, L"Perfect Conversion: linked with the PC map (Halo 1 Unlimited: PCs and Xboxes in one game)",
          26, y, 708, ID_X_PERFECT);
    y += 20;
    add(2, L"STATIC", L"Gameplay stays exactly the PC map's (Custom Edition or MCC); only what's drawn and heard gets lighter. Writes "
                      L"<map>.h1ulink beside the map when the two match, and the bots' waypoints to bots.txt.",
        0, 46, y, 688, 32, ID_X_PERFECT_HINT);
    y += 34;
    check(2, L"Keep every vehicle (Halo Universal XBE)", 26, y, 330, ID_X_ALLVEH);
    add(2, L"STATIC", L"", 0, 370, y - 2, 364, 50, ID_X_VHINT);
    y += 49;
    y += 2;
    add(2, L"STATIC", L"Weapons and vehicles: what each costs, and what to replace with what (the flamethrower and fuel rod gun "
                      L"work on the Xbox):", 0, 26, y - 2, 500, 34, ID_X_WLBL);
    button(2, L"Weapons && vehicles...", 534, y - 4, 200, ID_X_CONTENTS);
    y += 40;
    check(2, L"Make lower-detail versions (LODs) when a model has none", 26, y, 380, ID_X_MAKELOD);
    label(2, L"Heavy models:", 410, y - 2, 86, ID_X_TRIM_LBL);
    list_combo(2, 500, y - 2, 234, ID_X_TRIM,
               {L"Leave them as made", L"Trim (they look the same)", L"Trim harder (details change)",
                L"Trim, then on to Bungie's density", L"Simplify (0.05%), then on to Bungie's density",
                L"Trim hardest (thin parts change)"});
    y += 24;
    check(2, L"Also make and use LODs for Bungie's models (retail didn't)", 26, y, 380, ID_X_LODSTOCK);
    label(2, L"Animations:", 410, y - 2, 86, ID_X_ANIM_LBL);
    list_combo(2, 500, y - 2, 234, ID_X_ANIM,
               {L"Leave them as made", L"Compress (they move the same)", L"Compress harder (fast moves drift)"});
    y += 24;
    // (MCC maps' options a custom vehicle set turns on: the log names a map's, all off unless named here)
    label(2, L"Map options on:", 26, y - 2, 100, ID_X_OPTIONS_LBL);
    edit(2, 130, y - 3, 270, ID_X_OPTIONS);
    label(2, L"Trees, plants:", 410, y - 2, 86, ID_X_FOLIAGE_LBL);
    list_combo(2, 500, y - 2, 234, ID_X_FOLIAGE,
               {L"Keep every leaf card", L"25% fewer leaf cards", L"Half the leaf cards", L"75% fewer leaf cards",
                L"Bungie's most for each one's size"});
    y += 24;
    label(2, L"Portals:", 26, y - 2, 60, ID_X_PORTALS_LBL);
    list_combo(2, 90, y - 2, 322, ID_X_PORTALS,
               {L"Leave every level's as they are", L"Add them to levels made without any, so walls hide what's behind",
                L"Also divide up the rooms of levels that have them, when that draws less"});
    SendMessageW(GetDlgItem(g_wnd, ID_X_PORTALS), CB_SETDROPPEDWIDTH, S(440), 0);
    // (straight to the showcase flythrough and its QC: on any earlier measurement of the map, nothing else prepared)
    button(2, L"Showcase...", 420, y - 4, 106, ID_X_SHOWCASE);
    button(2, L"Level...", 534, y - 4, 96, ID_X_SHADERS);
    button(2, L"LODs...", 638, y - 4, 96, ID_X_LODS);
    y += 26;
    check(2, L"Add waypoints for Halo 1 Unlimited's bots where they can't find their way", 26, y, 430, ID_X_BOTS);
    // (a stereo sound plays in the player's head, wherever it was made: CMT Dissolusion's SMG fire, every one heard as
    // your own; made mono, it's heard from where it's fired)
    check(2, L"Mono weapon fire (heard where it's fired)", 466, y, 268, ID_X_MONO_FIRE);
    y += 26;
    // (and format 4, locked 2026-11-23: each map's tag data rebuilt as it loads from stocktags.shared and its pack's file;
    // Halo 1 Unlimited's installer 66 builds stocktags.shared on every Xbox, and only a build that reads format 4 loads them)
    check(2, L"Save maps drawing on stock.shared and stocktags.shared: what the stock maps and campaign have is left out of "
             L"them (needs the Xbox maps folder in Settings)", 26, y, 708, ID_X_STOCK_SHARED);

    // Map packs page
    create_pack_page();

    // Campaign page
    create_campaign_page();

    // Settings page
    y = 50;
    label(5, L"Custom Edition folder:", 26, y, 160, ID_S_CE_LBL);
    edit(5, 190, y, 440, ID_S_CE);
    button(5, L"Browse...", 638, y - 1, 96, ID_S_CE_BROWSE);
    y += 32;
    label(5, L"MCC maps folder:", 26, y, 160, ID_S_MCC_LBL);
    edit(5, 190, y, 440, ID_S_MCC);
    button(5, L"Browse...", 638, y - 1, 96, ID_S_MCC_BROWSE);
    y += 32;
    label(5, L"H1A-EK folder (optional):", 26, y, 160, ID_S_EK_LBL);
    edit(5, 190, y, 440, ID_S_EK);
    button(5, L"Browse...", 638, y - 1, 96, ID_S_EK_BROWSE);
    y += 32;
    label(5, L"Xbox tags folder:", 26, y, 160, ID_S_XT_LBL);
    edit(5, 190, y, 440, ID_S_XT);
    button(5, L"Browse...", 638, y - 1, 96, ID_S_XT_BROWSE);
    y += 32;
    label(5, L"Xbox maps (if no tags):", 26, y, 160, ID_S_XM_LBL);
    edit(5, 190, y, 440, ID_S_XM);
    button(5, L"Browse...", 638, y - 1, 96, ID_S_XM_BROWSE);
    y += 32;
    label(5, L"Invader folder:", 26, y, 160, ID_S_INV_LBL);
    edit(5, 190, y, 440, ID_S_INV);
    button(5, L"Browse...", 638, y - 1, 96, ID_S_INV_BROWSE);
    y += 34;
    button(5, L"Download Invader", 190, y, 140, ID_S_INV_DL);
    add(5, L"STATIC", L"", 0, 342, y + 5, 230, 20, ID_S_INV_STATUS);
    label(5, L"Theme:", 580, y + 4, 44, ID_S_THEME_LBL);   // (Light, Dark, as Windows is: from the next start)
    list_combo(5, 626, y, 108, ID_S_THEME, {L"Light", L"Dark", L"As Windows"});
    y += 34;
    add(5, L"STATIC",
        L"Xbox tags folder: an Xbox tagset such as haloxbox-revised (recommended). Xbox maps: your own Xbox stock "
        L"maps, used only if no Xbox tags folder is set. See README.txt for details.",
        0, 26, y, 708, 36, ID_S_HINT);
    y += 40;
    label(5, L"LOD library folder:", 26, y, 160, ID_S_LOD_LBL);
    edit(5, 190, y, 440, ID_S_LOD);
    button(5, L"Browse...", 638, y - 1, 96, ID_S_LOD_BROWSE);
    y += 30;
    add(5, L"STATIC", L"The lower-detail versions the app makes are kept here, so the same model in another map reuses them, "
        L"with your choices for models from the LODs window (choices.txt).", 0, 190, y, 544, 36, ID_S_LOD_HINT);
    check(5, L"Keep failed maps' logs", 26, y, 160, ID_S_KEEP_FAILED);
    y += 40;
    check(5, L"Write a camera tour for Halo 1 Unlimited's perf log with each Xbox build", 26, y, 420, ID_S_TOUR);
    label(5, L"Maps kept unpacked:", 452, y - 1, 124, ID_S_KEEP_LBL);   // (their extracted tags and Level window files)
    add(5, L"EDIT", L"", WS_TABSTOP | ES_NUMBER | ES_CENTER, 578, y - 1, 40, 24, ID_S_KEEP, WS_EX_CLIENTEDGE);
    button(5, L"Clear temp files", 624, y - 2, 110, ID_S_CLEAR);
    y += 28;
    button(5, L"Read perf logs...", 26, y, 150, ID_S_PERF);
    add(5, L"STATIC", L"Halo 1 Unlimited's logs: what limits a map's frame rate on the Xbox (the game, drawing or the "
        L"graphics chip), the biggest costs and what to try. Pick several to compare.",
        0, 190, y, 536, 34, ID_S_PERF_HINT);
    y += 32;
    add(5, L"STATIC", L"Speed tip: Defender scans every one of the thousands of tag files a conversion writes and reads. Exclude "
        L"%LOCALAPPDATA%\\HaloMapPorter and your output folder (Windows Security > Virus && threat protection > Exclusions).",
        0, 26, y, 708, 30, ID_S_SPEED_HINT);

    // Shared area
    g_lamp = statuslamp::create(g_wnd, S(10), S(494), S(740), S(8), ID_LAMP);
    g_log = add(-1, L"EDIT", L"", WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, 10, 504, 740, 240, ID_LOG,
                WS_EX_CLIENTEDGE);
    SendMessageW(g_log, WM_SETFONT, (WPARAM)g_mono, TRUE);
    SendMessageW(g_log, EM_SETLIMITTEXT, 0, 0);
    add(-1, L"BUTTON", L"Open output folder", BS_PUSHBUTTON, 10, 752, 150, 26, ID_OPEN_FOLDER);
    add(-1, L"BUTTON", L"Open report", BS_PUSHBUTTON, 168, 752, 120, 26, ID_OPEN_REPORT);
    add(-1, L"BUTTON", L"LODs && collision", BS_PUSHBUTTON, 296, 752, 130, 26, ID_SEE_LODS);
    ShowWindow(GetDlgItem(g_wnd, ID_OPEN_FOLDER), SW_HIDE);
    ShowWindow(GetDlgItem(g_wnd, ID_OPEN_REPORT), SW_HIDE);
    ShowWindow(GetDlgItem(g_wnd, ID_SEE_LODS), SW_HIDE);

    // Load settings
    std::wstring ce = ini_get(L"ce_dir");
    if (ce.empty())
        for (auto c : {L"D:\\Games\\HaloCustomEdition", L"C:\\Program Files (x86)\\Microsoft Games\\Halo Custom Edition"})
            if (fs::exists(fs::path(c) / L"maps" / L"bitmaps.map")) { ce = c; break; }
    set_text(ID_S_CE, ce);
    std::wstring mcc = ini_get(L"mcc_maps");
    if (mcc.empty()) {
        fs::path m = L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\Halo The Master Chief Collection\\halo1\\maps";
        if (fs::exists(m)) mcc = m.wstring();
    }
    set_text(ID_S_MCC, mcc);
    set_text(ID_S_EK, ini_get(L"ek_dir"));
    std::wstring xt = ini_get(L"xbox_tags");
    if (xt.empty())
        for (auto c : {L"D:\\SteamLibrary\\steamapps\\common\\HCEEK\\tags_xbox",
                       L"C:\\Program Files (x86)\\Steam\\steamapps\\common\\HCEEK\\tags_xbox"})
            if (fs::exists(fs::path(c) / L"globals" / L"globals.globals")) { xt = c; break; }
    set_text(ID_S_XT, xt);
    set_text(ID_S_XM, ini_get(L"xbox_maps"));
    set_text(ID_B_XBOX_OUT, ini_get(L"b_xbox_out"));
    SendDlgItemMessageW(g_wnd, ID_X_MAPLIST, CB_SETCURSEL, std::clamp(_wtoi(ini_get(L"x_maplist", L"0").c_str()), 0, 2), 0);
    SendDlgItemMessageW(g_wnd, ID_X_LIMIT, CB_SETCURSEL, ini_get(L"x_limit", L"0") == L"1" ? 1 : 0, 0);
    set_check(ID_X_STOCK, ini_get(L"x_stock", L"1") == L"1");
    set_check(ID_CA_OPEN, ini_get(L"ca_open", L"1") == L"1");
    set_check(ID_CA_CLOSE, ini_get(L"ca_close", L"1") == L"1");
    set_check(ID_CA_SHARED, ini_get(L"ca_shared", L"0") == L"1");
    set_check(ID_CA_STOCK, ini_get(L"ca_stock", L"0") == L"1");
    SendDlgItemMessageW(g_wnd, ID_CA_PARTS, CB_SETCURSEL, std::clamp(_wtoi(ini_get(L"ca_parts", L"1").c_str()), 1, kMostParts) - 1, 0);
    set_check(ID_X_ALLVEH, ini_get(L"x_allveh", L"1") == L"1");
    set_check(ID_X_LODSTOCK, ini_get(L"x_lodstock", L"0") == L"1");
    set_check(ID_X_MAKELOD, ini_get(L"x_makelod", L"1") == L"1");
    set_check(ID_X_BOTS, ini_get(L"x_bots", L"1") == L"1");
    set_check(ID_X_MONO_FIRE, ini_get(L"x_mono_fire", L"1") == L"1");
    set_check(ID_X_STOCK_SHARED, ini_get(L"x_stock_shared", L"0") == L"1");
    SendDlgItemMessageW(g_wnd, ID_X_TRIM, CB_SETCURSEL, std::clamp(_wtoi(ini_get(L"x_trim", L"1").c_str()), 0, 5), 0);
    SendDlgItemMessageW(g_wnd, ID_X_FOLIAGE, CB_SETCURSEL, std::clamp(_wtoi(ini_get(L"x_foliage", L"0").c_str()), 0, 4), 0);
    set_text(ID_X_OPTIONS, ini_get(L"x_map_options", L""));
    SendDlgItemMessageW(g_wnd, ID_X_ANIM, CB_SETCURSEL, std::clamp(_wtoi(ini_get(L"x_anim", L"1").c_str()), 0, 2), 0);
    SendDlgItemMessageW(g_wnd, ID_X_PORTALS, CB_SETCURSEL, std::clamp(_wtoi(ini_get(L"x_portals", L"1").c_str()), 0, 2), 0);
    {
        std::wstring lib = ini_get(L"lod_library");
        set_text(ID_S_LOD, lib.empty() ? (appdata_dir(CSIDL_LOCAL_APPDATA) / L"lod_library").wstring() : lib);
    }
    for (auto [id, key, mx, def] : {std::tuple<int, const wchar_t *, int, const wchar_t *>{ID_X_TEX, L"x_tex2", 3, L"0"},
                                    {ID_X_LM, L"x_lm", 4, L"2"}}) {
        int k = _wtoi(ini_get(key, def).c_str());
        SendDlgItemMessageW(g_wnd, id, CB_SETCURSEL, k < 0 || k > mx ? 0 : k, 0);
    }
    std::wstring inv = ini_get(L"invader_dir");
    if (inv.empty()) {
        wchar_t exe[MAX_PATH];
        GetModuleFileNameW(nullptr, exe, MAX_PATH);
        for (fs::path c : {fs::path(exe).parent_path() / L"invader", appdata_dir(CSIDL_LOCAL_APPDATA) / L"invader"}) {
            std::error_code ec;
            if (fs::exists(c))
                for (auto &e : fs::recursive_directory_iterator(c, ec))
                    if (e.path().filename() == L"invader-build.exe") { inv = e.path().parent_path().wstring(); break; }
            if (!inv.empty()) break;
        }
    }
    set_text(ID_S_INV, inv);
    set_text(ID_IN, ini_get(L"last_input"));
    set_text(ID_SCEN, ini_get(L"scenario"));
    g_build_own = lower(fs::path(get_text(ID_SCEN)).stem().wstring());
    fill_map_combo(ID_B_XBOX_NAME, g_build_own, ini_get(L"b_xbox_name"));
    fill_map_combo(ID_C_XNAME, g_conv_own, L"");
    set_text(ID_B_MCC_OUT, ini_get(L"b_mcc_out", mcc.c_str()));
    set_text(ID_B_CE_OUT, ini_get(L"b_ce_out", ce.empty() ? L"" : (fs::path(ce) / L"maps").c_str()));
    set_check(ID_B_MCC, ini_get(L"b_mcc", L"1") == L"1");
    set_check(ID_B_CE, ini_get(L"b_ce", L"1") == L"1");
    set_check(ID_SHARE, ini_get(L"share", L"1") == L"1");
    set_check(ID_B_SHARE, ini_get(L"share", L"1") == L"1");
    set_check(ID_X_SHRINK, ini_get(L"x_shrink", L"1") == L"1");
    set_check(ID_X_SHRINK_STOCK, ini_get(L"x_shrink_stock", L"0") == L"1");
    set_check(ID_S_TOUR, ini_get(L"write_tour", L"0") == L"1");
    set_check(ID_S_KEEP_FAILED, ini_get(L"keep_failed_logs", L"0") == L"1");
    set_text(ID_S_KEEP, ini_get(L"keep_unpacked", L"3"));
    SendDlgItemMessageW(g_wnd, ID_S_THEME, CB_SETCURSEL, std::clamp(_wtoi(ini_get(L"theme", L"0").c_str()), 0, 2), 0);
    {
        int k = _wtoi(ini_get(L"x_target", L"1").c_str());
        SendDlgItemMessageW(g_wnd, ID_X_TARGET, CB_SETCURSEL, k >= 0 && k < 3 ? k : 1, 0);
    }
    set_check(ID_X_PERFECT, ini_get(L"x_perfect", L"0") == L"1");
    set_check(ID_B_XBOX, ini_get(L"b_xbox", L"0") == L"1");
    SendDlgItemMessageW(g_wnd, ID_FROM, CB_SETCURSEL, 0, 0);
    SendDlgItemMessageW(g_wnd, ID_TO, CB_SETCURSEL, (int)Game::Xbox, 0);
    if (!get_text(ID_IN).empty()) on_input_chosen();
    else update_out_path();
    g_x_for = ini_get(L"x_for", L"0") == L"1" ? 1 : 0;
    load_last_prepared();
    g_last_scen = get_text(ID_SCEN);
    g_loading = false;
    update_xbox_for();
    update_invader_status();

    Config c = make_config();
    if (!invader_ok(c)) {
        TabCtrl_SetCurSel(g_tab, 5);
        show_page(5);
        append_log(L"Welcome! First, set up Invader (the map compiler) on the Settings tab: click \"Download Invader\".");
    } else {
        show_page(0);
        append_log(L"Ready. Pick a map to convert, or use \"Build from my tags\" while you work on a map.");
    }
}

static LRESULT CALLBACK wnd_proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        g_wnd = h;
        create_controls();
        return 0;
    case WM_NOTIFY: {
        LRESULT res;
        if (pk_notify((NMHDR *)lp, &res)) return res;
        if (((NMHDR *)lp)->idFrom == ID_TAB && ((NMHDR *)lp)->code == TCN_SELCHANGE) {
            int pg = TabCtrl_GetCurSel(g_tab);
            show_page(pg);
            if (pg == 3 && !g_pack_loaded && !get_text(ID_PK_IN).empty() && fs::exists(fs::path(get_text(ID_PK_IN)))) pk_load(true);
            if (pg == 4) campaign_page_shown();
            save_settings();
        }
        return 0;
    }
    case WM_DRAWITEM:
        if (wp == ID_PK_PIC) { pk_draw((const DRAWITEMSTRUCT *)lp); return TRUE; }
        break;
    case WM_CTLCOLORSTATIC: {
        // Plain window background for labels; keep the read-only log white.
        if ((HWND)lp == g_log) return (LRESULT)dark::sysbrush(COLOR_WINDOW);
        SetBkMode((HDC)wp, TRANSPARENT);
        return (LRESULT)dark::sysbrush(COLOR_WINDOW);
    }
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        if (pk_command(id, code)) return 0;
        switch (id) {
        case ID_IN_BROWSE: {
            auto f = pick_file(get_text(ID_IN), L"Halo maps (*.map)\0*.map\0All files\0*.*\0", false, L"map");
            if (!f.empty()) { set_text(ID_IN, f); on_input_chosen(); if (detect_game(fs::path(f)) != Game::Unknown) set_xbox_for(0); }   // (even the same map again)
            break;
        }
        case ID_IN:
            if (code == EN_KILLFOCUS) on_input_chosen();
            break;
        case ID_TO: case ID_FROM:
            if (code == CBN_SELCHANGE) update_out_path();
            break;
        case ID_OUT:
            if (code == EN_CHANGE && GetFocus() == GetDlgItem(h, ID_OUT)) {
                g_out_manual = true;
                sync_conv_name_from_out();
                update_conv_hint();
            }
            break;
        case ID_OUT_BROWSE: {
            auto f = pick_file(get_text(ID_OUT), L"Halo maps (*.map)\0*.map\0", true, L"map");
            if (!f.empty()) {
                set_text(ID_OUT, f);
                g_out_manual = true;
                sync_conv_name_from_out();
                update_conv_hint();
            }
            break;
        }
        case ID_C_XNAME:
            if (code == CBN_SELCHANGE) on_conv_name_chosen();
            break;
        case ID_X_ALLVEH:
            if (code == BN_CLICKED) { update_vehicle_texts(); update_perfect(); save_settings(); }
            break;
        case ID_X_PERFECT:
            if (code == BN_CLICKED) { update_perfect(); save_settings(); }
            break;
        case ID_X_LODSTOCK: case ID_X_MAKELOD: case ID_X_BOTS: case ID_X_MONO_FIRE: case ID_X_STOCK_SHARED: case ID_S_KEEP_FAILED: case ID_X_SHRINK_STOCK:
            if (code == BN_CLICKED) save_settings();
            break;
        case ID_X_PORTALS: case ID_X_TRIM: case ID_X_ANIM: case ID_X_FOLIAGE:
            if (code == CBN_SELCHANGE) save_settings();
            break;
        case ID_X_CONTENTS:
            if (code == BN_CLICKED) open_contents();
            break;
        case ID_X_FOR:
            if (code == CBN_SELCHANGE) set_xbox_for(sel(ID_X_FOR) == 1 ? 1 : 0);
            break;
        case ID_X_SHADERS:
            if (code == BN_CLICKED) open_shaders();
            break;
        case ID_X_SHOWCASE:
            if (code == BN_CLICKED) open_shaders(true);
            break;
        case ID_X_SCRIPTS:
            if (code == BN_CLICKED) open_scripts();
            break;
        case ID_X_LODS:
            if (code == BN_CLICKED) open_lods();
            break;
        case ID_X_MAPLIST:
            if (code == CBN_SELCHANGE) {
                on_map_list_changed();
                apply_mode_visibility(TabCtrl_GetCurSel(g_tab));
                save_settings();
            }
            break;
        case ID_B_CARD: {
            fs::path scen(get_text(ID_SCEN));
            if (scen.empty()) { MessageBoxW(h, L"Pick your .scenario tag first.", L"Halo Map Porter", MB_ICONINFORMATION); break; }
            fs::path xo(get_text(ID_B_XBOX_OUT));
            std::wstring name = build_map_name();
            auto target = [xo, name](const mapcard::Card &c) {
                return xo.empty() || !mapcard::folder_problem(c.folder).empty() ? fs::path() : xo / W(c.folder) / (name + L".map");
            };
            mapcard::edit_card(h, build_card_dir(), N(name), name + L".map", L"Map card - " + scen.stem().wstring(),
                               [target](const mapcard::Card &c) { return card_where(target(c), L"when you build."); });
            refresh_card_files(build_card_dir(), name, target(build_card()));
            break;
        }
        case ID_C_CARD: {
            fs::path in(get_text(ID_IN));
            if (in.empty() || !fs::exists(in)) { MessageBoxW(h, L"Pick a map to convert first.", L"Halo Map Porter", MB_ICONINFORMATION); break; }
            // where the map is or will be: the Save as folder when it was chosen by hand, else from the card's folder
            fs::path out(get_text(ID_OUT));
            bool manual = g_out_manual, only = card_only();
            fs::path base = out.parent_path().parent_path();
            std::wstring file = only ? in.filename().wstring() : conv_map_name() + L".map";
            auto target = [=](const mapcard::Card &c) {
                if (manual) return out;
                return out.empty() || !mapcard::folder_problem(c.folder).empty() ? fs::path() : base / W(c.folder) / file;
            };
            mapcard::edit_card(h, conv_card_dir(), N(conv_card_name()), file, L"Map card - " + in.filename().wstring(),
                               [=](const mapcard::Card &c) {
                                   return card_where(target(c), only ? L"when you click \"Save map card\"." : L"when you convert.");
                               });
            if (!g_out_manual) update_out_path();
            else update_conv_hint();
            refresh_card_files(conv_card_dir(), conv_card_name(), fs::path(get_text(ID_OUT)));
            break;
        }
        case ID_SCEN:
            if (code == EN_KILLFOCUS) refresh_build_names();
            break;
        case ID_SCEN_BROWSE: {
            std::wstring start = get_text(ID_SCEN);
            if (start.empty() && !get_text(ID_S_EK).empty()) start = (fs::path(get_text(ID_S_EK)) / L"tags").wstring();
            auto f = pick_file(start, L"Scenario tags (*.scenario)\0*.scenario\0", false, L"scenario");
            if (!f.empty()) { set_text(ID_SCEN, f); refresh_build_names(); if (build_scenario_set()) set_xbox_for(1); }
            break;
        }
        case ID_S_CLEAR: if (!g_busy) clear_temp_files(); break;
        case ID_S_THEME:
            if (code == CBN_SELCHANGE) {
                save_settings();
                MessageBoxW(g_wnd, L"The theme changes the next time Halo Map Porter starts.", L"Halo Map Porter", MB_ICONINFORMATION);
            }
            break;
        case ID_S_KEEP:
            if (code == EN_KILLFOCUS) {
                int n = std::clamp(_wtoi(get_text(ID_S_KEEP).c_str()), 1, 100);
                set_text(ID_S_KEEP, std::to_wstring(n));
                save_settings();
            }
            break;
        case ID_S_PERF:
            read_perf_logs();
            break;
        // (each folder's Browse button: the field just before it)
        case ID_B_MCC_BROWSE: case ID_B_CE_BROWSE: case ID_S_CE_BROWSE: case ID_S_MCC_BROWSE:
        case ID_B_XBOX_BROWSE: case ID_S_XT_BROWSE: case ID_S_XM_BROWSE:
        case ID_S_EK_BROWSE: case ID_S_INV_BROWSE: case ID_S_LOD_BROWSE: {
            int target = id - 1;
            auto f = pick_folder(get_text(target));
            if (!f.empty()) {
                set_text(target, f);
                if (id == ID_S_INV_BROWSE) update_invader_status();
                save_settings();
            }
            break;
        }
        case ID_S_INV:
            if (code == EN_KILLFOCUS) update_invader_status();
            break;
        case ID_CONVERT: if (!g_busy) start_convert(); break;
        case ID_CA_FIND: if (!g_busy) { save_campaign_tab(); start_campaign_find(); } break;
        case ID_CA_CONVERT: if (!g_busy) { save_campaign_tab(); start_campaign_convert(); } break;
        case ID_CA_HALVES: if (!g_busy) { save_campaign_tab(); start_campaign_halves(); } break;
        case ID_CA_OPEN:
        case ID_CA_CLOSE:
            if (code == BN_CLICKED) save_campaign_tab();
            break;
        case ID_CA_PARTS:
            if (code == CBN_SELCHANGE) save_campaign_tab();
            break;
        case ID_CA_GROUP:
            if (code == CBN_SELCHANGE || code == CBN_KILLFOCUS) save_campaign_tab();
            break;
        case ID_UNPACK: if (!g_busy) start_unpack(); break;
        case ID_BATCH: if (!g_busy) open_batch(); break;
        case ID_BUILD: if (!g_busy) start_build(); break;
        case ID_S_INV_DL: if (!g_busy) start_download(); break;
        case ID_OPEN_FOLDER:
            if (!g_last_output.empty())
                ShellExecuteW(h, L"open", L"explorer.exe", (L"/select,\"" + g_last_output + L"\"").c_str(), nullptr, SW_SHOWNORMAL);
            break;
        case ID_OPEN_REPORT:
            if (!g_last_report.empty()) ShellExecuteW(h, L"open", g_last_report.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return 0;
        case ID_SEE_LODS:
            if (!g_last_lods.empty()) {
                Config c = make_config();
                apply_xbox_options(c);
                {   // (the map's showcase flythrough and Level choices: a build writes its showcase.txt as a conversion does)
                    fs::path in;
                    Game game;
                    if (contents_input(in, game)) {
                        apply_map_picks(c, in);
                        apply_shader_picks(c, in);
                        apply_user_scripts(c, in);
                    }
                }
                LodView lv;
                fs::path update = load_lod_view(lv, fs::path(g_last_lods)) ? lv.update : fs::path();
                // "Update the map": the models done again on the conversion's tags, the map built again; its log lines
                // go to the log here.
                auto run_update = [c, update]() -> Result {
                    post_log("");
                    Result r = update_xbox_models(c, update, post_log);
                    post_log(r.ok ? "Updated " + u8(r.output.filename()) : "Not updated: " + r.error);
                    return r;
                };
                fs::path view = fs::path(g_last_lods);
                auto run_redo = [c, view](const std::string &model) -> Result { return redo_model_lods(c, view, model, post_log); };
                // (the models alone prepared: no map can be built from them, so "Build the map" converts it)
                const bool models_only = !update.empty() && !g_last_update_key.empty() && g_last_update_key.back() == 'L';
                bool again = lodui::show(h, view, !c.lod_library.empty() ? c.lod_library : c.cache_dir / "lod_library",
                                         update.empty() || models_only ? std::function<Result()>() : std::function<Result()>(run_update),
                                         update.empty() ? std::function<Result(const std::string &)>()
                                                        : std::function<Result(const std::string &)>(run_redo),
                                         !models_only && (update.empty() || fs::exists(update_output(update))));
                if (again && !g_busy) {
                    if (g_last_was_build) start_build();
                    else   // (To changed since the Xbox conversion: still the Xbox map, asking as a new one would)
                        start_convert(ensure_xbox_output().empty());
                }
            }
            break;
        }
        return 0;
    }
    case WM_TIMER:
        if (wp == kHeartbeat) {
            if (g_busy) heartbeat();
            return 0;
        }
        break;
    case WM_APP_CAMPAIGN: {
        auto *s = (std::string *)lp;
        if (wp == 1) campaign_page_shown();   // ("Estimate parts" planned them: the tab shows the plan's parts)
        if (!s->empty()) campaign_report(*s);
        delete s;
        return 0;
    }
    case WM_APP_LOG: {
        auto *s = (std::wstring *)lp;
        if (wp == 1) { set_text(ID_S_INV, *s); save_settings(); update_invader_status(); }
        else step_log(*s);
        delete s;
        return 0;
    }
    case WM_APP_DONE: {
        auto *d = (Done *)lp;
        close_step();
        if (g_job_start) {
            wchar_t b[64];
            swprintf(b, 64, L"(%.1f s in all)", (GetTickCount64() - g_job_start) / 1000.0);
            append_log(b);
            g_job_start = 0;
        }
        append_log(L"");
        append_log(d->msg);
        set_busy(false);
        if (g_pk_many_running) {   // (Many packs' button back from Stop)
            g_pk_many_running = false;
            set_text(ID_PK_MANY, L"Many packs...");
        }
        close_log_file();
        statuslamp::set(g_lamp, d->ok ? statuslamp::kDone : statuslamp::kFailed);
        if (d->ok && !d->output.empty()) {
            g_last_output = d->output;
            g_last_report = d->report;
            ShowWindow(GetDlgItem(h, ID_OPEN_FOLDER), SW_SHOW);
            ShowWindow(GetDlgItem(h, ID_OPEN_REPORT), d->report.empty() ? SW_HIDE : SW_SHOW);
        }
        if (d->key.set) {
            g_last_lods = d->lods;   // (a map that didn't fit too: see what was made)
            ShowWindow(GetDlgItem(h, ID_SEE_LODS), d->lods.empty() ? SW_HIDE : SW_SHOW);
            g_last_update = d->update;
            g_last_update_key = d->update.empty() ? std::string() : d->key.tags;
            g_last_models_key = d->update.empty() ? std::string() : d->key.models;
            g_last_build_key = d->update.empty() ? std::string() : d->key.build;
            save_last_prepared();
        }
        if (d->ok && d->open_lods && !d->lods.empty()) PostMessageW(h, WM_COMMAND, ID_SEE_LODS, 0);
        if (d->ok && !d->oversize.empty()) {   // (built, but not for a standard Xbox: said where it can't be missed)
            statuslamp::set(g_lamp, statuslamp::kWarning);   // (orange, not green)
            MessageBoxW(h, (L"The map is built, but it's OVER 47 MB: " + d->oversize + L" as the Xbox counts it.\n\n"
                            L"Even with every shrink it didn't fit the standard Xbox's 47 MB, so it was built for the big-map "
                            L"limit (115 MB) instead. It needs a modded Xbox running the big-map XBE; a standard one won't load it.\n\n"
                            L"To get it under 47 MB: replace or drop weapons and vehicles (Xbox tab, \"Weapons & vehicles...\"), "
                            L"tick \"Also shrink Bungie's content to fit\", or pick a smaller texture target.").c_str(),
                        L"Halo Map Porter - over 47 MB", MB_ICONWARNING);
        }
        update_invader_status();
        update_conv_hint();
        if (!d->ok) MessageBeep(MB_ICONWARNING);
        delete d;
        return 0;
    }
    case WM_CLOSE:
        if (g_busy && MessageBoxW(h, L"A job is still running. Quit anyway?", L"Halo Map Porter", MB_YESNO) != IDYES) return 0;
        save_settings();
        DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    SetUnhandledExceptionFilter(on_crash);
    AddVectoredExceptionHandler(1, on_fault);
    {   // (room left to write down a stack overflow)
        ULONG guarantee = 64 * 1024;
        SetThreadStackGuarantee(&guarantee);
    }
    std::set_terminate(on_terminate);
    SetProcessDPIAware();
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_TAB_CLASSES | ICC_STANDARD_CLASSES | ICC_LISTVIEW_CLASSES};
    InitCommonControlsEx(&icc);
    dark::init(std::clamp(_wtoi(ini_get(L"theme", L"0").c_str()), 0, 2));   // (before any window: each is themed as it's made)
    contentsui::set_cache_folder(appdata_dir(CSIDL_LOCAL_APPDATA) / L"measurements");
    shadersui::set_cache_folder(appdata_dir(CSIDL_LOCAL_APPDATA) / L"levels");
    HDC dc = GetDC(nullptr);
    g_dpi = GetDeviceCaps(dc, LOGPIXELSY);
    ReleaseDC(nullptr, dc);
    g_font = CreateFontW(-MulDiv(9, g_dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    g_mono = CreateFontW(-MulDiv(9, g_dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Consolas");

    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = dark::sysbrush(COLOR_WINDOW);
    wc.lpszClassName = L"HaloMapPorter";
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hIconSm = wc.hIcon;
    RegisterClassExW(&wc);
    RECT r{0, 0, S(760), S(788)};
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRect(&r, style, FALSE);
    HWND h = CreateWindowExW(0, L"HaloMapPorter", L"Halo Map Porter " HMP_VERSION, style, CW_USEDEFAULT, CW_USEDEFAULT,
                             r.right - r.left, r.bottom - r.top, nullptr, nullptr, inst, nullptr);
    ShowWindow(h, show);
    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0)) {
        if (!IsDialogMessageW(h, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    return 0;
}
