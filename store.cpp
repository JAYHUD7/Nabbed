// Which clips are favorites, and keeping the clips folder under the size you chose.
#include "nabbed.h"
#include <set>
namespace store {
static std::mutex m; static std::set<std::wstring> fav; static bool loaded = false;
static std::wstring file() { return dataDir() + L"\\favorites.txt"; }
static void load() { if (loaded) return; loaded = true; std::string u; if (FILE* f = _wfopen(file().c_str(), L"rb")) { char b[4096]; size_t n; while ((n = fread(b, 1, 4096, f)) && u.size() < 4000000) u.append(b, n); fclose(f); } std::wstring w(u.size() + 1, 0); w.resize(MultiByteToWideChar(CP_UTF8, 0, u.data(), int(u.size()), &w[0], int(w.size()))); for (size_t i = 0; i < w.size();) { size_t e = w.find(L'\n', i); if (e == std::wstring::npos) e = w.size(); if (e > i) fav.insert(w.substr(i, e - i)); i = e + 1; } }
static void save() { std::wstring w; for (auto& x : fav) w += x + L"\n"; std::string u(w.size() * 4 + 4, 0); u.resize(WideCharToMultiByte(CP_UTF8, 0, w.c_str(), int(w.size()), &u[0], int(u.size()), nullptr, nullptr)); if (FILE* f = _wfopen(file().c_str(), L"wb")) { fwrite(u.data(), 1, u.size(), f); fclose(f); } }
bool starred(const std::wstring& p) { std::lock_guard<std::mutex> l(m); load(); return fav.count(p) > 0; }
void star(const std::wstring& p, bool on) { std::lock_guard<std::mutex> l(m); load(); if (on ? fav.insert(p).second : fav.erase(p) > 0) save(); }
void renamed(const std::wstring& a, const std::wstring& b, bool folder) { std::lock_guard<std::mutex> l(m); load(); std::set<std::wstring> n; bool any = false; for (auto& x : fav) if (folder ? x.rfind(a, 0) == 0 : x == a) n.insert(b + x.substr(a.size())), any = true; else n.insert(x); if (any) { fav.swap(n); save(); } }
void tidy() {
  if (cfg.limit <= 0) return; std::vector<Item> v; std::vector<std::wstring> p; WIN32_FIND_DATAW d, f; const std::wstring root = clipsDir(); HANDLE h = FindFirstFileW((root + L"\\*").c_str(), &d); if (h == INVALID_HANDLE_VALUE) return;
  do { if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || d.cFileName[0] == L'.') continue; std::wstring dir = root + L"\\" + d.cFileName; HANDLE g = FindFirstFileW((dir + L"\\*").c_str(), &f); if (g == INVALID_HANDLE_VALUE) continue; do { std::wstring x = dir + L"\\" + f.cFileName; if (!ends(x, L".mp4") && !ends(x, L".png")) continue; p.push_back(x); v.push_back({int64_t(f.nFileSizeHigh) << 32 | f.nFileSizeLow, int64_t(uint64_t(f.ftLastWriteTime.dwHighDateTime) << 32 | f.ftLastWriteTime.dwLowDateTime), starred(x) || kind(x) == Made}); } while (FindNextFileW(g, &f)); FindClose(g); } while (FindNextFileW(h, &d)); FindClose(h);
  FILETIME n; GetSystemTimeAsFileTime(&n); std::wstring from; int count = 0; for (size_t i : over(v, int64_t(cfg.limit) * 1000000000ll, int64_t(uint64_t(n.dwHighDateTime) << 32 | n.dwLowDateTime))) { from += p[i]; from.push_back(0); count++; } if (!count) return; from.push_back(0);
  SHFILEOPSTRUCTW o = {nullptr, FO_DELETE, from.c_str(), nullptr, FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_NOERRORUI, FALSE, nullptr, nullptr}; int r = SHFileOperationW(&o); logf("storage limit %d GB: %d old clips to the Recycle Bin, %d", cfg.limit, count, r); }
}
