// Just enough JSON to read live match data: find a value by path, walk an array. Never throws, never recurses into bad input.
#pragma once
#include <cstdlib>
#include <string>
#include <vector>
namespace js {
inline size_t skip(const std::string& s, size_t i) {       // index just past the value starting at i
  while (i < s.size() && strchr(" \t\r\n,:", s[i])) i++; if (i >= s.size()) return i; if (s[i] == '"') { for (i++; i < s.size() && s[i] != '"'; i++) if (s[i] == '\\') i++; return std::min(s.size(), i + 1); }
  if (s[i] == '{' || s[i] == '[') { int d = 0; for (; i < s.size(); i++) { if (s[i] == '"') { i = skip(s, i) - 1; continue; } if (s[i] == '{' || s[i] == '[') d++; if (s[i] == '}' || s[i] == ']') if (!--d) return i + 1; } return s.size() + 1; }
  while (i < s.size() && !strchr(",}] \t\r\n", s[i])) i++; return i; }
inline std::string raw(const std::string& s, const std::string& key) {
  size_t i = 0; while (i < s.size() && strchr(" \t\r\n", s[i])) i++; if (i >= s.size() || s[i] != '{') return ""; i++;
  for (;;) { while (i < s.size() && strchr(" \t\r\n,", s[i])) i++; if (i >= s.size() || s[i] != '"') return ""; size_t e = skip(s, i); std::string k = s.substr(i + 1, e - i - 2); i = e; while (i < s.size() && strchr(" \t\r\n:", s[i])) i++; e = skip(s, i); if (k == key) return s.substr(i, std::min(e, s.size()) - i); if (e <= i) return ""; i = e; } }
inline std::string text(const std::string& v) { if (v.empty() || v[0] != '"') return v; std::string o; for (size_t i = 1; i + 1 < v.size(); i++) { if (v[i] != '\\') { o += v[i]; continue; } char c = v[++i]; if (c == 'n') o += '\n'; else if (c == 't') o += '\t'; else if (c == 'r') o += '\r'; else if (c == 'u' && i + 4 < v.size()) { unsigned u = strtoul(v.substr(i + 1, 4).c_str(), nullptr, 16); i += 4; if (u < 128) o += char(u); else if (u < 2048) { o += char(192 | u >> 6); o += char(128 | (u & 63)); } else { o += char(224 | u >> 12); o += char(128 | (u >> 6 & 63)); o += char(128 | (u & 63)); } } else o += c; } return o; }
inline std::string at(const std::string& s, const char* path) { std::string v = s, p = path; size_t a = 0; while (a < p.size()) { size_t b = p.find('.', a); if (b == std::string::npos) b = p.size(); v = raw(v, p.substr(a, b - a)); a = b + 1; } return v; }
inline std::string str(const std::string& s, const char* path) { return text(at(s, path)); }
inline int num(const std::string& s, const char* path, int d = -1) { std::string v = text(at(s, path)); return v.empty() || !(isdigit((unsigned char)v[0]) || v[0] == '-') ? d : atoi(v.c_str()); }
inline std::vector<std::string> list(const std::string& v) { std::vector<std::string> o; if (v.empty() || v[0] != '[') return o; size_t i = 1; for (;;) { while (i < v.size() && strchr(" \t\r\n,", v[i])) i++; if (i >= v.size() || v[i] == ']') return o; size_t e = skip(v, i); if (e <= i || e > v.size()) return o; o.push_back(v.substr(i, e - i)); i = e; } }
}
