// What kind of file a name says it is, and which clips go first when the folder is over the size you chose. Plain logic, so it can be tested anywhere.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cwctype>
#include <string>
#include <vector>
namespace store {
enum { Plain, Auto, Long, Shot, Made }; struct Item { int64_t size, at; bool keep; };
inline bool ends(const std::wstring& s, const std::wstring& e) { return s.size() >= e.size() && std::equal(e.begin(), e.end(), s.end() - e.size(), [](wchar_t a, wchar_t b) { return std::towlower(a) == std::towlower(b); }); }   // .MP4 is .mp4
inline bool ours(const std::wstring& path) {              // named by Nabbed: the game's folder, then the game again, then the date and time. Nothing else is ever cleaned up
  const size_t s = path.rfind(L'\\'); if (s == std::wstring::npos || !s) return false; const size_t g = path.rfind(L'\\', s - 1); const std::wstring game = path.substr(g == std::wstring::npos ? 0 : g + 1, s - (g == std::wstring::npos ? 0 : g + 1)), n = path.substr(s + 1); if (game.empty() || n.compare(0, game.size(), game)) return false;
  const std::wstring p = L" 0000-00-00 00.00.00"; if (n.size() < game.size() + p.size()) return false; for (size_t i = 0; i < p.size(); i++) { const wchar_t c = n[game.size() + i]; if (p[i] == L'0' ? c < L'0' || c > L'9' : c != p[i]) return false; } return true; }
inline int kind(const std::wstring& path) {                // told by the name, so it survives copying the folder to another PC
  if (ends(path, L".png")) return Shot; const size_t s = path.rfind(L'\\') + 1, d = path.rfind(L'.'); if (d == std::wstring::npos || d < s) return Plain; std::wstring n = path.substr(s, d - s); if (ends(n, L" auto")) return Auto; if (ends(n, L" recording")) return Long;
  while (!n.empty() && std::iswdigit(n.back())) n.pop_back(); while (!n.empty() && n.back() == L' ') n.pop_back(); return ends(n, L" short") || ends(n, L" edit") || ends(n, L" highlights") || ends(n, L" trim") ? Made : Plain; }
inline std::vector<size_t> over(const std::vector<Item>& v, int64_t limit, int64_t now) {   // what has to go: oldest first, never favorites, finished edits or anything from the last hour
  int64_t sum = 0; for (auto& i : v) sum += i.size; std::vector<size_t> o, r; if (limit <= 0 || sum <= limit) return r; for (size_t i = 0; i < v.size(); i++) if (!v[i].keep && now - v[i].at > 36000000000ll) o.push_back(i);
  std::sort(o.begin(), o.end(), [&](size_t a, size_t b) { return v[a].at < v[b].at; }); for (size_t i : o) { if (sum <= limit) break; sum -= v[i].size; r.push_back(i); } return r; }
}
