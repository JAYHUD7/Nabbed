// Listens to the live match data some games publish on this PC. Only runs while such a game is open and has a trigger switched on.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00
#include <winsock2.h>
#include <ws2tcpip.h>
#include "nabbed.h"
#include <winhttp.h>
#include "words.h"
#include "games.h"
#include "feeds.h"
namespace feeds {
std::atomic<int> heard{0}; static std::atomic<bool> quit{false}; static std::thread th; static const int kPort = 47872;
static std::string narrow(const std::wstring& w) { int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), nullptr, 0, nullptr, nullptr); std::string s(n, 0); WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), &s[0], n, nullptr, nullptr); return s; }
static std::wstring wide(const std::string& s) { int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), nullptr, 0); std::wstring w(n, 0); MultiByteToWideChar(CP_UTF8, 0, s.c_str(), int(s.size()), &w[0], n); return w; }
static std::string slurp(const std::wstring& p) { std::string s; HANDLE h = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return s; DWORD n = GetFileSize(h, nullptr); if (n < 4000000) { s.resize(n); ReadFile(h, &s[0], n, &n, nullptr); s.resize(n); } CloseHandle(h); return s; }
static bool spit(const std::wstring& p, const std::string& s) { HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (h == INVALID_HANDLE_VALUE) return false; DWORD n = 0; bool ok = WriteFile(h, s.data(), DWORD(s.size()), &n, nullptr) && n == s.size(); CloseHandle(h); return ok; }
static std::vector<std::wstring> steamGames(const wchar_t* folder) {      // every Steam library that holds this game
  std::vector<std::wstring> r; wchar_t b[MAX_PATH] = L""; DWORD n = sizeof b; if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, nullptr, b, &n) != ERROR_SUCCESS) return r; std::wstring root = b; for (auto& c : root) if (c == L'/') c = L'\\'; std::vector<std::wstring> libs{root}; std::string v = slurp(root + L"\\steamapps\\libraryfolders.vdf");
  for (size_t i = 0; (i = v.find("\"path\"", i)) != std::string::npos;) { i += 6; size_t a = v.find('"', i), e = a == std::string::npos ? a : v.find('"', a + 1); if (e == std::string::npos) break; std::string p; for (size_t k = a + 1; k < e; k++) { if (v[k] == '\\' && k + 1 < e && v[k+1] == '\\') k++; p += v[k]; } libs.push_back(wide(p)); i = e; }
  for (auto& l : libs) { std::wstring d = l + L"\\steamapps\\common\\" + folder; if (PathFileExistsW(d.c_str()) && std::none_of(r.begin(), r.end(), [&](auto& x) { return !lstrcmpiW(x.c_str(), d.c_str()); })) r.push_back(d); } return r;
}
static std::vector<std::wstring> rocketDirs() { auto r = steamGames(L"rocketleague"); wchar_t b[MAX_PATH]; ExpandEnvironmentStringsW(L"%ProgramData%\\Epic\\EpicGamesLauncher\\Data\\Manifests", b, MAX_PATH); WIN32_FIND_DATAW d; HANDLE h = FindFirstFileW((std::wstring(b) + L"\\*.item").c_str(), &d); if (h != INVALID_HANDLE_VALUE) { do { std::string j = slurp(std::wstring(b) + L"\\" + d.cFileName), p = js::str(j, "InstallLocation"); if (StrStrIA(j.c_str(), "RocketLeague.exe") && !p.empty()) r.push_back(wide(p)); } while (FindNextFileW(h, &d)); FindClose(h); } return r; }
// Switches on a game's own data feed, the way its makers document it. Returns what to tell the player.
std::wstring prepare(int g, bool on) {
  if (g < 0 || !kGames[g].feed) return L""; const Feed f = kGames[g].feed; char url[64]; snprintf(url, 64, "http://127.0.0.1:%d", kPort);
  if (f == League) return L"Works by itself. Nothing to set up.";
  if (f == CS2 || f == Dota) { const bool d = f == Dota; auto dirs = steamGames(d ? L"dota 2 beta" : L"Counter-Strike Global Offensive"); bool ok = false; for (auto& r : dirs) { std::wstring dir = r + (d ? L"\\game\\dota\\cfg\\gamestate_integration" : L"\\game\\csgo\\cfg"), p = dir + L"\\gamestate_integration_nabbed.cfg"; DeleteFileW((dir + L"\\gamestate_integration_hush.cfg").c_str()); if (!on) { DeleteFileW(p.c_str()); continue; } SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
        std::string c = std::string("\"Nabbed\"\r\n{\r\n \"uri\" \"") + url + "\"\r\n \"timeout\" \"2.0\"\r\n \"buffer\" \"0.1\"\r\n \"throttle\" \"0.2\"\r\n \"heartbeat\" \"20.0\"\r\n \"data\"\r\n {\r\n  \"provider\" \"1\"\r\n  \"map\" \"1\"\r\n  \"player_id\" \"1\"\r\n  \"player\" \"1\"\r\n  \"player_state\" \"1\"\r\n  \"player_match_stats\" \"1\"\r\n" + (d ? "" : "  \"player_weapons\" \"1\"\r\n  \"round\" \"1\"\r\n") + " }\r\n}\r\n"; ok |= slurp(p) == c || spit(p, c); }
    if (!on) return L""; if (dirs.empty()) return L"Couldn't find the game in your Steam library."; if (!ok) return L"Couldn't write the setup file in the game folder."; return d ? L"Last step: in Steam, add -gamestateintegration to Dota's launch options, then restart it." : L"Ready. Restart the game once if it's open."; }
  bool ok = false; auto dirs = rocketDirs(); for (auto& r : dirs) { std::wstring c = r + L"\\TAGame\\Config\\", p = c + L"TAStatsAPI.ini"; if (!PathFileExistsW(p.c_str())) p = c + L"DefaultStatsAPI.ini"; const wchar_t* s = L"TAGame.MatchStatsExporter_TA"; wchar_t v[32] = L""; GetPrivateProfileStringW(s, L"PacketSendRate", L"0", v, 32, p.c_str()); if (wcstod(v, nullptr) > 0) { ok = true; continue; } if (on) ok |= WritePrivateProfileStringW(s, L"PacketSendRate", L"2", p.c_str()) != 0; }
  if (!on) return L""; return dirs.empty() ? L"Couldn't find Rocket League on this PC." : !ok ? L"Couldn't change the game's settings file." : L"Ready. Restart the game once if it's open.";
}
static Feeds core; static int cur = -1;
static void tell(int i, const wchar_t* name, double back) { if (cur < 0 || !(engine::triggers(kGames[cur].id) >> i & 1)) return; engine::moment(name, kGames[cur].t[i].wait, back); }
static std::string get(HINTERNET c, const wchar_t* path) { std::string o; HINTERNET r = WinHttpOpenRequest(c, L"GET", path, nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE); if (!r) return o; DWORD f = SECURITY_FLAG_IGNORE_UNKNOWN_CA | SECURITY_FLAG_IGNORE_CERT_CN_INVALID | SECURITY_FLAG_IGNORE_CERT_DATE_INVALID | SECURITY_FLAG_IGNORE_CERT_WRONG_USAGE; WinHttpSetOption(r, WINHTTP_OPTION_SECURITY_FLAGS, &f, sizeof f);   // only ever this PC: the game signs its own local data
  if (WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr)) { DWORD n; char b[8192]; while (WinHttpReadData(r, b, sizeof b, &n) && n && o.size() < 4000000) o.append(b, n); } WinHttpCloseHandle(r); return o; }
static bool live(int g) { return !quit && engine::playing() == g && engine::triggers(kGames[g].id); }
static void clock_() { core.now = now100() / 1e7; }
static void serve(int g) {
  SOCKET s = socket(AF_INET, SOCK_STREAM, 0); sockaddr_in a = {}; a.sin_family = AF_INET; a.sin_port = htons(kPort); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); if (bind(s, (sockaddr*)&a, sizeof a) || listen(s, 8)) { logf("live data port busy"); closesocket(s); Sleep(5000); return; } logf("waiting for live data from %s", kGames[g].id); bool said = false;
  while (live(g)) { fd_set f; FD_ZERO(&f); FD_SET(s, &f); timeval t = {0, 500000}; if (select(0, &f, nullptr, nullptr, &t) <= 0) continue; SOCKET c = accept(s, nullptr, nullptr); if (c == INVALID_SOCKET) continue; DWORD to = 800; setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, (char*)&to, sizeof to); std::string b; char q[16384]; size_t body = 0, want = 0;
    for (;;) { int n = recv(c, q, sizeof q, 0); if (n <= 0) break; b.append(q, n); if (!body) { size_t h = b.find("\r\n\r\n"); if (h != std::string::npos) { body = h + 4; for (size_t i = 0; i < h;) { if (!_strnicmp(b.c_str() + i, "content-length:", 15)) want = strtoul(b.c_str() + i + 15, nullptr, 10); size_t e = b.find("\r\n", i); if (e == std::string::npos) break; i = e + 2; } } } if ((body && b.size() >= body + want) || b.size() > 4000000) break; }
    send(c, "HTTP/1.1 200 OK\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", 57, 0); shutdown(c, SD_SEND); closesocket(c); if (!body) continue; heard++; if (!said) { said = true; logf("live data is arriving"); } clock_(); std::string j = b.substr(body); if (kGames[g].feed == CS2) core.cs2(j); else core.dota(j); } closesocket(s);
}
static void poll(int g) {
  HINTERNET s = WinHttpOpen(L"Nabbed", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0), c = WinHttpConnect(s, L"127.0.0.1", 2999, 0); WinHttpSetTimeouts(s, 800, 800, 800, 800); std::string me; bool said = false;
  while (live(g)) { std::string j = get(c, L"/liveclientdata/eventdata"); if (js::at(j, "Events").empty()) { if (said) core.reset(); said = false; me.clear(); for (int i = 0; i < 6 && live(g); i++) Sleep(500); continue; } if (me.empty()) me = js::text(get(c, L"/liveclientdata/activeplayername")); heard++; if (!said) { said = true; logf("live data is arriving"); } clock_(); core.league(j, me); for (int i = 0; i < 2 && live(g); i++) Sleep(400); }
  WinHttpCloseHandle(c); WinHttpCloseHandle(s);
}
static void stream(int g) {
  DWORD id = 0, n = sizeof id; if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam\\ActiveProcess", L"ActiveUser", RRF_RT_REG_DWORD, nullptr, &id, &n) == ERROR_SUCCESS && id) core.myId = std::to_string(76561197960265728ull + id);
  SOCKET s = socket(AF_INET, SOCK_STREAM, 0); sockaddr_in a = {}; a.sin_family = AF_INET; a.sin_port = htons(49123); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); if (connect(s, (sockaddr*)&a, sizeof a)) { closesocket(s); for (int i = 0; i < 6 && live(g); i++) Sleep(500); return; } logf("live data is arriving"); DWORD to = 500; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char*)&to, sizeof to); std::string b, m; char q[16384];
  while (live(g)) { core.me = narrow(engine::nameIn(g)); int k = recv(s, q, sizeof q, 0); if (k == 0 || (k < 0 && WSAGetLastError() != WSAETIMEDOUT)) break; if (k < 0) continue; heard++; b.append(q, k); clock_(); while (Feeds::next(b, m)) core.rocket(m); } closesocket(s);
}
static void loop() { WSADATA w; WSAStartup(MAKEWORD(2, 2), &w); core.hit = tell; for (int g = 0; g < kGameCount; g++) if ((kGames[g].feed == CS2 || kGames[g].feed == Dota) && engine::triggers(kGames[g].id)) prepare(g, true);   // brings older setup files up to date
  while (!quit) { int g = engine::playing(); if (g < 0 || !kGames[g].feed || !engine::triggers(kGames[g].id)) { cur = -1; Sleep(500); continue; } if (cur != g) { cur = g; core.reset(); } if (kGames[g].feed == League) poll(g); else if (kGames[g].feed == Rocket) stream(g); else serve(g); } WSACleanup(); }
void start() { th = std::thread(loop); } void stop() { quit = true; th.join(); }
}
