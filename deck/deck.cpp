// Stream Deck plugin for Nabbed. Sleeps until a key is pressed, checks status once a second, uses about as much memory as a tray icon.
#ifndef UNICODE
#define UNICODE
#endif
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shellapi.h>
#include <winhttp.h>
#include <map>
#include <mutex>
#include <string>
static HINTERNET ws; static std::mutex mx; static std::map<std::string, std::string> keys;   // context -> action
static const UINT CMD = WM_APP + 10, STATUS = WM_APP + 11; static int last = -2; static int forced = 0;
static void send(const std::string& s) { std::lock_guard<std::mutex> l(mx); WinHttpWebSocketSend(ws, WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, (void*)s.data(), (DWORD)s.size()); }
static void ev(const char* e, const std::string& c, const std::string& payload = "") { send(std::string("{\"event\":\"") + e + "\",\"context\":\"" + c + "\"" + (payload.empty() ? "" : ",\"payload\":" + payload) + "}"); }
static std::string get(const std::string& j, const char* k) { std::string q = std::string("\"") + k + "\""; size_t p = j.find(q); if (p == std::string::npos) return ""; p = j.find_first_not_of(" \t\r\n:", p + q.size()); if (p == std::string::npos || j[p] != '"') return ""; size_t e = j.find('"', ++p); return e == std::string::npos ? "" : j.substr(p, e - p); }
static LRESULT ask(UINT m, WPARAM w) { HWND h = FindWindowW(L"NabbedMain", nullptr); DWORD_PTR r = 0; if (!h || !SendMessageTimeoutW(h, m, w, 0, SMTO_ABORTIFHUNG, 400, &r)) return 0; return (LRESULT)r; }
static void launch() { wchar_t p[MAX_PATH]; DWORD n = sizeof p; if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Nabbed", L"Path", RRF_RT_REG_SZ, nullptr, p, &n) == ERROR_SUCCESS) ShellExecuteW(nullptr, L"open", p, nullptr, nullptr, SW_SHOWNORMAL); }
static bool is(const std::string& a, const char* s) { std::string t = std::string(".") + s; return a.size() > t.size() && !a.compare(a.size() - t.size(), t.size(), t); }
static std::mutex km;
static void update(bool force) {
  int s = (int)ask(STATUS, 0); std::map<std::string, std::string> k; { std::lock_guard<std::mutex> l(km); k = keys; } if (k.empty()) { last = s; return; } bool clip = last > 0 && s > 0 && ((s ^ last) & 0xFF00);
  if (s != last || force) for (auto& x : k) { int st; if (is(x.second, "pause")) st = (s & 2) ? 1 : 0; else if (is(x.second, "replay")) st = (s & 1) && !(s & 4) ? 0 : 1; else if (is(x.second, "record")) st = (s & 8) ? 1 : 0; else if (is(x.second, "save") || is(x.second, "shot")) st = (s & 1) ? 0 : 1; else continue; ev("setState", x.first, std::string("{\"state\":") + char('0' + st) + "}"); if (clip && is(x.second, "save")) ev("showOk", x.first); } last = s;
}
static DWORD WINAPI ticker(void*) { for (;;) { Sleep(1000); update(false); } }
int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
  int n; LPWSTR* a = CommandLineToArgvW(GetCommandLineW(), &n); int port = 0; std::string uuid, reg; auto nar = [](const wchar_t* w) { std::string s; while (*w) s += char(*w++); return s; };
  for (int i = 1; i + 1 < n; i++) { if (!lstrcmpW(a[i], L"-port")) port = _wtoi(a[i+1]); if (!lstrcmpW(a[i], L"-pluginUUID")) uuid = nar(a[i+1]); if (!lstrcmpW(a[i], L"-registerEvent")) reg = nar(a[i+1]); } if (!port) return 1;
  HINTERNET s = WinHttpOpen(L"Nabbed", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0), c = WinHttpConnect(s, L"127.0.0.1", (INTERNET_PORT)port, 0), r = WinHttpOpenRequest(c, L"GET", L"/", nullptr, nullptr, nullptr, 0);
  WinHttpSetTimeouts(s, 0, 5000, 5000, 0); WinHttpSetTimeouts(r, 0, 5000, 5000, 0); if (!WinHttpSetOption(r, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0) || !WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0) || !WinHttpReceiveResponse(r, nullptr)) return 2; ws = WinHttpWebSocketCompleteUpgrade(r, 0); if (!ws) return 3; WinHttpCloseHandle(r);
  send("{\"event\":\"" + reg + "\",\"uuid\":\"" + uuid + "\"}"); CreateThread(nullptr, 0, ticker, nullptr, 0, nullptr); std::string msg; char buf[8192];
  for (;;) { DWORD got = 0; WINHTTP_WEB_SOCKET_BUFFER_TYPE t; if (WinHttpWebSocketReceive(ws, buf, sizeof buf, &got, &t) != NO_ERROR || t == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE) break; msg.append(buf, got); if (t == WINHTTP_WEB_SOCKET_UTF8_FRAGMENT_BUFFER_TYPE || t == WINHTTP_WEB_SOCKET_BINARY_FRAGMENT_BUFFER_TYPE) continue;
    std::string m; m.swap(msg); std::string e = get(m, "event"), x = get(m, "context"), ac = get(m, "action"); if (e == "willAppear") { { std::lock_guard<std::mutex> l(km); keys[x] = ac; } update(true); } else if (e == "willDisappear") { std::lock_guard<std::mutex> l(km); keys.erase(x); }
    else if (e == "keyDown") { int cmd = is(ac, "save") ? 1 : is(ac, "replay") ? 2 : is(ac, "pause") ? 3 : is(ac, "record") ? 5 : is(ac, "shot") ? 6 : 4; LRESULT q = ask(CMD, cmd); if (cmd == 4 && !q) launch(); else if (q != 1) ev("showAlert", x); } else if (e == "keyUp") update(true); }
  return 0;
}
