// The editing craft. The AI only sets a few plain controls (which moments, how much lead-in, slow-mo or not); this turns them into clean cuts the way a good editor would.
#pragma once
#include "ask.h"
namespace craft {
struct Moment { double t = 0; std::string kind, note; bool sure = false; };   // sure: read off the kill feed, not guessed from a still
struct Knobs {
  std::vector<int> pick; int start = -1, end = -1;           // moments by number; none picked means the best run of kills
  double lead = 1.5, tail = 1.0;                             // seconds before the first moment and after the last
  int length = 0;                                            // the longest the edit may be, 0 for as long as the action needs
  bool whole = false, gaps = true, death = false, fade = true;
  int slow = 1, zoom = 0;                                    // 0 none, 1 the last kill, 2 every kill
  double slowSpeed = .4, zoomBy = 1.3; std::string hook, extra;   // extra: captions, tone, shape, split and volumes, passed through as JSON
};
inline bool killish(const std::string& k) { return k == "kill" || k == "multikill" || k == "headshot"; }
// Puts the kill feed's kills and deaths together with what the AI saw. The feed wins: a kill the AI thinks it saw is dropped when the feed found kills and this isn't one of them.
inline std::vector<Moment> merge(const std::vector<double>& kills, const std::vector<double>& deaths, std::vector<Moment> seen, double secs) {
  std::vector<Moment> v; for (double t : kills) v.push_back({t, "kill", "", true}); for (double t : deaths) v.push_back({t, "death", "", true});
  std::sort(seen.begin(), seen.end(), [](const Moment& a, const Moment& b) { return a.t < b.t; });
  for (auto& e : seen) { if (!(e.t >= 0 && e.t <= secs + .5) || e.kind == "dull" || e.kind == "other") continue; Moment* close = nullptr; for (auto& x : v) if (std::fabs(x.t - e.t) < (killish(e.kind) && killish(x.kind) ? 1.2 : e.kind == x.kind ? 2.0 : 0) ) close = &x;
    if (close) { if (close->note.empty()) close->note = e.note; if (e.kind == "multikill" || e.kind == "headshot") close->kind = close->sure ? close->kind : e.kind; continue; }
    if (killish(e.kind) && !kills.empty()) continue; if (killish(e.kind) && !v.empty() && killish(v.back().kind) && !v.back().sure && e.t - v.back().t < 1.6) { if (e.kind != "kill") v.back().kind = e.kind; continue; } if (e.kind == "death" && !deaths.empty()) continue; v.push_back(e); }   // a kill right after an unsure kill is the same popup seen again
  std::sort(v.begin(), v.end(), [](const Moment& a, const Moment& b) { return a.t < b.t; }); if (v.size() > 120) v.resize(120); return v; }
inline std::string list(const std::vector<Moment>& v) {      // for the AI: numbered, so it can point at them
  std::string o; char b[80]; int k = 0; for (size_t i = 0; i < v.size(); i++) { if (killish(v[i].kind)) k++; std::snprintf(b, 80, "#%d at %.1f s: %s", int(i), v[i].t, v[i].kind.c_str()); o += b; if (killish(v[i].kind)) o += " (kill " + std::to_string(k) + ")"; if (!v[i].note.empty()) o += " - " + v[i].note; o += v[i].sure ? " [kill feed]\n" : "\n"; } return o.empty() ? "(nothing found)\n" : o; }

struct Cut { std::string plan; std::wstring said; double secs = 0; };
inline Cut build(const std::vector<Moment>& v, double secs, const Knobs& k) {
  Cut c; std::vector<double> at; std::vector<double> kills;  // the moments the edit is about
  auto ok = [&](int i) { return i >= 0 && i < int(v.size()); };
  if (!k.whole) {
    if (!k.pick.empty()) { for (int i : k.pick) if (ok(i)) at.push_back(v[i].t); }
    else if (ok(k.start) || ok(k.end)) { const double a = ok(k.start) ? v[k.start].t : 0, z = ok(k.end) ? v[k.end].t : 1e9; for (auto& m : v) if (killish(m.kind) && m.t >= a - .01 && m.t <= z + .01) at.push_back(m.t); if (ok(k.start)) at.push_back(a); if (ok(k.end)) at.push_back(z); }
    else {                                                    // the best run of kills: most kills, close together, later ones win a tie
      std::vector<const Moment*> ks; for (auto& m : v) if (killish(m.kind)) ks.push_back(&m); struct Run { size_t i, j; double s; }; std::vector<Run> runs;
      for (size_t i = 0; i < ks.size();) { size_t j = i; while (j + 1 < ks.size() && ks[j + 1]->t - ks[j]->t <= 8) j++; double s = 0; for (size_t q = i; q <= j; q++) s += 1 + (ks[q]->kind != "kill" ? .5 : 0) + (ks[q]->sure ? .2 : 0); runs.push_back({i, j, s}); i = j + 1; }
      std::vector<Run> use; if (!runs.empty()) { Run best = runs[0]; for (auto& r : runs) if (r.s >= best.s) best = r; if (secs > 75) { for (auto& r : runs) if (r.s >= 1.9 || (r.i == best.i)) use.push_back(r); } else use.push_back(best); }   // a long clip becomes a montage of every run of two or more kills
      const double most = k.length > 0 ? k.length : 60; auto span = [&](const Run& r) { return ks[r.j]->t - ks[r.i]->t + 3.5; }; for (;;) { double t = 0; for (auto& r : use) t += span(r); if (t <= most || use.size() < 2) break; size_t lo = 0; for (size_t q = 1; q < use.size(); q++) if (use[q].s < use[lo].s) lo = q; use.erase(use.begin() + lo); }   // too long: drop the weakest runs
      for (auto& r : use) for (size_t q = r.i; q <= r.j; q++) at.push_back(ks[q]->t);
      if (use.empty()) for (auto& m : v) if (m.kind == "funny" || m.kind == "clutch") at.push_back(m.t); } }
  std::sort(at.begin(), at.end()); at.erase(std::unique(at.begin(), at.end(), [](double a, double b) { return std::fabs(a - b) < .3; }), at.end());
  for (double t : at) for (auto& m : v) if (std::fabs(m.t - t) < .05 && killish(m.kind)) { kills.push_back(t); break; }
  std::vector<std::pair<double, double>> r; const double least = std::min(6., secs);
  if (k.whole || at.empty()) { if (k.whole || secs <= 14) r.push_back({0, secs}); else r.push_back({std::max(0., secs - 12), secs}); }
  else {
    double lead = std::clamp(k.lead, 0., 8.), tail = std::clamp(k.tail, 0., ok(k.end) ? .6 : 5.);   // ending on a moment means right after it
    auto make = [&](const std::vector<double>& a) { std::vector<std::pair<double, double>> o; double from = a[0] - lead; for (size_t i = 0; i + 1 < a.size(); i++) if (k.gaps && a[i + 1] - a[i] > 4.5) { o.push_back({from, a[i] + 1.2}); from = a[i + 1] - 1.6; } double to = a.back() + tail;
      if (!k.death) for (auto& m : v) if (m.kind == "death" && m.t > a.back() - .2 && m.t < to + .3) { to = std::max(a.back() + .35, m.t - .45); break; }   // don't show the death unless asked
      if (k.death) for (auto& m : v) if (m.kind == "death" && m.t > a.back() && m.t < a.back() + 6) { to = std::max(to, m.t + 1.2); break; }
      o.push_back({from, to}); for (auto& x : o) x.first = std::clamp(x.first, 0., secs), x.second = std::clamp(x.second, 0., secs); return o; };
    auto total = [](const std::vector<std::pair<double, double>>& o) { double s = 0; for (auto& x : o) s += x.second - x.first; return s; };
    std::vector<double> a = at; r = make(a);
    if (k.length > 0) { while (total(r) > k.length + .2 && a.size() > 1) { a.erase(a.begin()); r = make(a); } if (total(r) > k.length + .2) { lead = std::min(lead, .8); tail = std::min(tail, .6); r = make(a); } if (total(r) > k.length + .2) r.front().first = std::min(r.front().second - .5, r.front().first + (total(r) - k.length)); }
    if (total(r) < least - .05) { double want = least - total(r), back = std::min(want, r.front().first); r.front().first -= back; want -= back; r.back().second = std::min(secs, r.back().second + want); } }
  double kept = 0; for (auto& x : r) kept += x.second - x.first; c.secs = kept;
  auto num = [](double x) { char b[24]; std::snprintf(b, 24, "%.2f", x); return std::string(b); };
  std::string o = "{\"keep\":["; for (size_t i = 0; i < r.size(); i++) o += std::string(i ? "," : "") + "{\"from\":" + num(r[i].first) + ",\"to\":" + num(r[i].second) + "}"; o += "],\"slow\":[";
  std::vector<double> sl; if (k.slow == 1 && !kills.empty()) sl.push_back(kills.back()); if (k.slow == 2) for (size_t i = kills.size(); i-- > 0 && sl.size() < 2;) sl.push_back(kills[i]);
  for (size_t i = 0; i < sl.size(); i++) o += std::string(i ? "," : "") + "{\"at\":" + num(sl[i]) + ",\"low\":" + num(std::clamp(k.slowSpeed, .25, .8)) + ",\"hold\":0.5}"; o += "],\"zoom\":[";
  std::vector<double> zo; if (k.zoom == 1 && !kills.empty()) zo.push_back(kills.back()); if (k.zoom == 2) for (size_t i = kills.size(); i-- > 0 && zo.size() < 3;) zo.push_back(kills[i]);
  for (size_t i = 0; i < zo.size(); i++) o += std::string(i ? "," : "") + "{\"at\":" + num(std::max(0., zo[i] - .25)) + ",\"zoom\":" + num(std::clamp(k.zoomBy, 1.1, 2.)) + ",\"hold\":0.8}";
  std::string hook = k.hook; { std::string up; for (char ch : hook) up += char(toupper((unsigned char)ch)); const size_t d = hook.find_first_of("0123456789"); if (d != std::string::npos && up.find("KILL") != std::string::npos) { size_t e = d; while (e < hook.size() && isdigit((unsigned char)hook[e])) e++; if (kills.size() < 2) hook.clear(); else hook = hook.substr(0, d) + std::to_string(kills.size()) + hook.substr(e); } }   // a kill count in the title always matches the edit
  o += "],\"hook\":" + ask::quote(hook) + ",\"fade_out\":" + (k.fade ? "true" : "false") + k.extra;
  // what it did, said plainly and truthfully, from the cuts themselves
  wchar_t b[200]; std::wstring s; const int nk = int(kills.size());
  if (k.whole) s = L"Kept the whole clip"; else if (at.empty()) s = L"No kills found, so I kept the last moments"; else if (nk) { swprintf(b, 200, L"Kept %d kill%ls", nk, nk == 1 ? L"" : L"s"); s = b; } else s = L"Kept the big moment";
  swprintf(b, 200, L" (%.1f s", kept); s += b; if (r.size() > 1) { swprintf(b, 200, L", %d pieces with the slow parts cut", int(r.size())); s += b; } s += L")";
  if (!sl.empty()) s += sl.size() == 1 ? L", slow-mo on the last kill" : L", slow-mo on the last two kills"; if (!zo.empty()) s += zo.size() == 1 ? L", zoom on the last kill" : L", zoom on each kill";
  if (!hook.empty()) s += L", title \x201C" + ask::wide(hook) + L"\x201D"; c.said = s + L"."; o += ",\"say\":" + ask::quote(ask::narrow(c.said)) + "}"; c.plan = o; return c; }

// ---------- the controls, as the AI sees and sends them ----------
static const char* const kLengths[] = {"fit", "10", "15", "20", "30", "60"}; static const int kLengthSecs[] = {0, 10, 15, 20, 30, 60};
static const char* const kAmount[] = {"none", "last kill", "every kill"}; static const char* const kSpeeds[] = {"0.25", "0.4", "0.6"};
inline std::string schema() {
  auto e = [](const char* const* v, int n) { std::string o = "{\"type\":\"string\",\"enum\":["; for (int i = 0; i < n; i++) o += (i ? ",\"" : "\"") + std::string(v[i]) + "\""; return o + "]}"; };
  const std::string id = "{\"type\":\"integer\",\"minimum\":-1,\"maximum\":119}", yes = "{\"type\":\"boolean\"}";
  return "{\"type\":\"object\",\"properties\":{\"think\":{\"type\":\"string\",\"maxLength\":900},\"moments\":{\"type\":\"array\",\"maxItems\":30,\"items\":{\"type\":\"integer\",\"minimum\":0,\"maximum\":119}},\"start_at\":" + id + ",\"end_at\":" + id +
    ",\"lead_in\":{\"type\":\"number\",\"minimum\":0,\"maximum\":8},\"after\":{\"type\":\"number\",\"minimum\":0,\"maximum\":5},\"longest\":" + e(kLengths, 6) + ",\"whole_clip\":" + yes + ",\"cut_slow_parts\":" + yes + ",\"show_death\":" + yes +
    ",\"slow_mo\":" + e(kAmount, 3) + ",\"slow_speed\":" + e(kSpeeds, 3) + ",\"zoom\":" + e(kAmount, 3) + ",\"zoom_amount\":{\"type\":\"number\",\"minimum\":1.1,\"maximum\":2},\"title\":{\"type\":\"string\",\"maxLength\":40},\"fade_out\":" + yes +
    ",\"tone\":" + e(ask::kToneNames, cut::kTones) + ",\"shape\":" + e(ask::kShapeNames, 3) + ",\"split\":" + yes + ",\"music_volume\":{\"type\":\"number\",\"minimum\":0,\"maximum\":1.5},\"game_volume\":{\"type\":\"number\",\"minimum\":0,\"maximum\":2}},"
    "\"required\":[\"think\",\"moments\",\"start_at\",\"end_at\",\"lead_in\",\"after\",\"longest\",\"whole_clip\",\"cut_slow_parts\",\"show_death\",\"slow_mo\",\"slow_speed\",\"zoom\",\"zoom_amount\",\"title\",\"fade_out\"],\"additionalProperties\":false}"; }
inline std::string show(const Knobs& k) {                   // the controls as JSON, in the same shape as the schema
  auto num = [](double x) { char b[24]; std::snprintf(b, 24, "%g", std::round(x * 100) / 100); return std::string(b); };
  std::string m = "["; for (size_t i = 0; i < k.pick.size(); i++) m += (i ? "," : "") + std::to_string(k.pick[i]); m += "]"; int L = 0; for (int i = 0; i < 6; i++) if (kLengthSecs[i] == k.length) L = i;
  const int sp = k.slowSpeed < .3 ? 0 : k.slowSpeed < .5 ? 1 : 2;
  return "{\"moments\":" + m + ",\"start_at\":" + std::to_string(k.start) + ",\"end_at\":" + std::to_string(k.end) + ",\"lead_in\":" + num(k.lead) + ",\"after\":" + num(k.tail) + ",\"longest\":\"" + kLengths[L] + "\",\"whole_clip\":" + (k.whole ? "true" : "false") + ",\"cut_slow_parts\":" + (k.gaps ? "true" : "false") + ",\"show_death\":" + (k.death ? "true" : "false") +
    ",\"slow_mo\":\"" + kAmount[std::clamp(k.slow, 0, 2)] + "\",\"slow_speed\":\"" + kSpeeds[sp] + "\",\"zoom\":\"" + kAmount[std::clamp(k.zoom, 0, 2)] + "\",\"zoom_amount\":" + num(k.zoomBy) + ",\"title\":" + ask::quote(k.hook) + ",\"fade_out\":" + (k.fade ? "true" : "false") + k.extra + "}"; }
// A request only changes what it talks about: "zoom in on every kill" must not bring back slow-mo. A request that names nothing (like "make it hype") may change anything.
inline void keepUnasked(const std::wstring& request, const Knobs& was, Knobs& k) {
  std::wstring s; for (wchar_t c : request) s += wchar_t(towlower(c)); auto has = [&](std::initializer_list<const wchar_t*> w) { for (auto* x : w) if (s.find(x) != std::wstring::npos) return true; return false; };
  const bool slow = has({L"slow", L"slo", L"motion", L"ramp", L"speed"}), zoom = has({L"zoom", L"punch", L"closer"}), title = has({L"title", L"text", L"caption", L"word", L"hook", L"say", L"writ"}), death = has({L"die", L"death", L"dying", L"dead"}),
    time = has({L"short", L"long", L"start", L"begin", L"end", L"build", L"second", L"sec ", L"cut", L"quick", L"trim", L"only", L"first", L"last", L"whole", L"entire", L"full", L"everything", L"before", L"after", L"tight", L"walk", L"boring", L"moment", L"part", L"clip"}), look = has({L"tone", L"color", L"colour", L"shape", L"square", L"wide", L"vertical", L"split", L"music", L"volume", L"loud", L"quiet", L"tiktok", L"reel", L"short"}), fade = has({L"fade"});
  if (has({L"hype", L"tiktok", L"tik tok", L"reel", L"insta", L"youtube", L"better", L"cool", L"epic", L"fire", L"crazy", L"intense", L"energy", L"cinematic", L"dramatic", L"style", L"viral", L"redo", L"again", L"different", L"professional", L"clean"})) return;   // asks for a whole new feel
  if (!(slow || zoom || title || death || time || look || fade)) return;
  if (!slow) k.slow = was.slow, k.slowSpeed = was.slowSpeed; if (!zoom) k.zoom = was.zoom, k.zoomBy = was.zoomBy; if (!title) k.hook = was.hook; if (!death) k.death = was.death; if (!fade) k.fade = was.fade; if (!look) k.extra = was.extra;
  if (!time) k.pick = was.pick, k.start = was.start, k.end = was.end, k.lead = was.lead, k.tail = was.tail, k.length = was.length, k.whole = was.whole, k.gaps = was.gaps; }
inline bool read(const std::string& json, Knobs& k) {        // false when it isn't usable; k is only changed on success
  ask::J j; if (!ask::parse(json, j) || j.kind != ask::J::Obj) return false; Knobs n = k;
  auto numOf = [&](const char* key, double& v) { const ask::J* x = j.get(key); if (x && x->kind == ask::J::Num) v = x->n; };
  auto flag = [&](const char* key, bool& v) { const ask::J* x = j.get(key); if (x && x->kind == ask::J::Bool) v = x->b; };
  auto pickOf = [&](const char* key, const char* const* names, int count, int& v) { const ask::J* x = j.get(key); if (x && x->kind == ask::J::Str) for (int i = 0; i < count; i++) if (x->s == names[i]) v = i; };
  if (const ask::J* m = j.get("moments"); m && m->kind == ask::J::List) { n.pick.clear(); for (auto& x : m->a) if (x.kind == ask::J::Num && n.pick.size() < 30) n.pick.push_back(int(x.n)); }
  double d; d = n.start; numOf("start_at", d); n.start = int(d); d = n.end; numOf("end_at", d); n.end = int(d); numOf("lead_in", n.lead); numOf("after", n.tail); n.lead = std::clamp(n.lead, 0., 8.); n.tail = std::clamp(n.tail, 0., 5.);
  int L = -1; pickOf("longest", kLengths, 6, L); if (L >= 0) n.length = kLengthSecs[L]; flag("whole_clip", n.whole); flag("cut_slow_parts", n.gaps); flag("show_death", n.death); flag("fade_out", n.fade);
  pickOf("slow_mo", kAmount, 3, n.slow); pickOf("zoom", kAmount, 3, n.zoom); int sp = -1; pickOf("slow_speed", kSpeeds, 3, sp); if (sp >= 0) n.slowSpeed = sp == 0 ? .25 : sp == 1 ? .4 : .6; numOf("zoom_amount", n.zoomBy); n.zoomBy = std::clamp(n.zoomBy, 1.25, 2.);   // under 1.25 nobody notices it
  if (const ask::J* t = j.get("title"); t && t->kind == ask::J::Str) n.hook = ask::narrow(ask::line(ask::wide(t->s), 40));
  std::string extra; for (const char* key : {"tone", "shape", "split", "music_volume", "game_volume"}) { const ask::J* x = j.get(key); if (!x) continue; if (x->kind == ask::J::Str) extra += std::string(",\"") + key + "\":" + ask::quote(x->s); else if (x->kind == ask::J::Bool) extra += std::string(",\"") + key + "\":" + (x->b ? "true" : "false"); else if (x->kind == ask::J::Num) { char b[24]; std::snprintf(b, 24, "%g", x->n); extra += std::string(",\"") + key + "\":" + b; } }
  if (!extra.empty()) n.extra = extra; k = n; return true; }
}
