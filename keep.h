// What kind of file a name says it is, and which clips go first when the folder is over the size you chose. Plain logic, so it can be tested anywhere.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cwctype>
#include <string>
#include <vector>
namespace store {
enum { Plain, Auto, Long, Shot, Made }; struct Item { int64_t size, at; bool keep; };
inline bool ends(const std::wstring& s, const std::wstring& e) { return s.size() >= e.size() && s.compare(s.size() - e.size(), e.size(), e) == 0; }
inline int kind(const std::wstring& path) {                // told by the name, so it survives copying the folder to another PC
  if (ends(path, L".png")) return Shot; const size_t s = path.rfind(L'\\') + 1, d = path.rfind(L'.'); if (d == std::wstring::npos || d < s) return Plain; std::wstring n = path.substr(s, d - s); if (ends(n, L" auto")) return Auto; if (ends(n, L" recording")) return Long;
  while (!n.empty() && std::iswdigit(n.back())) n.pop_back(); while (!n.empty() && n.back() == L' ') n.pop_back(); return ends(n, L" short") || ends(n, L" edit") || ends(n, L" highlights") || ends(n, L" trim") ? Made : Plain; }
inline std::vector<size_t> over(const std::vector<Item>& v, int64_t limit, int64_t now) {   // what has to go: oldest first, never favorites, finished edits or anything from the last hour
  int64_t sum = 0; for (auto& i : v) sum += i.size; std::vector<size_t> o, r; if (limit <= 0 || sum <= limit) return r; for (size_t i = 0; i < v.size(); i++) if (!v[i].keep && now - v[i].at > 36000000000ll) o.push_back(i);
  std::sort(o.begin(), o.end(), [&](size_t a, size_t b) { return v[a].at < v[b].at; }); for (size_t i : o) { if (sum <= limit) break; sum -= v[i].size; r.push_back(i); } return r; }
}
