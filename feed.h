// Reads a game's kill feed: finds the rows with your name and tells your kills from your deaths.
#pragma once
#include "words.h"
#include <algorithm>
#include <cmath>
namespace feed {
struct Word { std::wstring t; float x, y, w, h; };         // one word the text reader found and where it was
struct Event { double at = 0, last = 0; bool kill = false; std::wstring who; int seen = 0; bool old = false; };   // old: it was already there when the clip began
struct Area { float x0, y0, x1, y1; };                     // where the feed sits, as a share of the screen
inline const Area* areaOf(const std::wstring& game) {      // null: this game's feed isn't known
  static const Area right{.6f, .02f, 1, .36f}, left{0, .5f, .42f, .76f}; std::wstring g = plain(game).t; auto has = [&](const wchar_t* n) { return g.find(plain(n).t) != std::wstring::npos; };
  if (has(L"Counter-Strike")) return &right; if (has(L"Call of Duty")) return &left; return nullptr; }
inline int apart(const std::wstring& a, const std::wstring& b) {   // how many letters differ
  std::vector<int> d(b.size() + 1); for (size_t j = 0; j <= b.size(); j++) d[j] = int(j); for (size_t i = 1; i <= a.size(); i++) { int up = d[0]; d[0] = int(i); for (size_t j = 1; j <= b.size(); j++) { int t = d[j]; d[j] = std::min({d[j] + 1, d[j-1] + 1, up + (a[i-1] != b[j-1])}); up = t; } } return d[b.size()]; }
inline std::vector<std::vector<Word>> rows(std::vector<Word> v) {
  std::sort(v.begin(), v.end(), [](const Word& a, const Word& b) { return a.y + a.h / 2 < b.y + b.h / 2; }); std::vector<std::vector<Word>> r; for (auto& w : v) { if (!r.empty()) { auto& q = r.back().back(); if (std::fabs(q.y + q.h / 2 - w.y - w.h / 2) < .55f * std::max(8.f, std::min(q.h, w.h))) { r.back().push_back(w); continue; } } r.push_back({w}); }
  for (auto& q : r) std::sort(q.begin(), q.end(), [](const Word& a, const Word& b) { return a.x < b.x; }); return r; }
inline int side(const std::vector<Word>& row, const std::wstring& me, std::wstring& who) {   // 1: you got them. -1: they got you. 0: not about you, or only an assist
  struct Tok { std::wstring t; bool tag; }; std::vector<Tok> k; bool in = false; for (auto& w : row) { std::wstring s; auto put = [&](bool tag) { std::wstring p = plain(s).t; if (!p.empty()) k.push_back({p, tag}); s.clear(); }; for (wchar_t c : w.t) { if (c == L'[') { put(in); in = true; } else if (c == L']') { put(in); in = false; } else s += c; } put(in); }
  const std::wstring m = plain(me).t; if (m.size() < 3) return 0; const int slack = m.size() >= 6 ? 1 : 0; int from = -1, to = -1; for (size_t i = 0; i < k.size() && from < 0; i++) { std::wstring s; for (size_t j = i; j < k.size() && s.size() <= m.size(); j++) { s += k[j].t; if (apart(s, m) <= slack) { from = int(i); to = int(j); break; } } } if (from < 0) return 0;
  std::wstring before, after; bool first = true; for (int i = 0; i < int(k.size()); i++) { if (i >= from && i <= to) continue; if (i < from && !k[i].tag && k[i].t.size() > 1) first = false; if (k[i].tag || k[i].t.size() < 2) continue; (i < from ? before : after) += k[i].t; }
  if (first && after.size() >= 2) { who = after; return 1; } if (after.size() < 2 && before.size() >= 2) { who = before; return -1; } return 0; }
struct Log { std::vector<Event> all; bool begun = false;
  void see(double at, const std::vector<Word>& v, const std::wstring& me) { for (auto& r : rows(v)) { std::wstring who; int s = side(r, me, who); if (!s) continue; Event* e = nullptr; for (auto& x : all) if (x.kill == (s > 0) && at - x.last < 2.6 && at > x.last && apart(x.who, who) <= int(std::max(x.who.size(), who.size()) * .45)) { e = &x; break; } if (e) { e->last = at; e->seen++; } else { Event n; n.at = n.last = at; n.kill = s > 0; n.who = who; n.seen = 1; n.old = !begun || at < .6; all.push_back(n); } } begun = true; }
  std::vector<Event> sure(double end) const { std::vector<Event> o; for (auto& x : all) if (!x.old && (x.seen > 1 || end - x.at < .6)) o.push_back(x); return o; } };   // one odd reading isn't enough
}
