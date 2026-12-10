#include "trainbots_win.hpp"
#include "dark.hpp"

#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <thread>

namespace fs = std::filesystem;

namespace trainbots {
namespace {

enum { IDC_EXE_LBL = 100, IDC_EXE, IDC_EXE_BROWSE, IDC_STOCK_LBL, IDC_STOCK, IDC_STOCK_BROWSE, IDC_MIN_LBL, IDC_MIN,
       IDC_STATUS, IDC_LOG, IDC_START, IDC_STOP, IDC_CLOSE };
enum { WM_LINE = WM_APP + 1, WM_MAP_DONE, WM_ALL_DONE };

struct State {
    HWND wnd = nullptr;
    std::vector<std::wstring> maps;
    int dpi = 96;
    std::thread worker;
    std::atomic<bool> stop{false}, running{false};
    std::mutex m;
    HANDLE proc = nullptr;   // (the server training now: stopped by Stop)
    size_t at = 0;           // (the map training now)
};
State *St = nullptr;

int S(int v) { return MulDiv(v, St->dpi, 96); }
HWND item(int id) { return GetDlgItem(St->wnd, id); }
std::wstring text_of(int id) {
    int n = GetWindowTextLengthW(item(id));
    std::wstring s((size_t)n, L'\0');
    if (n) GetWindowTextW(item(id), s.data(), n + 1);
    return s;
}
std::wstring W(const std::string &s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}

// (where the window keeps what you set: the server, the stock folder, the minutes)
fs::path settings_file() {
    wchar_t buf[MAX_PATH];
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH);
    fs::path d = n && n < MAX_PATH ? fs::path(buf) / L"HaloMapPorter" : fs::path(L".");
    std::error_code ec;
    fs::create_directories(d, ec);
    return d / L"train_bots.txt";
}
std::map<std::wstring, std::wstring> load_settings() {
    std::map<std::wstring, std::wstring> s;
    std::wifstream f(settings_file());
    std::wstring line;
    while (std::getline(f, line)) {
        size_t eq = line.find(L'=');
        if (eq != std::wstring::npos) s[line.substr(0, eq)] = line.substr(eq + 1);
    }
    return s;
}
void save_settings() {
    std::wofstream f(settings_file(), std::ios::trunc);
    f << L"exe=" << text_of(IDC_EXE) << L"\n" << L"stock=" << text_of(IDC_STOCK) << L"\n" << L"minutes=" << text_of(IDC_MIN) << L"\n";
}

void log_line(const std::wstring &s) {
    HWND e = item(IDC_LOG);
    int n = GetWindowTextLengthW(e);
    SendMessageW(e, EM_SETSEL, (WPARAM)n, (LPARAM)n);
    SendMessageW(e, EM_REPLACESEL, FALSE, (LPARAM)(s + L"\r\n").c_str());
}

void update_buttons() {
    const bool run = St->running;
    EnableWindow(item(IDC_START), !run);
    EnableWindow(item(IDC_STOP), run);
    for (int id : {IDC_EXE, IDC_EXE_BROWSE, IDC_STOCK, IDC_STOCK_BROWSE, IDC_MIN}) EnableWindow(item(id), !run);
}

// One map: the server's lines posted to the window as they come; its exit code.
int train_one(State *st, HWND wnd, const std::wstring &exe, const std::wstring &folder, const std::wstring &stock, int minutes) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE rd = nullptr, wr = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return -1;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = wr;
    si.hStdError = wr;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION pi{};
    std::wstring cmd = L"\"" + exe + L"\" --train-map \"" + folder + L"\" --stock \"" + stock + L"\" --minutes " + std::to_wstring(minutes);
    std::vector<wchar_t> buf(cmd.begin(), cmd.end());
    buf.push_back(0);
    const std::wstring dir = fs::path(exe).parent_path().wstring();
    BOOL ok = CreateProcessW(nullptr, buf.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                             dir.empty() ? nullptr : dir.c_str(), &si, &pi);
    CloseHandle(wr);
    if (!ok) {
        CloseHandle(rd);
        PostMessageW(wnd, WM_LINE, 0, (LPARAM) new std::wstring(L"train: error: couldn't start " + exe));
        return -1;
    }
    {
        std::lock_guard<std::mutex> g(st->m);
        st->proc = pi.hProcess;
        if (st->stop) TerminateProcess(pi.hProcess, 3);
    }
    std::string pending;
    char chunk[4096];
    DWORD n;
    while (ReadFile(rd, chunk, sizeof(chunk), &n, nullptr) && n > 0) {
        pending.append(chunk, n);
        for (size_t nl; (nl = pending.find('\n')) != std::string::npos;) {
            std::string line = pending.substr(0, nl);
            pending.erase(0, nl + 1);
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
            if (!line.empty()) PostMessageW(wnd, WM_LINE, 0, (LPARAM) new std::wstring(W(line)));
        }
    }
    if (!pending.empty()) PostMessageW(wnd, WM_LINE, 0, (LPARAM) new std::wstring(W(pending)));
    CloseHandle(rd);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    {
        std::lock_guard<std::mutex> g(st->m);
        st->proc = nullptr;
    }
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return (int)code;
}

// A work folder's logs, kept before it goes (the trainer leaves its folder when training fails, so the logs that say
// why stay; the maps and cache files in it are gigabytes): each server's out.log, debug.txt and map_gametypes.txt, in
// AppData\HaloMapPorter\logs\bot training\<map> <work folder's name>\server<n>. The 10 newest are kept.
void keep_training_logs(const fs::path &work) {
    std::error_code ec;
    std::wstring map;
    for (auto &g : fs::directory_iterator(work / L"maps", ec))   // (maps\<group>\<map>)
        if (g.is_directory(ec))
            for (auto &m : fs::directory_iterator(g.path(), ec))
                if (m.is_directory(ec)) map = m.path().filename().wstring();
    const fs::path root = settings_file().parent_path() / L"logs" / L"bot training";
    const fs::path to = root / ((map.empty() ? L"" : map + L" ") + work.filename().wstring());
    bool any = false;
    for (auto &d : fs::directory_iterator(work, ec)) {
        const std::wstring n = d.path().filename().wstring();
        if (!d.is_directory(ec) || n.rfind(L"server", 0) != 0) continue;
        for (const wchar_t *f : {L"out.log", L"debug.txt", L"map_gametypes.txt"}) {
            std::error_code e;
            if (!fs::is_regular_file(d.path() / f, e)) continue;
            fs::create_directories(to / n, e);
            fs::copy_file(d.path() / f, to / n / f, fs::copy_options::overwrite_existing, e);
            any = any || !e;
        }
    }
    if (!any) return;
    std::vector<std::pair<fs::file_time_type, fs::path>> kept;
    for (auto &d : fs::directory_iterator(root, ec))
        if (d.is_directory(ec)) kept.push_back({fs::last_write_time(d.path(), ec), d.path()});
    std::sort(kept.begin(), kept.end(), [](auto &a, auto &b) { return a.first > b.first; });
    for (size_t i = 10; i < kept.size(); i++) { std::error_code e; fs::remove_all(kept[i].second, e); }
}

// Work folders training left in %TEMP% (h1u_train_<the trainer's process id>): the trainer removes its own when a
// map's training finishes, but not when it's stopped, fails or is closed mid-run, so they piled up (their logs are
// kept first, keep_training_logs). Each one whose
// trainer isn't running any more goes (what a server still holds stays, for the next sweep). Returns how many went.
int sweep_work_folders() {
    wchar_t tmp[MAX_PATH + 1];
    if (!GetTempPathW(MAX_PATH + 1, tmp)) return 0;
    int gone = 0;
    std::error_code ec;
    for (auto &e : fs::directory_iterator(fs::path(tmp), ec)) {
        const std::wstring n = e.path().filename().wstring();
        if (n.rfind(L"h1u_train_", 0) != 0 || n.size() == 10 || !e.is_directory(ec)) continue;
        bool digits = true;
        for (size_t i = 10; i < n.size(); i++) digits = digits && iswdigit(n[i]);
        if (!digits) continue;
        const DWORD pid = (DWORD)_wtoi(n.c_str() + 10);
        if (HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
            DWORD code = 0;
            const bool alive = GetExitCodeProcess(h, &code) && code == STILL_ACTIVE;
            CloseHandle(h);
            if (alive) continue;   // (a trainer running now, or another program that has its number: left alone)
        }
        keep_training_logs(e.path());
        std::error_code rec;
        fs::remove_all(e.path(), rec);
        if (!fs::exists(e.path(), rec)) gone++;
    }
    return gone;
}

void start() {
    const std::wstring exe = text_of(IDC_EXE), stock = text_of(IDC_STOCK);
    std::error_code ec;
    if (!fs::is_regular_file(exe, ec)) {
        MessageBoxW(St->wnd, L"Choose Halo 1 Unlimited's PC server (the exe that takes --train-map) first.", L"Train bots", MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (!fs::is_regular_file(fs::path(stock) / L"ui.map", ec) || !fs::is_regular_file(fs::path(stock) / L"stocktags.shared", ec)) {
        MessageBoxW(St->wnd, L"Choose the folder with your ui.map and stocktags.shared (what the Xbox's maps folder has) first.", L"Train bots",
                    MB_OK | MB_ICONINFORMATION);
        return;
    }
    int minutes = _wtoi(text_of(IDC_MIN).c_str());
    if (minutes <= 0) minutes = 10;
    save_settings();
    St->stop = false;
    St->running = true;
    update_buttons();
    if (St->worker.joinable()) St->worker.join();
    HWND wnd = St->wnd;
    std::vector<std::wstring> maps = St->maps;
    State *st = St;   // (the window can close while it runs: this outlives it)
    St->worker = std::thread([st, wnd, maps, exe, stock, minutes] {
        if (int n = sweep_work_folders())
            PostMessageW(wnd, WM_LINE, 0, (LPARAM) new std::wstring(L"(removed " + std::to_wstring(n) + L" work folder" + (n == 1 ? L"" : L"s") +
                                                                       L" earlier training left in your Temp folder; their servers\u2019 logs are in AppData\\HaloMapPorter\\logs\\bot training)"));
        for (size_t i = 0; i < maps.size() && !st->stop; i++) {
            PostMessageW(wnd, WM_MAP_DONE, (WPARAM)i, (LPARAM)-1000);   // (starting map i)
            const std::wstring folder = fs::path(maps[i]).parent_path().wstring();
            int code = train_one(st, wnd, exe, folder, stock, minutes);
            PostMessageW(wnd, WM_MAP_DONE, (WPARAM)i, (LPARAM)code);
        }
        const bool stopped = st->stop;
        PostMessageW(wnd, WM_ALL_DONE, 0, 0);
        if (stopped) Sleep(35000);   // (stopped: its servers end within 30 seconds of it, then its folder can go)
        sweep_work_folders();
    });
}

void stop() {
    St->stop = true;
    std::lock_guard<std::mutex> g(St->m);
    if (St->proc) TerminateProcess(St->proc, 3);   // (its servers stop within 30 seconds of it)
}

std::wstring map_name(size_t i) { return i < St->maps.size() ? fs::path(St->maps[i]).parent_path().filename().wstring() : L""; }

// "train: elapsed=12 servers=4 bot_seconds=96 nodes=310 links=581 links_last_bot_hour=40": the status line.
void show_progress(const std::wstring &line) {
    std::map<std::wstring, std::wstring> v;
    std::wistringstream in(line.substr(7));
    for (std::wstring w; in >> w;) {
        size_t eq = w.find(L'=');
        if (eq != std::wstring::npos) v[w.substr(0, eq)] = w.substr(eq + 1);
    }
    int secs = _wtoi(v[L"elapsed"].c_str());
    wchar_t t[32];
    swprintf(t, 32, L"%d:%02d", secs / 60, secs % 60);
    std::wstring s = L"Map " + std::to_wstring(St->at + 1) + L" of " + std::to_wstring(St->maps.size()) + L": " + map_name(St->at) + L" - " + t +
                     L", " + v[L"servers"] + L" servers, " + v[L"nodes"] + L" waypoints, " + v[L"links"] + L" links walked (" +
                     v[L"links_last_bot_hour"] + L" new in the last bot-hour)";
    SetWindowTextW(item(IDC_STATUS), s.c_str());
}

LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_LINE: {
        std::unique_ptr<std::wstring> line((std::wstring *)lp);
        if (!St) return 0;
        if (line->rfind(L"train: elapsed=", 0) == 0) show_progress(*line);
        else log_line(*line);
        return 0;
    }
    case WM_MAP_DONE: {
        if (!St) return 0;
        St->at = (size_t)wp;
        const long code = (long)lp;
        if (code == -1000) {
            log_line(L"---- " + map_name(St->at) + L" (" + std::to_wstring(St->at + 1) + L" of " + std::to_wstring(St->maps.size()) + L")");
            SetWindowTextW(item(IDC_STATUS), (L"Map " + std::to_wstring(St->at + 1) + L" of " + std::to_wstring(St->maps.size()) + L": " +
                                              map_name(St->at) + L" - starting its servers...").c_str());
        } else if (code == 0) {
            log_line(map_name(St->at) + L": trained.");
        } else {
            log_line(map_name(St->at) + (St->stop ? L": stopped." : L": didn't finish (exit code " + std::to_wstring(code) + L"; the lines above say why)."));
        }
        return 0;
    }
    case WM_ALL_DONE:
        if (!St) return 0;
        if (St->worker.joinable()) St->worker.join();
        St->running = false;
        update_buttons();
        SetWindowTextW(item(IDC_STATUS), St->stop ? L"Stopped." : L"Done: each map's bots.txt is in its folder (copy the folders to the Xbox again).");
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_EXE_BROWSE: {
            wchar_t file[MAX_PATH] = {};
            OPENFILENAMEW ofn{};
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = h;
            ofn.lpstrFilter = L"Programs (*.exe)\0*.exe\0";
            ofn.lpstrFile = file;
            ofn.nMaxFile = MAX_PATH;
            ofn.lpstrTitle = L"Halo 1 Unlimited's PC server (the exe that takes --train-map)";
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
            if (GetOpenFileNameW(&ofn)) SetWindowTextW(item(IDC_EXE), file);
            return 0;
        }
        case IDC_STOCK_BROWSE: {   // (Windows' full folder picker, with an address bar to type in)
            IFileOpenDialog *dlg = nullptr;
            if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&dlg)))) {
                DWORD opts = 0;
                dlg->GetOptions(&opts);
                dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
                dlg->SetTitle(L"The folder with your ui.map and stocktags.shared");
                const std::wstring was = text_of(IDC_STOCK);
                IShellItem *start_at = nullptr;
                if (!was.empty() && SUCCEEDED(SHCreateItemFromParsingName(was.c_str(), nullptr, IID_PPV_ARGS(&start_at)))) {
                    dlg->SetFolder(start_at);
                    start_at->Release();
                }
                if (SUCCEEDED(dlg->Show(h))) {
                    IShellItem *got = nullptr;
                    if (SUCCEEDED(dlg->GetResult(&got))) {
                        PWSTR p = nullptr;
                        if (SUCCEEDED(got->GetDisplayName(SIGDN_FILESYSPATH, &p))) { SetWindowTextW(item(IDC_STOCK), p); CoTaskMemFree(p); }
                        got->Release();
                    }
                }
                dlg->Release();
            }
            return 0;
        }
        case IDC_START: start(); return 0;
        case IDC_STOP: stop(); return 0;
        case IDC_CLOSE: DestroyWindow(h); return 0;
        }
        break;
    case WM_CTLCOLORSTATIC: {   // (labels, and the log: the theme's window colours, as the app's other windows)
        HDC dc = (HDC)wp;
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, dark::syscolor(IsWindowEnabled((HWND)lp) ? COLOR_WINDOWTEXT : COLOR_GRAYTEXT));
        return (LRESULT)dark::sysbrush(COLOR_WINDOW);
    }
    case WM_CLOSE: DestroyWindow(h); return 0;
    case WM_DESTROY:
        if (St) {
            St->stop = true;
            {
                std::lock_guard<std::mutex> g(St->m);
                if (St->proc) TerminateProcess(St->proc, 3);
            }
            if (St->worker.joinable()) St->worker.detach();   // (it ends with the server it waits on; its posts go nowhere)
            if (!St->running) { delete St; }
            St = nullptr;
        }
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

}   // namespace

void open(HWND owner, const std::vector<std::wstring> &maps) {
    if (St && IsWindow(St->wnd)) {
        if (St->running) { SetForegroundWindow(St->wnd); return; }
        St->maps = maps;
        SetWindowTextW(item(IDC_STATUS), (std::to_wstring(maps.size()) + (maps.size() == 1 ? L" map" : L" maps") + L" to train: Start when ready.").c_str());
        SetForegroundWindow(St->wnd);
        return;
    }
    static bool registered = false;
    if (!registered) {
        WNDCLASSW wc{};
        wc.lpfnWndProc = proc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
        wc.hbrBackground = dark::sysbrush(COLOR_WINDOW);
        wc.lpszClassName = L"HMPTrainBots";
        RegisterClassW(&wc);
        registered = true;
    }
    St = new State();
    St->maps = maps;
    HDC dc = GetDC(owner);
    St->dpi = dc ? GetDeviceCaps(dc, LOGPIXELSX) : 96;
    if (dc) ReleaseDC(owner, dc);
    RECT r{0, 0, S(640), S(420)};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX & ~WS_THICKFRAME, FALSE);
    St->wnd = CreateWindowExW(0, L"HMPTrainBots", L"Train bots", (WS_OVERLAPPEDWINDOW & ~WS_MAXIMIZEBOX & ~WS_THICKFRAME) | WS_VISIBLE,
                              CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top, owner, nullptr, GetModuleHandleW(nullptr), nullptr);
    HFONT font = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    NONCLIENTMETRICSW ncm{};
    ncm.cbSize = sizeof(ncm);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(ncm), &ncm, 0)) font = CreateFontIndirectW(&ncm.lfMessageFont);
    auto add = [&](const wchar_t *cls, const wchar_t *text, DWORD style, int x, int y, int w, int hgt, int id, DWORD ex = 0) {
        HWND c = CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style, S(x), S(y), S(w), S(hgt), St->wnd, (HMENU)(INT_PTR)id,
                                 GetModuleHandleW(nullptr), nullptr);
        SendMessageW(c, WM_SETFONT, (WPARAM)font, TRUE);
        return c;
    };
    auto set = load_settings();
    add(L"STATIC", L"Halo 1 Unlimited's PC server (the exe that takes --train-map):", SS_NOPREFIX, 16, 14, 600, 20, IDC_EXE_LBL);
    add(L"EDIT", set[L"exe"].c_str(), WS_TABSTOP | ES_AUTOHSCROLL, 16, 36, 568, 24, IDC_EXE, WS_EX_CLIENTEDGE);
    add(L"BUTTON", L"...", WS_TABSTOP, 590, 35, 34, 26, IDC_EXE_BROWSE);
    add(L"STATIC", L"The folder with your ui.map and stocktags.shared (as on the Xbox):", SS_NOPREFIX, 16, 70, 600, 20, IDC_STOCK_LBL);
    add(L"EDIT", set[L"stock"].c_str(), WS_TABSTOP | ES_AUTOHSCROLL, 16, 92, 568, 24, IDC_STOCK, WS_EX_CLIENTEDGE);
    add(L"BUTTON", L"...", WS_TABSTOP, 590, 91, 34, 26, IDC_STOCK_BROWSE);
    add(L"STATIC", L"Minutes a map, at most (it stops sooner once the bots find no new ways):", SS_NOPREFIX, 16, 130, 440, 20, IDC_MIN_LBL);
    add(L"EDIT", set[L"minutes"].empty() ? L"10" : set[L"minutes"].c_str(), WS_TABSTOP | ES_NUMBER | ES_RIGHT, 460, 127, 50, 24, IDC_MIN,
        WS_EX_CLIENTEDGE);
    add(L"STATIC", (std::to_wstring(maps.size()) + (maps.size() == 1 ? L" map" : L" maps") + L" to train: Start when ready. It uses every "
                    L"processor core but one, so the PC is busy while it runs.").c_str(),
        SS_NOPREFIX | SS_ENDELLIPSIS, 16, 162, 608, 20, IDC_STATUS);
    add(L"EDIT", L"", WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, 16, 188, 608, 180, IDC_LOG, WS_EX_CLIENTEDGE);
    add(L"BUTTON", L"Start", WS_TABSTOP | BS_DEFPUSHBUTTON, 340, 380, 90, 30, IDC_START);
    add(L"BUTTON", L"Stop", WS_TABSTOP, 436, 380, 90, 30, IDC_STOP);
    add(L"BUTTON", L"Close", WS_TABSTOP, 532, 380, 90, 30, IDC_CLOSE);
    for (auto &mp : maps) log_line(fs::path(mp).parent_path().filename().wstring() + L"  (" + fs::path(mp).parent_path().wstring() + L")");
    update_buttons();
}

}   // namespace trainbots
