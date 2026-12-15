// Posting to a Discord channel through a webhook: a private link you make in your own server. Nothing goes anywhere else.
#pragma once
#include <algorithm>
#include <cctype>
#include <string>
namespace share {
inline std::string link(const std::wstring& pasted) {      // the link in a tidy form, or nothing when it isn't a Discord webhook
  std::string s; for (wchar_t c : pasted) { if (c == L' ' || c == L'\r' || c == L'\n' || c == L'\t' || c == L'"' || c == L'<' || c == L'>') continue; if (c < 33 || c > 126) return ""; s += char(c); } if (s.compare(0, 8, "https://")) return ""; const size_t h = s.find('/', 8); if (h == std::string::npos) return ""; const std::string host = s.substr(8, h - 8); if (host != "discord.com" && host != "ptb.discord.com" && host != "canary.discord.com" && host != "discordapp.com") return "";
  std::string p = s.substr(h); p = p.substr(0, p.find_first_of("?#")); if (!p.compare(0, 6, "/api/v")) { const size_t e = p.find('/', 6); if (e == std::string::npos || e == 6 || p.find_first_not_of("0123456789", 6) != e) return ""; p = "/api" + p.substr(e); } if (p.compare(0, 14, "/api/webhooks/")) return ""; const size_t t = p.find('/', 14); if (t == std::string::npos || t < 24 || p.find_first_not_of("0123456789", 14) != t) return ""; while (!p.empty() && p.back() == '/') p.pop_back(); if (p.size() < t + 31) return ""; for (size_t i = t + 1; i < p.size(); i++) if (!isalnum((unsigned char)p[i]) && p[i] != '-' && p[i] != '_') return ""; return "https://discord.com" + p; }
inline std::string fileName(const std::string& utf8) { std::string o; for (char c : utf8) o += c == '"' || c == '\\' || (unsigned char)c < 32 ? '_' : c; return o.empty() ? "clip.mp4" : o; }
inline std::string before(const std::string& edge, const std::string& name, const char* type) { return "--" + edge + "\r\nContent-Disposition: form-data; name=\"payload_json\"\r\nContent-Type: application/json\r\n\r\n{\"allowed_mentions\":{\"parse\":[]}}\r\n--" + edge + "\r\nContent-Disposition: form-data; name=\"files[0]\"; filename=\"" + fileName(name) + "\"\r\nContent-Type: " + type + "\r\n\r\n"; }
inline std::string after(const std::string& edge) { return "\r\n--" + edge + "--\r\n"; }
enum { Sent, TooBig, Gone, Offline, Busy, Failed };        // Gone: the webhook was deleted
}
