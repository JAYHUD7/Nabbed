#include "nabbed.h"
#include "version.h"
#include <initguid.h>
#include <mfapi.h>
#include <mfidl.h>
#include <cmath>
Settings cfg; HWND hMain; HINSTANCE hInst; static std::mutex logm;
std::wstring dataDir() { static std::wstring d; if (d.empty()) { PWSTR p; SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &p); d = std::wstring(p) + L"\\Nabbed"; CoTaskMemFree(p); SHCreateDirectoryExW(nullptr, (d + L"\\thumbs").c_str(), nullptr); } return d; }
std::wstring clipsDir() { static std::wstring d; if (d.empty()) { PWSTR p; SHGetKnownFolderPath(FOLDERID_Videos, 0, nullptr, &p); d = std::wstring(p) + L"\\Nabbed"; CoTaskMemFree(p); SHCreateDirectoryExW(nullptr, d.c_str(), nullptr); } return d; }
void logf(const char* f, ...) { char b[600]; va_list a; va_start(a, f); vsnprintf(b, 600, f, a); va_end(a); std::lock_guard<std::mutex> l(logm); static bool first = true; FILE* h = _wfopen((dataDir() + L"\\log.txt").c_str(), first ? L"w" : L"a"); first = false; if (!h) return; SYSTEMTIME t; GetLocalTime(&t); fprintf(h, "%02d:%02d:%02d %s\n", t.wHour, t.wMinute, t.wSecond, b); fclose(h); }
int bitrateOf(const Settings& s, int w, int h, int fps) {          // sized so doubling the pixels or frames costs less than double the file
  if (!h) { h = s.res; w = h * 16 / 9; fps = s.fps; } const double k[3] = {.5, 1, 1.8}; double b = 12e6 * std::pow(double(w) * h / (1920 * 1080), .8) * std::pow(fps / 60., .6) * k[s.quality] * (s.av1 ? .6 : 1); return int(std::clamp(b, 1.2e6, 1.2e8)); }
std::wstring logText() { std::wstring o; HANDLE h = CreateFileW((dataDir() + L"\\log.txt").c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return o; DWORD n = GetFileSize(h, nullptr); if (n > 60000) { SetFilePointer(h, -60000, nullptr, FILE_END); n = 60000; } std::string s(n, 0); ReadFile(h, &s[0], n, &n, nullptr); CloseHandle(h); o.resize(n); o.resize(MultiByteToWideChar(CP_ACP, 0, s.data(), n, &o[0], n)); return o; }
static std::wstring ini() { return dataDir() + L"\\settings.ini"; }
void loadSettings() { auto g = [](const wchar_t* k, int d) { return (int)GetPrivateProfileIntW(L"nabbed", k, d, ini().c_str()); };
  cfg.seconds = std::clamp(g(L"seconds", 15), 5, 60); cfg.quality = std::clamp(g(L"quality", 1), 0, 2); cfg.res = g(L"res", 1080); if (cfg.res != 720 && cfg.res != 1440 && cfg.res != 2160) cfg.res = 1080; cfg.fps = g(L"fps", 60); if (cfg.fps != 30 && cfg.fps != 120) cfg.fps = 60; cfg.corner = std::clamp(g(L"corner", 1), 0, 3); cfg.mic = g(L"mic", 0); cfg.updates = g(L"updates", 1); cfg.theme = std::clamp(g(L"theme", 0), 0, 7); cfg.volume = std::clamp(g(L"volume", 100), 0, 100); cfg.style = std::clamp(g(L"style", 1), 0, 2); cfg.ready = g(L"ready", 1); cfg.portable = g(L"portable", 0); cfg.welcomed = g(L"welcomed", PathFileExistsW(ini().c_str()) ? 1 : 0); cfg.dot = g(L"dot", 1); cfg.av1 = g(L"av1", 0); cfg.autostart = g(L"autostart", 0);
  cfg.autoMe = g(L"autoMe", 0); cfg.autoFriends = g(L"autoFriends", 0); cfg.autoGame = g(L"autoGame", 0); cfg.packs = g(L"packs", 0) & 31; cfg.tail = std::clamp(g(L"tail", 5), 2, 12); cfg.picky = std::clamp(g(L"picky", 0), 0, 2); cfg.saveMod = g(L"saveMod", MOD_ALT); cfg.saveKey = g(L"saveKey", 'C'); cfg.playMod = g(L"playMod", MOD_ALT); cfg.playKey = g(L"playKey", 'X'); wchar_t b[1024]; GetPrivateProfileStringW(L"nabbed", L"ignore", L"", b, 1024, ini().c_str()); cfg.ignore = b; GetPrivateProfileStringW(L"nabbed", L"sound", L"", b, 1024, ini().c_str()); cfg.sound = b; GetPrivateProfileStringW(L"nabbed", L"words", L"", b, 1024, ini().c_str()); cfg.words = b; GetPrivateProfileStringW(L"nabbed", L"me", L"", b, 1024, ini().c_str()); cfg.me = b; }
void saveSettings() { auto p = [](const wchar_t* k, int v) { WritePrivateProfileStringW(L"nabbed", k, std::to_wstring(v).c_str(), ini().c_str()); };
  p(L"seconds", cfg.seconds); p(L"quality", cfg.quality); p(L"res", cfg.res); p(L"fps", cfg.fps); p(L"corner", cfg.corner); p(L"mic", cfg.mic); p(L"updates", cfg.updates); p(L"theme", cfg.theme); p(L"volume", cfg.volume); p(L"style", cfg.style); p(L"ready", cfg.ready); p(L"portable", cfg.portable); p(L"welcomed", cfg.welcomed); p(L"dot", cfg.dot); p(L"av1", cfg.av1); p(L"autostart", cfg.autostart); p(L"autoMe", cfg.autoMe); p(L"autoFriends", cfg.autoFriends); p(L"picky", cfg.picky); p(L"autoGame", cfg.autoGame); p(L"packs", cfg.packs); p(L"tail", cfg.tail); WritePrivateProfileStringW(L"nabbed", L"words", cfg.words.c_str(), ini().c_str()); WritePrivateProfileStringW(L"nabbed", L"me", cfg.me.c_str(), ini().c_str()); WritePrivateProfileStringW(L"nabbed", L"sound", cfg.sound.c_str(), ini().c_str()); p(L"saveMod", cfg.saveMod); p(L"saveKey", cfg.saveKey); p(L"playMod", cfg.playMod); p(L"playKey", cfg.playKey);
  HKEY k; if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &k) == ERROR_SUCCESS) { if (cfg.autostart) { wchar_t b[MAX_PATH]; GetModuleFileNameW(nullptr, b, MAX_PATH); std::wstring v = L"\"" + std::wstring(b) + L"\" --quiet"; RegSetValueExW(k, L"Nabbed", 0, REG_SZ, (BYTE*)v.c_str(), DWORD(v.size() * 2 + 2)); } else RegDeleteValueW(k, L"Nabbed"); RegCloseKey(k); } }

// ---------- everything that can appear over a game. Nothing here ever takes focus or clicks ----------
namespace replay {
static std::atomic<bool> on{false}, quit{false}; static std::mutex sm; static std::shared_ptr<engine::Snap> cur;
std::shared_ptr<engine::Snap> showing() { std::lock_guard<std::mutex> l(sm); return cur; }
struct Layer { HWND w; HDC dc; HBITMAP bm; uint8_t* px; int W, H, x, y;
  Layer(int W, int H, int x, int y) : W(W), H(H), x(x), y(y) { w = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, L"NabbedLayer", L"Nabbed replay", WS_POPUP, x, y, W, H, nullptr, nullptr, hInst, nullptr); dc = CreateCompatibleDC(nullptr); BITMAPINFO b = {}; b.bmiHeader = {sizeof(BITMAPINFOHEADER), W, -H, 1, 32, BI_RGB}; bm = CreateDIBSection(dc, &b, DIB_RGB_COLORS, (void**)&px, nullptr, 0); SelectObject(dc, bm); memset(px, 0, size_t(W) * H * 4); }
  void show(BYTE a) { POINT p = {x, y}, z = {0, 0}; SIZE s = {W, H}; BLENDFUNCTION bf = {AC_SRC_OVER, 0, a, AC_SRC_ALPHA}; UpdateLayeredWindow(w, nullptr, &p, &s, dc, &z, 0, &bf, ULW_ALPHA); ShowWindow(w, SW_SHOWNOACTIVATE); }
  ~Layer() { DestroyWindow(w); DeleteDC(dc); DeleteObject(bm); } };
static RECT screen() { MONITORINFO m = {sizeof m}; GetMonitorInfoW(MonitorFromWindow(GetForegroundWindow(), MONITOR_DEFAULTTOPRIMARY), &m); return m.rcMonitor; }
static void corner(const RECT& r, int W, int H, int pad, int& x, int& y) { x = cfg.corner & 1 ? r.right - W - pad : r.left + pad; y = cfg.corner & 2 ? r.bottom - H - pad : r.top + pad; }
static float cover(float x, float y, float W, float H, float R) { float dx = std::max({R - x, x - (W - R), 0.f}), dy = std::max({R - y, y - (H - R), 0.f}); return std::clamp(R - std::sqrt(dx * dx + dy * dy) + .5f, 0.f, 1.f); }
void toggle() {
  if (on) { quit = true; return; } if (!engine::active || engine::guarded) return; on = true; quit = false;
  std::thread([]{ CoInitializeEx(nullptr, COINIT_MULTITHREADED); MFStartup(MF_VERSION, MFSTARTUP_LITE); auto s = std::make_shared<engine::Snap>();
    if (engine::snapshot(15, *s)) { { std::lock_guard<std::mutex> l(sm); cur = s; } RECT r = screen(); int W = std::clamp(int(r.right - r.left) * 30 / 100, 320, 960) & ~1, H = (W * s->h / std::max(1, s->w)) & ~1, x, y; corner(r, W, H, (r.bottom - r.top) / 36, x, y); Layer L(W, H, x, y); float R = W / 48.f; std::vector<float> m(size_t(W) * H); for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) m[size_t(j) * W + i] = cover(i + .5f, j + .5f, W, H, R);
      double total = std::max(.1, (s->v.back().t - s->v[0].t) / 1e7); int64_t t0 = 0; int shown = 0;
      media::play(*s, L.w, quit, [&](const uint8_t* f, int, int) { if (!t0) t0 = now100(); double at = (now100() - t0) / 1e7 / total; int bar = int(W * std::min(1., at)), bh = std::max(2, H / 90);
        for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) { size_t k = size_t(j) * W + i; uint8_t* o = L.px + k * 4; const uint8_t* q = f + k * 4; uint8_t c[3] = {q[0], q[1], q[2]}; if (j >= H - bh) { if (i < bar) c[0] = 0x4D, c[1] = 0x6E, c[2] = 0xFF; else for (auto& v : c) v /= 3; } float a = m[k]; if (a >= 1.f) { o[0] = c[0]; o[1] = c[1]; o[2] = c[2]; o[3] = 255; } else { for (int n = 0; n < 3; n++) o[n] = uint8_t(c[n] * a); o[3] = uint8_t(a * 255); } }
        shown++; L.show(BYTE(std::min(255, shown * 36))); }, W, H);
      logf("replay: %d frames shown", shown); for (int a = 220; a > 0 && shown; a -= 45) { L.show(BYTE(a)); Sleep(16); } }
    { std::lock_guard<std::mutex> l(sm); cur.reset(); } on = false; MFShutdown(); CoUninitialize(); }).detach();
}
void dot(bool ok) {
  if (!cfg.dot || engine::guarded || !engine::active) return;
  std::thread([ok]{ RECT r = screen(); int D = std::max<int>(8, (r.bottom - r.top) / 110), x, y; corner(r, D, D, D * 2, x, y); Layer L(D, D, x, y); for (int j = 0; j < D; j++) for (int i = 0; i < D; i++) { float a = cover(i + .5f, j + .5f, D, D, D / 2.f); uint8_t* o = L.px + (j * D + i) * 4; int c[3] = {0x4D, 0x6E, 0xFF}; if (!ok) c[0] = c[1] = c[2] = 0x90; for (int n = 0; n < 3; n++) o[n] = uint8_t(c[n] * a); o[3] = uint8_t(a * 255); }
    for (int i = 0; i < 44; i++) { float p = i / 43.f, a = p < .2f ? p / .2f : p > .6f ? (1 - p) / .4f : 1; L.show(BYTE(a * 235)); Sleep(16); } }).detach();
}
}

// ---------- keys. Some games, older ones above all, switch off Windows shortcuts while they run, so in games Nabbed also watches the
// keyboard state itself. It only ever compares against the two chosen shortcuts, uses no hooks, and stays off in anti-cheat games ----------
namespace keys {
static int64_t last[3]; static bool rawDown[3], pollDown[3], on = false;
static void fire(int id, const char* how) { int64_t t = now100(); if (t - last[id] < 6000000) return; last[id] = t; if (id == 1) library::taps++; logf("%s key (%s)", id == 1 ? "save" : "replay", how); if (id == 1) { if (engine::active) engine::saveClip(replay::showing()); } else replay::toggle(); }
static bool dn(int k) { return GetAsyncKeyState(k) < 0; }
static bool mods(UINT m) { return (!(m & MOD_ALT) || dn(VK_MENU)) && (!(m & MOD_CONTROL) || dn(VK_CONTROL)) && (!(m & MOD_SHIFT) || dn(VK_SHIFT)); }   // extra keys are fine: you may be sprinting or crouching
static void raw(LPARAM l) { RAWINPUT r; UINT n = sizeof r; if (GetRawInputData((HRAWINPUT)l, RID_INPUT, &r, &n, sizeof(RAWINPUTHEADER)) == UINT(-1) || r.header.dwType != RIM_TYPEKEYBOARD) return; UINT k = r.data.keyboard.VKey; bool up = r.data.keyboard.Flags & RI_KEY_BREAK;
  static bool alt, ctl, shf; if (k == VK_MENU) alt = !up; if (k == VK_CONTROL) ctl = !up; if (k == VK_SHIFT) shf = !up; for (int i = 1; i < 3; i++) { UINT m = i == 1 ? cfg.saveMod : cfg.playMod; if (k != (i == 1 ? cfg.saveKey : cfg.playKey)) continue; if (up) { rawDown[i] = false; continue; } if (rawDown[i]) continue; rawDown[i] = true; if (library::armed && ((!(m & MOD_ALT) || alt) && (!(m & MOD_CONTROL) || ctl) && (!(m & MOD_SHIFT) || shf))) fire(i, "direct"); } }
static void poll() { for (int i = 1; i < 3; i++) { bool d = dn(i == 1 ? cfg.saveKey : cfg.playKey) && mods(i == 1 ? cfg.saveMod : cfg.playMod); if (d && !pollDown[i] && library::armed) fire(i, "state"); pollDown[i] = d; } }
static void check(HWND h) { bool want = engine::active && !engine::guarded && !engine::away(); if (want == on) return; on = want; RAWINPUTDEVICE r = {1, 6, DWORD(want ? RIDEV_INPUTSINK : RIDEV_REMOVE), want ? h : nullptr}; RegisterRawInputDevices(&r, 1, sizeof r); for (int i = 0; i < 3; i++) rawDown[i] = pollDown[i] = false; if (want) SetTimer(h, 10, 25, nullptr); else KillTimer(h, 10); }
}
static NOTIFYICONDATAW tray; static UINT taskbarMsg;
static LRESULT CALLBACK mainProc(HWND h, UINT m, WPARAM w, LPARAM l) {
  if (m == taskbarMsg && m) { Shell_NotifyIconW(NIM_ADD, &tray); return 0; }
  switch (m) {
  case WM_HOTKEY: keys::fire(w == 1 ? 1 : 2, "shortcut"); return 0; case WM_INPUT: keys::raw(l); break;
  case WM_APP_DECK: if (w == 1) { if (!engine::active) return 2; engine::saveClip(replay::showing()); } else if (w == 2) { if (!engine::active || engine::guarded) return 2; replay::toggle(); } else if (w == 3) engine::paused = !engine::paused; else if (w == 4) library::open(); return 1;
  case WM_APP_STATUS: return 0x10000 | (engine::active ? 1 : 0) | (engine::paused ? 2 : 0) | (engine::guarded ? 4 : 0) | (engine::saved & 0xFF) << 8;
  case WM_APP_SAVED: replay::dot(w); library::refresh(); return 0; case WM_APP_OPEN: library::open(); return 0;
  case WM_TIMER: if (w == 10) { keys::poll(); return 0; } if (w == 11) { keys::check(h); return 0; } if (w == 12) { SetTimer(h, 12, 3600000, nullptr); setup::check(); return 0; } KillTimer(h, 9); if (!library::wnd) SetProcessWorkingSetSize(GetCurrentProcess(), (SIZE_T)-1, (SIZE_T)-1); return 0;
  case WM_APP_TRAY: if (l == WM_LBUTTONUP) library::open(); else if (l == WM_RBUTTONUP) { HMENU n = CreatePopupMenu(); AppendMenuW(n, MF_STRING, 1, L"Open Nabbed"); AppendMenuW(n, MF_STRING | (engine::paused ? MF_CHECKED : 0), 2, L"Pause"); AppendMenuW(n, MF_SEPARATOR, 0, nullptr); AppendMenuW(n, MF_STRING, 3, L"Quit"); POINT p; GetCursorPos(&p); SetForegroundWindow(h); int c = TrackPopupMenu(n, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, h, nullptr); DestroyMenu(n); if (c == 1) library::open(); if (c == 2) engine::paused = !engine::paused; if (c == 3) DestroyWindow(h); } return 0;
  case WM_DESTROY: Shell_NotifyIconW(NIM_DELETE, &tray); PostQuitMessage(0); return 0;
  } return DefWindowProcW(h, m, w, l);
}
int WINAPI wWinMain(HINSTANCE hi, HINSTANCE, LPWSTR cmd, int) {
  hInst = hi; CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); { int r = setup::begin(cmd); if (r >= 0) return r; } loadSettings(); logf("Nabbed " NABBED_VERSION ", %dp %d fps quality %d av1 %d, %d s clips", cfg.res, cfg.fps, cfg.quality, cfg.av1, cfg.seconds); WNDCLASSW c = {}; c.lpfnWndProc = mainProc; c.hInstance = hi; c.lpszClassName = L"NabbedMain"; RegisterClassW(&c); c.lpfnWndProc = DefWindowProcW; c.lpszClassName = L"NabbedLayer"; RegisterClassW(&c); hMain = CreateWindowW(L"NabbedMain", L"Nabbed", 0, 0, 0, 0, 0, nullptr, nullptr, hi, nullptr);
  taskbarMsg = RegisterWindowMessageW(L"TaskbarCreated"); tray = {sizeof tray}; tray.hWnd = hMain; tray.uID = 1; tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP; tray.uCallbackMessage = WM_APP_TRAY; tray.hIcon = (HICON)LoadImageW(hi, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0); wcscpy(tray.szTip, L"Nabbed"); Shell_NotifyIconW(NIM_ADD, &tray);
  { wchar_t b[MAX_PATH]; GetModuleFileNameW(nullptr, b, MAX_PATH); HKEY k; if (RegCreateKeyW(HKEY_CURRENT_USER, L"Software\\Nabbed", &k) == ERROR_SUCCESS) { RegSetValueExW(k, L"Path", 0, REG_SZ, (BYTE*)b, DWORD(wcslen(b) * 2 + 2)); RegCloseKey(k); } }
  library::hotkeys(); engine::start(); feeds::start(); SetTimer(hMain, 11, 500, nullptr); if (cfg.autostart && wcsstr(cmd, L"--after")) saveSettings(); SetTimer(hMain, 12, 20000, nullptr); if (!wcsstr(cmd, L"--quiet")) library::open(); else SetTimer(hMain, 9, 4000, nullptr); MSG m; for (bool run = true; run;) {                        // while something in the window is moving, draw in step with the screen; otherwise sleep
    if (library::busy()) { while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { if (m.message == WM_QUIT) { run = false; break; } TranslateMessage(&m); DispatchMessageW(&m); } if (run && library::busy()) { int64_t t = now100(); library::frame(); if (now100() - t < 30000) MsgWaitForMultipleObjects(0, nullptr, FALSE, 4, QS_ALLINPUT); } }
    else if (GetMessageW(&m, nullptr, 0, 0) > 0) { TranslateMessage(&m); DispatchMessageW(&m); } else run = false; } feeds::stop(); engine::stop(); ExitProcess(0);
}
