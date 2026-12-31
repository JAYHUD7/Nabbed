// Lets a language model change an edit. The model answers with a small list of actions written as JSON; this reads them and carries them out. No Windows in here.
#pragma once
#include "cut.h"
#include <cstdio>
#include <cstdlib>
namespace ask {
// ---------- a tiny JSON reader ----------
struct J {
  enum Kind { Null, Bool, Num, Str, List, Obj }; Kind kind = Null; bool b = false; double n = 0; std::string s; std::vector<J> a; std::vector<std::string> keys;   // a: the items of a list, or the values that go with keys
  const J* get(const char* k) const { for (size_t i = 0; i < keys.size() && i < a.size(); i++) if (keys[i] == k) return &a[i]; return nullptr; }
};
struct Reader {
  const std::string& t; size_t i = 0;
  void gap() { while (i < t.size() && (t[i] == ' ' || t[i] == '\t' || t[i] == '\r' || t[i] == '\n')) i++; }
  bool eat(char c) { gap(); if (i < t.size() && t[i] == c) { i++; return true; } return false; }
  bool word(const char* w) { const std::string s = w; if (t.compare(i, s.size(), s) != 0) return false; i += s.size(); return true; }
  bool hex(unsigned& v) { v = 0; for (int k = 0; k < 4; k++) { if (i >= t.size()) return false; const char c = t[i++]; if (c >= '0' && c <= '9') v = v * 16 + (c - '0'); else if (c >= 'a' && c <= 'f') v = v * 16 + (c - 'a' + 10); else if (c >= 'A' && c <= 'F') v = v * 16 + (c - 'A' + 10); else return false; } return true; }
  static void utf8(std::string& o, unsigned c) { if (c < 0x80) o += char(c); else if (c < 0x800) { o += char(0xC0 | c >> 6); o += char(0x80 | (c & 63)); } else if (c < 0x10000) { o += char(0xE0 | c >> 12); o += char(0x80 | (c >> 6 & 63)); o += char(0x80 | (c & 63)); } else { o += char(0xF0 | c >> 18); o += char(0x80 | (c >> 12 & 63)); o += char(0x80 | (c >> 6 & 63)); o += char(0x80 | (c & 63)); } }
  bool text(std::string& o) {
    if (!eat('"')) return false;
    while (i < t.size()) { const char c = t[i++]; if (c == '"') return true; if ((unsigned char)c < 32) return false; if (c != '\\') { o += c; continue; } if (i >= t.size()) return false; const char e = t[i++];
      if (e == '"' || e == '\\' || e == '/') o += e; else if (e == 'n') o += '\n'; else if (e == 't') o += '\t'; else if (e == 'r') o += '\r'; else if (e == 'b') o += '\b'; else if (e == 'f') o += '\f';
      else if (e == 'u') { unsigned v, w; if (!hex(v)) return false; if (v >= 0xD800 && v < 0xDC00) { if (!word("\\u") || !hex(w) || w < 0xDC00 || w > 0xDFFF) return false; v = 0x10000 + ((v - 0xD800) << 10) + (w - 0xDC00); } else if (v >= 0xDC00 && v <= 0xDFFF) return false; utf8(o, v); }
      else return false; }
    return false;
  }
  bool value(J& v, int deep) {
    gap(); if (i >= t.size() || deep > 32) return false; const char c = t[i];
    if (c == '"') { v.kind = J::Str; return text(v.s); }
    if (c == '[') { i++; v.kind = J::List; if (eat(']')) return true; do { v.a.emplace_back(); if (!value(v.a.back(), deep + 1)) return false; } while (eat(',')); return eat(']'); }
    if (c == '{') { i++; v.kind = J::Obj; if (eat('}')) return true; do { std::string k; gap(); if (!text(k) || !eat(':')) return false; v.keys.push_back(k); v.a.emplace_back(); if (!value(v.a.back(), deep + 1)) return false; } while (eat(',')); return eat('}'); }
    if (word("true")) { v.kind = J::Bool; v.b = true; return true; } if (word("false")) { v.kind = J::Bool; return true; } if (word("null")) return true;
    if (c != '-' && !(c >= '0' && c <= '9')) return false; size_t e = i; while (e < t.size() && std::string("+-.eE0123456789").find(t[e]) != std::string::npos) e++; const std::string num = t.substr(i, e - i); char* end = nullptr; v.n = std::strtod(num.c_str(), &end); if (*end || !std::isfinite(v.n)) return false; v.kind = J::Num; i = e; return true;
  }
};
inline bool parse(const std::string& s, J& v) { v = J(); Reader r{s}; if (!r.value(v, 0)) return false; r.gap(); return r.i == s.size(); }   // false if anything is left over
inline std::wstring wide(const std::string& s) {   // UTF-8 to the app's text. Bad bytes are skipped
  std::wstring o; for (size_t i = 0; i < s.size();) { const unsigned char c = s[i++]; unsigned v = c; int more = 0; if (c >= 0xF8 || (c >= 0x80 && c < 0xC0)) continue; if (c >= 0xF0) v = c & 7, more = 3; else if (c >= 0xE0) v = c & 15, more = 2; else if (c >= 0xC0) v = c & 31, more = 1; for (; more && i < s.size() && (s[i] & 0xC0) == 0x80; more--) v = v << 6 | (s[i++] & 63); if (more || v > 0x10FFFF) continue; if (sizeof(wchar_t) == 2 && v >= 0x10000) { v -= 0x10000; o += wchar_t(0xD800 + (v >> 10)); o += wchar_t(0xDC00 + (v & 0x3FF)); } else o += wchar_t(v); } return o; }

// ---------- the words the actions use ----------
static const char* const kEnterNames[] = {"cut", "fade", "flash", "zoom", "slide", "spin"}; static const char* const kEffectNames[] = {"none", "shake", "pulse", "glitch"}; static const char* const kAnimNames[] = {"pop", "type", "rise", "still"}; static const char* const kToneNames[] = {"none", "vivid", "warm", "cool", "film", "mono"}; static const char* const kShapeNames[] = {"original", "vertical", "square"}; static const char* const kBackNames[] = {"blur", "dark", "black"};
static const char* const kSoundNames[] = {"Boom", "Hit", "Bass drop", "Whoosh", "Riser", "Glitch", "Ding", "Pop", "Shutter", "Heartbeat", "Air horn", "Wrong"};   // the same as sfx::kNames; a test checks that
static constexpr int kMostActions = 64, kMostParts = 400, kMostWords = 100, kMostHits = 100;

// ---------- the edit, written out for the model ----------
inline std::wstring num(double v) { wchar_t b[40]; swprintf(b, 40, L"%.2f", std::fabs(v) < 1e12 ? v : 0.); return b; }
inline std::wstring line(const std::wstring& s, size_t most) { std::wstring o; for (auto c : s) { if (o.size() >= most) break; o += c >= 0 && c < 32 ? L' ' : c; } if (!o.empty() && o.back() >= 0xD800 && o.back() <= 0xDBFF) o.pop_back(); return o; }   // one line, not too long
inline std::wstring describe(const cut::Project& p) {
  auto name = [](const char* const* list, int count, int k) { return wide(list[std::clamp(k, 0, count - 1)]); };
  std::wstring o = L"total " + num(p.total()) + L"s, shape " + name(kShapeNames, 3, p.shape) + L", back " + name(kBackNames, 3, p.back) + (p.split ? L", split on (top share " + num(p.share) + L")" : L", split off") + L"\n";
  double t = 0; for (size_t i = 0; i < p.parts.size(); i++) { const auto& q = p.parts[i]; o += L"part " + std::to_wstring(i) + L": edit " + num(t) + L"-" + num(t + q.len()) + L", clip " + (q.src ? std::to_wstring(q.src) + L" " : L"") + num(q.from) + L"-" + num(q.to) + L", x" + num(q.speed) + L", zoom " + num(q.a.zoom) + L" at " + num(q.a.x) + L"," + num(q.a.y) + (q.glide ? L" glide" : L"") + (i && q.enter ? L", in " + name(kEnterNames, cut::kEnters, q.enter) : L"") + (q.effect ? L", " + name(kEffectNames, cut::kEffects, q.effect) : L"") + L"\n"; t += q.len(); }
  for (size_t i = 0; i < p.words.size(); i++) { const auto& w = p.words[i]; o += L"text " + std::to_wstring(i) + L": \"" + line(w.s, 60) + L"\" " + (w.all ? std::wstring(L"whole video") : num(w.from) + L"-" + num(w.to)) + L", y " + num(w.y) + L", size " + num(w.size) + L", style " + std::to_wstring(w.style) + L", " + name(kAnimNames, cut::kAnims, w.anim) + L"\n"; }
  for (size_t i = 0; i < p.hits.size() && i < 20; i++) { const auto& h = p.hits[i]; o += L"sound " + num(h.at) + L": " + (h.file.rfind(L"fx:", 0) == 0 ? line(h.file.substr(3), 30) : std::wstring(L"own file")) + L"\n"; }
  o += L"captions: " + std::wstring(p.said.empty() ? L"none (the user has to make them first)" : L"on") + L", style " + std::to_wstring(p.cap.style) + L", color " + std::to_wstring(p.cap.color) + L", y " + num(p.cap.y) + L", size " + num(p.cap.size) + L"\n";
  int shown = 0; t = 0; for (const auto& q : p.parts) { for (const auto& l : p.said) { const double a = std::max(l.from, q.from), z = std::min(l.to, q.to); if (l.src != q.src || z - a < .05 || shown >= 30) continue; o += L"said " + num(t + (a - q.from) / q.speed) + L"-" + num(t + (z - q.from) / q.speed) + L": " + line(l.s, 80) + L"\n"; shown++; } t += q.len(); }   // what is spoken, in edit time
  o += L"volume game " + num(p.game) + L", music " + (p.music.empty() ? std::wstring(L"(no song)") : num(p.song)) + L", mic " + num(p.mic) + L"\ntone " + name(kToneNames, cut::kTones, p.tone) + L" " + num(p.strength) + L", fade in " + (p.in ? L"on" : L"off") + L", out " + (p.out ? L"on" : L"off") + L"\n";
  return o;
}

// ---------- carrying out the actions ----------
struct Result { bool ok = false; std::wstring said, err; int applied = 0; };
struct Args {   // reads one action's fields. The first thing wrong is remembered in bad
  const J& j; std::string bad;
  void fail(const std::string& why) { if (bad.empty()) bad = why; }
  const J* find(const char* k, J::Kind kind, const char* what, bool need) { const J* v = j.get(k); if (v && v->kind == J::Null) v = nullptr; if (!v) { if (need) fail(std::string("needs \"") + k + "\""); return nullptr; } if (v->kind != kind) { fail(std::string("\"") + k + "\" must be " + what); return nullptr; } return v; }
  bool has(const char* k) const { const J* v = j.get(k); return v && v->kind != J::Null; }
  double n(const char* k, double lo, double hi) { const J* v = find(k, J::Num, "a number", true); return std::clamp(v ? v->n : lo, lo, hi); }
  double n(const char* k, double lo, double hi, double other) { const J* v = find(k, J::Num, "a number", false); return v ? std::clamp(v->n, lo, hi) : other; }
  bool flag(const char* k, bool other, bool need = false) { const J* v = find(k, J::Bool, "true or false", need); return v ? v->b : other; }
  std::string s(const char* k, bool need = true) { const J* v = find(k, J::Str, "text", need); return v ? v->s : std::string(); }
  int pick(const char* k, const char* const* list, int count, int other = -1) { if (!has(k) && other >= 0) return other; const std::string v = s(k); for (int i = 0; i < count; i++) if (v == list[i]) return i; fail(std::string("\"") + k + "\" is not one of the choices"); return 0; }
  bool span(const cut::Project& p, double& a, double& b) { const double all = p.total(); a = n("from", 0, all); b = n("to", 0, all); if (bad.empty() && b - a < .01) fail("\"to\" must be after \"from\" and inside the edit"); return bad.empty(); }
};
inline std::pair<int, int> carve(cut::Project& p, double a, double b) {   // cuts so that parts [first, last) cover a to b
  const int at = p.cutAt(a), i = std::clamp(at, 0, int(p.parts.size()) - 1); int j = p.cutAt(b); j = std::clamp(j, i + 1, int(p.parts.size())); return {i, j}; }
inline std::string one(cut::Project& p, const J& j, const cut::Project& first, std::wstring& did) {   // does one action. Returns what was wrong, or nothing
  Args g{j, {}}; if (j.kind != J::Obj) return "is not an object"; const std::string kind = g.s("do"); if (!g.bad.empty()) return g.bad; if (p.parts.empty()) return "there is no edit to change";
  if (kind == "keep") {
    const J* r = g.find("ranges", J::List, "a list", true); const int src = int(g.n("src", 0, 1e6, 0)); if (!g.bad.empty()) return g.bad; if (src >= int(p.files.size())) return "there is no clip number " + std::to_string(src); if (r->a.empty() || r->a.size() > 100) return "\"ranges\" needs 1 to 100 ranges";
    double end = 0; const cut::Part* like = nullptr; for (const auto& q : first.parts) if (q.src == src) { end = std::max(end, q.to); if (!like) like = &q; } if (!like) end = 36000, like = &first.parts[0]; cut::Part base = *like; base.src = src; base.speed = 1; base.glide = false; base.glideSecs = 0; base.enter = cut::Cut; base.effect = cut::NoEffect;
    std::vector<cut::Part> made; for (const auto& x : r->a) { if (x.kind != J::List || x.a.size() != 2 || x.a[0].kind != J::Num || x.a[1].kind != J::Num) return "each range must be [from, to]"; cut::Part q = base; q.from = std::clamp(x.a[0].n, 0., end); q.to = std::clamp(x.a[1].n, 0., end); if (q.len() < cut::kShort - 1e-9) return "a range is shorter than 0.1 s or outside the clip"; made.push_back(q); }
    const cut::Project old = p; p.parts = made; p.follow(old); did = L"picked " + std::to_wstring(made.size()) + L" moment" + (made.size() == 1 ? L"" : L"s");
  } else if (kind == "cut") {
    double a, b; if (!g.span(p, a, b)) return g.bad; const cut::Project old = p; const auto s = carve(p, a, b); if (s.first == 0 && s.second == int(p.parts.size())) return "that would remove the whole video"; p.parts.erase(p.parts.begin() + s.first, p.parts.begin() + s.second); p.follow(old); did = L"cut " + num(b - a) + L"s";
  } else if (kind == "speed") {
    double a, b; const double x = g.n("x", .25, 4); if (!g.span(p, a, b)) return g.bad; const cut::Project old = p; const auto s = carve(p, a, b); for (int i = s.first; i < s.second; i++) { auto& q = p.parts[i]; q.speed = std::max(.1, std::min(x, (q.to - q.from) / cut::kShort)); } p.follow(old); did = (x < 1 ? L"slowed " : L"sped up ") + num(a) + L"-" + num(b) + L"s";
  } else if (kind == "ramp") {
    const double at = g.n("at", 0, p.total()), low = g.n("low", .25, 1, .35), in = g.n("in", 0, 2, .3), hold = g.n("hold", 0, 5, .4), out = g.n("out", 0, 2, .3); if (!g.bad.empty()) return g.bad; cut::ramp(p, at, low, in, hold, out); did = L"slow-mo at " + num(at) + L"s";
  } else if (kind == "zoom") {
    double a, b; const double z = g.n("zoom", .3, 4), x = g.n("x", 0, 1, .5), y = g.n("y", 0, 1, .5), glide = g.n("glide", 0, 10, 0); if (!g.span(p, a, b)) return g.bad; const cut::Project old = p; const auto s = carve(p, a, b); for (int i = s.first; i < s.second; i++) { auto& q = p.parts[i]; q.a = {float(z), float(x), float(y)}; q.glide = i == s.first && glide > 0; q.glideSecs = q.glide ? glide : 0; } p.follow(old); did = L"zoomed " + num(a) + L"-" + num(b) + L"s";
  } else if (kind == "text") {
    cut::Words w; w.all = false; std::wstring s = line(wide(g.s("s")), 120); w.s = s; w.y = float(g.n("y", 0, 1, .2)); w.size = float(g.n("size", .03, .25, .09)); w.style = int(g.n("style", 0, 3, 0)); w.anim = g.pick("anim", kAnimNames, cut::kAnims, cut::Pop); double a, b; if (!g.span(p, a, b)) return g.bad; if (s.find_first_not_of(L' ') == std::wstring::npos) return "\"s\" is empty"; if (int(p.words.size()) >= kMostWords) return "too many texts"; w.from = std::min(a, std::max(0., p.total() - .3)); w.to = std::max(b, std::min(p.total(), w.from + .3)); p.words.push_back(w); did = L"added \"" + line(s, 30) + L"\"";
  } else if (kind == "untext") {
    const double i = g.n("i", -1, 1e6); if (!g.bad.empty()) return g.bad; if (i < 0 || i >= double(p.words.size()) || i != std::floor(i)) return "there is no text with that number"; p.words.erase(p.words.begin() + int(i)); did = L"removed a text";
  } else if (kind == "captions") {
    const bool on = g.flag("on", true, true); auto w = p.cap; w.style = int(g.n("style", 0, 3, w.style)); w.color = int(g.n("color", 0, 5, w.color)); w.y = float(g.n("y", 0, 1, w.y)); w.size = float(g.n("size", .035, .2, w.size)); if (!g.bad.empty()) return g.bad; p.cap = w; if (!on) p.said.clear(); did = on ? L"restyled the captions" : L"removed the captions";   // off is the same as the editor's "Remove all"
  } else if (kind == "enter") {
    const double at = g.n("at", 0, p.total()); const int e = g.pick("kind", kEnterNames, cut::kEnters); if (!g.bad.empty()) return g.bad; int i = -1; double near_ = .1 + 1e-9; for (int k = 1; k < int(p.parts.size()); k++) if (std::fabs(p.start(k) - at) <= near_) near_ = std::fabs(p.start(k) - at), i = k;
    if (i < 0) { const cut::Project old = p; i = p.cutAt(std::clamp(at, cut::kShort, std::max(cut::kShort, p.total() - cut::kShort))); p.follow(old); } if (i < 1 || i >= int(p.parts.size())) return "there is no room for a transition there"; p.parts[i].enter = e; did = wide(kEnterNames[e]) + L" transition at " + num(p.start(i)) + L"s";
  } else if (kind == "effect") {
    double a, b; const int e = g.pick("kind", kEffectNames, cut::kEffects); if (!g.span(p, a, b)) return g.bad; const cut::Project old = p; const auto s = carve(p, a, b); for (int i = s.first; i < s.second; i++) p.parts[i].effect = i == s.first ? e : cut::NoEffect; p.follow(old); did = e ? wide(kEffectNames[e]) + L" at " + num(a) + L"s" : std::wstring(L"removed an effect");   // an effect starts once and dies down, so only the first piece carries it
  } else if (kind == "shape") {
    const int s = g.pick("shape", kShapeNames, 3), back = g.pick("back", kBackNames, 3, p.back); if (!g.bad.empty()) return g.bad; p.shape = s; p.back = back; did = wide(kShapeNames[s]) + L" shape";
  } else if (kind == "split") {
    const bool on = g.flag("on", false, true); const double share = g.n("share", .2, .8, p.share); if (!g.bad.empty()) return g.bad; p.split = on; p.share = float(share); did = on ? L"split the screen" : L"one screen";
  } else if (kind == "tone") {
    const int t = g.pick("name", kToneNames, cut::kTones); const double k = g.n("strength", 0, 1, 1); if (!g.bad.empty()) return g.bad; p.tone = t; p.strength = float(k); did = t ? wide(kToneNames[t]) + L" color" : std::wstring(L"normal color");
  } else if (kind == "volume") {
    const double game = g.n("game", 0, 2, p.game), music = g.n("music", 0, 1.5, p.song), mic = g.n("mic", 0, 2, p.mic); if (!g.bad.empty()) return g.bad; p.game = float(game); p.song = float(music); p.mic = float(mic); did = L"changed the volume";
  } else if (kind == "fade") {
    const bool in = g.flag("in", p.in), out = g.flag("out", p.out); if (!g.bad.empty()) return g.bad; p.in = in; p.out = out; did = L"set the fades";
  } else if (kind == "sound") {
    const double at = g.n("at", 0, p.total()), vol = g.n("vol", 0, 2, .7); const int k = g.pick("name", kSoundNames, 12); if (!g.bad.empty()) return g.bad; if (int(p.hits.size()) >= kMostHits) return "too many sounds"; p.hits.push_back({L"fx:" + wide(kSoundNames[k]), std::min(at, std::max(0., p.total() - .05)), float(vol), false}); did = wide(kSoundNames[k]) + L" sound at " + num(at) + L"s";
  } else return "has an unknown \"do\"";
  if (int(p.parts.size()) > kMostParts) return "that makes too many pieces";
  return "";
}
// Takes {"say":"...","actions":[...]}. Either every action works or the edit is left exactly as it was. Times in each action are for the edit as the ones before it left it.
inline Result apply(cut::Project& p, const std::string& json) {
  Result r; J top; if (!parse(json, top) || top.kind != J::Obj) { r.err = L"The answer wasn't valid JSON."; return r; } const J* list = top.get("actions"); if (!list || list->kind != J::List) { r.err = L"The answer has no list of actions."; return r; } if (list->a.size() > size_t(kMostActions)) { r.err = L"Too many actions at once."; return r; }
  cut::Project next = p; std::wstring all; for (size_t i = 0; i < list->a.size(); i++) { std::wstring did; const std::string why = one(next, list->a[i], p, did); if (!why.empty()) { const J* d = list->a[i].get("do"); r.err = L"Action " + std::to_wstring(i) + (d && d->kind == J::Str ? L" (" + line(wide(d->s), 20) + L")" : L"") + L": " + wide(why); return r; } if (i < 4) all += (all.empty() ? L"" : L", ") + did; }
  const J* say = top.get("say"); r.said = line(wide(say && say->kind == J::Str ? say->s : std::string()), 200); if (r.said.find_first_not_of(L' ') == std::wstring::npos) { r.said = all.empty() ? L"No changes." : all + (list->a.size() > 4 ? L" and more" : L""); if (r.said[0] >= L'a' && r.said[0] <= L'z') r.said[0] = wchar_t(r.said[0] - 32); }
  p = next; r.applied = int(list->a.size()); r.ok = true; return r;
}

// ---------- the shape the model has to answer in (for llama.cpp's json_schema) ----------
inline std::string schema() {
  auto num_ = [](double lo, double hi) { char b[90]; std::snprintf(b, 90, "{\"type\":\"number\",\"minimum\":%g,\"maximum\":%g}", lo, hi); return std::string(b); }; auto int_ = [](int lo, int hi) { return "{\"type\":\"integer\",\"minimum\":" + std::to_string(lo) + ",\"maximum\":" + std::to_string(hi) + "}"; };
  auto pick = [](const char* const* list, int count) { std::string o = "{\"type\":\"string\",\"enum\":["; for (int i = 0; i < count; i++) o += (i ? ",\"" : "\"") + std::string(list[i]) + "\""; return o + "]}"; };
  const std::string yes = "{\"type\":\"boolean\"}", t = num_(0, 36000); std::string any;
  auto add = [&](const char* name, std::initializer_list<std::pair<const char*, std::string>> fields, const char* need) { std::string o = std::string("{\"type\":\"object\",\"properties\":{\"do\":{\"const\":\"") + name + "\"}"; for (auto& f : fields) o += std::string(",\"") + f.first + "\":" + f.second; o += std::string("},\"required\":[\"do\"") + need + "],\"additionalProperties\":false}"; any += (any.empty() ? "" : ",") + o; };
  add("keep", {{"ranges", "{\"type\":\"array\",\"minItems\":1,\"maxItems\":100,\"items\":{\"type\":\"array\",\"minItems\":2,\"maxItems\":2,\"items\":" + t + "}}"}, {"src", int_(0, 100)}}, ",\"ranges\"");
  add("cut", {{"from", t}, {"to", t}}, ",\"from\",\"to\"");
  add("speed", {{"from", t}, {"to", t}, {"x", num_(.25, 4)}}, ",\"from\",\"to\",\"x\"");
  add("ramp", {{"at", t}, {"low", num_(.25, 1)}, {"in", num_(0, 2)}, {"hold", num_(0, 5)}, {"out", num_(0, 2)}}, ",\"at\"");
  add("zoom", {{"from", t}, {"to", t}, {"zoom", num_(.3, 4)}, {"x", num_(0, 1)}, {"y", num_(0, 1)}, {"glide", num_(0, 10)}}, ",\"from\",\"to\",\"zoom\"");
  add("text", {{"s", "{\"type\":\"string\",\"minLength\":1,\"maxLength\":120}"}, {"from", t}, {"to", t}, {"y", num_(0, 1)}, {"size", num_(.03, .25)}, {"style", int_(0, 3)}, {"anim", pick(kAnimNames, cut::kAnims)}}, ",\"s\",\"from\",\"to\"");
  add("untext", {{"i", int_(0, kMostWords - 1)}}, ",\"i\"");
  add("captions", {{"on", yes}, {"style", int_(0, 3)}, {"color", int_(0, 5)}, {"y", num_(0, 1)}, {"size", num_(.035, .2)}}, ",\"on\"");
  add("enter", {{"at", t}, {"kind", pick(kEnterNames, cut::kEnters)}}, ",\"at\",\"kind\"");
  add("effect", {{"from", t}, {"to", t}, {"kind", pick(kEffectNames, cut::kEffects)}}, ",\"from\",\"to\",\"kind\"");
  add("shape", {{"shape", pick(kShapeNames, 3)}, {"back", pick(kBackNames, 3)}}, ",\"shape\"");
  add("split", {{"on", yes}, {"share", num_(.2, .8)}}, ",\"on\"");
  add("tone", {{"name", pick(kToneNames, cut::kTones)}, {"strength", num_(0, 1)}}, ",\"name\"");
  add("volume", {{"game", num_(0, 2)}, {"music", num_(0, 1.5)}, {"mic", num_(0, 2)}}, "");
  add("fade", {{"in", yes}, {"out", yes}}, "");
  add("sound", {{"at", t}, {"name", pick(kSoundNames, 12)}, {"vol", num_(0, 2)}}, ",\"at\",\"name\"");
  return "{\"type\":\"object\",\"properties\":{\"say\":{\"type\":\"string\",\"maxLength\":200},\"actions\":{\"type\":\"array\",\"maxItems\":" + std::to_string(kMostActions) + ",\"items\":{\"oneOf\":[" + any + "]}}},\"required\":[\"say\",\"actions\"],\"additionalProperties\":false}";
}
// ---------- the plan: a whole edit of one clip, said in clip seconds. The model never has to work out times in the edit ----------
inline std::string narrow(const std::wstring& s) { std::string o; for (size_t i = 0; i < s.size(); i++) { unsigned c = unsigned(s[i]); if (c >= 0xD800 && c < 0xDC00 && i + 1 < s.size() && unsigned(s[i + 1]) >= 0xDC00 && unsigned(s[i + 1]) < 0xE000) c = 0x10000 + ((c - 0xD800) << 10) + (unsigned(s[++i]) - 0xDC00); else if (c >= 0xD800 && c < 0xE000) continue; Reader::utf8(o, c); } return o; }
inline std::string quote(const std::string& s) { std::string o = "\""; for (const unsigned char c : s) { if (c == '"' || c == '\\') { o += '\\'; o += char(c); } else if (c == '\n') o += "\\n"; else if (c < 32) o += ' '; else o += char(c); } return o + "\""; }
static constexpr double kLeast = 6;                        // a plan keeps at least this many seconds of the clip, or all of a shorter one
static constexpr double kHookBy = 2.5;                     // a text that starts this early is the hook
inline int hookAt(const cut::Project& p) { for (size_t i = 0; i < p.words.size(); i++) if (!p.words[i].all && p.words[i].from < kHookBy) return int(i); return -1; }
inline const cut::Part* framing(const cut::Project& p) { const cut::Part* b = nullptr; for (auto& q : p.parts) if (!q.src && (!b || q.a.zoom < b->a.zoom - 1e-4f)) b = &q; return b ? b : p.parts.empty() ? nullptr : &p.parts[0]; }   // the framing before any punch-in
inline std::string planSchema() {
  auto num_ = [](double lo, double hi) { char b[90]; std::snprintf(b, 90, "{\"type\":\"number\",\"minimum\":%g,\"maximum\":%g}", lo, hi); return std::string(b); }; const std::string t = num_(0, 36000), yes = "{\"type\":\"boolean\"}";
  auto list = [](int least, int most, const std::string& props, const std::string& need) { return "{\"type\":\"array\",\"minItems\":" + std::to_string(least) + ",\"maxItems\":" + std::to_string(most) + ",\"items\":{\"type\":\"object\",\"properties\":{" + props + "},\"required\":[" + need + "],\"additionalProperties\":false}}"; };
  auto pick = [](const char* const* v, int count) { std::string o = "{\"type\":\"string\",\"enum\":["; for (int i = 0; i < count; i++) o += (i ? ",\"" : "\"") + std::string(v[i]) + "\""; return o + "]}"; };
  return "{\"type\":\"object\",\"properties\":{\"think\":{\"type\":\"string\",\"maxLength\":1200},\"say\":{\"type\":\"string\",\"maxLength\":200},\"keep\":" + list(1, 6, "\"from\":" + t + ",\"to\":" + t, "\"from\",\"to\"") + ",\"slow\":" + list(0, 2, "\"at\":" + t + ",\"low\":" + num_(.25, .8) + ",\"hold\":" + num_(.1, 1.5), "\"at\",\"low\",\"hold\"") + ",\"zoom\":" + list(0, 3, "\"at\":" + t + ",\"zoom\":" + num_(1.1, 2) + ",\"hold\":" + num_(.2, 2), "\"at\",\"zoom\",\"hold\"") + ",\"hook\":{\"type\":\"string\",\"maxLength\":40},\"fade_out\":" + yes + ",\"captions\":" + yes + ",\"tone\":" + pick(kToneNames, cut::kTones) + ",\"music_volume\":" + num_(0, 1.5) + ",\"game_volume\":" + num_(0, 2) + ",\"shape\":" + pick(kShapeNames, 3) + ",\"split\":" + yes + "},\"required\":[\"think\",\"say\",\"keep\",\"slow\",\"zoom\",\"hook\",\"fade_out\"],\"additionalProperties\":false}";
}
// Rebuilds the cuts of the edit from a plan. Music, pictures, your own texts and the look stay. All or nothing.
inline Result plan(cut::Project& p, const std::string& json, double secs) {
  Result r; J top; if (!parse(json, top) || top.kind != J::Obj) { r.err = L"The answer wasn't valid JSON."; return r; } const cut::Part* like = framing(p); if (!like || p.files.empty() || !(secs > 0)) { r.err = L"There is no edit to change."; return r; }
  auto number = [](const J& o, const char* k, double& v) { const J* x = o.get(k); if (!x || x->kind != J::Num) return false; v = x->n; return true; };
  const J* keep = top.get("keep"); if (!keep || keep->kind != J::List || keep->a.empty() || keep->a.size() > 30) { r.err = L"\"keep\" needs 1 to 30 ranges."; return r; }
  std::vector<std::pair<double, double>> v; for (auto& x : keep->a) { double a, z; if (x.kind != J::Obj || !number(x, "from", a) || !number(x, "to", z)) { r.err = L"Each range needs \"from\" and \"to\"."; return r; } a = std::clamp(a, 0., secs); z = std::clamp(z, 0., secs); if (z - a >= .3) v.push_back({a, z}); }
  std::sort(v.begin(), v.end()); std::vector<std::pair<double, double>> m; for (auto& x : v) if (!m.empty() && x.first <= m.back().second + .05) m.back().second = std::max(m.back().second, x.second); else m.push_back(x);
  double kept = 0; for (auto& x : m) kept += x.second - x.first; if (!m.empty() && kept < std::min(kLeast, secs) - .05) { auto& z = m.back(); const double lo = m.size() > 1 ? m[m.size() - 2].second : 0, want = std::min(kLeast, secs) - kept; const double back = std::min(want, z.first - lo); z.first -= back; z.second = std::min(secs, z.second + (want - back)); kept = 0; for (auto& x : m) kept += x.second - x.first; for (size_t i = m.size() - 1; i-- > 0 && kept < std::min(kLeast, secs) - .05;) { const double add = std::min(std::min(kLeast, secs) - kept, m[i].first - (i ? m[i - 1].second : 0)); m[i].first -= add; kept += add; } }   // too short: widen around the last moment, mostly the lead-up to it
  if (m.empty() || kept < std::min(kLeast, secs) - .05) { r.err = L"That keeps only " + num(kept) + L" s. Keep at least " + num(std::min(kLeast, secs)) + L" s."; return r; }
  cut::Project next = p; cut::Part base = *like; base.src = 0; base.speed = 1; base.glide = false; base.glideSecs = 0; base.enter = cut::Cut; base.effect = cut::NoEffect;
  cut::Project old = p; { const int h = hookAt(old); if (h >= 0) old.words.erase(old.words.begin() + h); next.words = old.words; } next.hits.erase(std::remove_if(next.hits.begin(), next.hits.end(), [](const cut::Hit& h) { return h.made; }), next.hits.end()); old.hits = next.hits;
  next.parts.clear(); for (auto& x : m) { cut::Part q = base; q.from = x.first; q.to = x.second; next.parts.push_back(q); } next.follow(old);
  auto when = [&](double t) { double T = 0; for (auto& q : next.parts) { if (t >= q.from - 1e-6 && t <= q.to + 1e-6) return T + std::clamp((t - q.from) / q.speed, 0., q.len()); T += q.len(); } return -1.; };   // clip second to edit second, -1 when it was cut
  struct Slow { double at, low, hold; }; std::vector<Slow> slows; if (const J* l = top.get("slow"); l && l->kind == J::List) for (auto& x : l->a) { double at, low = .4, hold = .5; if (x.kind != J::Obj || !number(x, "at", at) || slows.size() >= 2) continue; number(x, "low", low); number(x, "hold", hold); slows.push_back({at, std::clamp(low, .25, .8), std::clamp(hold, .1, 1.5)}); }
  std::sort(slows.begin(), slows.end(), [](const Slow& a, const Slow& b) { return a.at > b.at; }); double done = 1e18; for (auto& s : slows) { const double T = when(s.at); if (T < 0 || s.at > done - 1) continue; cut::ramp(next, T, s.low, .25, s.hold, .3); done = s.at; }   // latest first: a ramp only moves what comes after it
  int zooms = 0; if (const J* l = top.get("zoom"); l && l->kind == J::List) for (auto& x : l->a) { double at, z = 1.4, hold = .8; if (x.kind != J::Obj || !number(x, "at", at) || zooms >= 3) continue; number(x, "zoom", z); number(x, "hold", hold); const double T = when(at); if (T < 0) continue; const double a = std::max(0., T - .05), b = std::min(next.total(), T + std::clamp(hold, .2, 2.)); if (b - a < cut::kShort) continue;
    const cut::Project was = next; const auto s = carve(next, a, b); for (int i = s.first; i < s.second; i++) { auto& q = next.parts[i]; q.a = base.a; q.a.zoom = std::min(6.f, base.a.zoom * float(std::clamp(z, 1.1, 2.))); q.glide = i == s.first && i > 0; q.glideSecs = q.glide ? .12 : 0; } next.follow(was); zooms++; }
  { const J* h = top.get("hook"); std::wstring s = h && h->kind == J::Str ? line(wide(h->s), 40) : std::wstring(); if (s.find_first_not_of(L' ') != std::wstring::npos) { cut::Words w; w.all = false; w.s = s; w.y = .2f; w.size = .08f; w.anim = cut::Pop; const int at = hookAt(p); if (at >= 0) { const auto& o = p.words[at]; w.style = o.style; w.color = o.color; w.font = o.font; w.anim = o.anim; w.x = o.x; w.y = o.y; w.size = o.size; } w.from = 0; w.to = std::min(2.2, next.total()); next.words.insert(next.words.begin(), w); } }
  auto flag = [&](const char* k, bool other) { const J* x = top.get(k); return x && x->kind == J::Bool ? x->b : other; };
  next.out = flag("fade_out", next.out); if (!flag("captions", true)) next.said.clear(); next.split = flag("split", next.split);
  auto choice = [&](const char* k, const char* const* names, int count, int other) { const J* x = top.get(k); if (x && x->kind == J::Str) for (int i = 0; i < count; i++) if (x->s == names[i]) return i; return other; };
  next.tone = choice("tone", kToneNames, cut::kTones, next.tone); next.shape = choice("shape", kShapeNames, 3, next.shape); double n; if (number(top, "music_volume", n)) next.song = float(std::clamp(n, 0., 1.5)); if (number(top, "game_volume", n)) next.game = float(std::clamp(n, 0., 2.));
  if (int(next.parts.size()) > kMostParts) { r.err = L"That makes too many pieces."; return r; }
  const J* say = top.get("say"); r.said = line(wide(say && say->kind == J::Str ? say->s : std::string()), 200); if (r.said.find_first_not_of(L' ') == std::wstring::npos) r.said = L"Here's the edit.";
  p = next; r.ok = true; r.applied = 1; return r;
}
// The plan the edit amounts to right now, so a chat turn can ask for the whole thing again with one change.
inline std::string planOf(const cut::Project& p) {
  auto n = [](double v) { char b[40]; std::snprintf(b, 40, "%.2f", std::fabs(v) < 1e9 ? v : 0.); return std::string(b); }; const cut::Part* like = framing(p);
  std::vector<std::pair<double, double>> v; for (auto& q : p.parts) if (!q.src) v.push_back({q.from, q.to}); std::sort(v.begin(), v.end()); std::vector<std::pair<double, double>> m; for (auto& x : v) if (!m.empty() && x.first <= m.back().second + .05) m.back().second = std::max(m.back().second, x.second); else m.push_back(x);
  std::string o = "{\"say\":\"\",\"keep\":["; for (size_t i = 0; i < m.size(); i++) o += std::string(i ? "," : "") + "{\"from\":" + n(m[i].first) + ",\"to\":" + n(m[i].second) + "}";
  auto runs = [&](auto wanted, auto put) { for (size_t i = 0; i < p.parts.size();) { if (p.parts[i].src || !wanted(p.parts[i])) { i++; continue; } size_t e = i + 1; while (e < p.parts.size() && wanted(p.parts[e]) && p.joined(int(e))) e++; put(i, e); i = e; } };
  o += "],\"slow\":["; int count = 0; runs([](const cut::Part& q) { return q.speed < .99; }, [&](size_t i, size_t e) { double low = 1; for (size_t k = i; k < e; k++) low = std::min(low, p.parts[k].speed); double hold = 0, a = 1e18, z = 0; for (size_t k = i; k < e; k++) if (p.parts[k].speed < low + .02) hold += p.parts[k].len(), a = std::min(a, p.parts[k].from), z = std::max(z, p.parts[k].to); o += std::string(count++ ? "," : "") + "{\"at\":" + n((a + z) / 2) + ",\"low\":" + n(low) + ",\"hold\":" + n(hold) + "}"; });
  o += "],\"zoom\":["; count = 0; if (like) runs([&](const cut::Part& q) { return q.a.zoom > like->a.zoom * 1.05f; }, [&](size_t i, size_t e) { double len = 0, z = 0; for (size_t k = i; k < e; k++) len += p.parts[k].len(), z = std::max(z, double(p.parts[k].a.zoom / like->a.zoom)); const double lead = p.parts[i].from > .06 ? .05 : 0; o += std::string(count++ ? "," : "") + "{\"at\":" + n(p.parts[i].from + lead * p.parts[i].speed) + ",\"zoom\":" + n(z) + ",\"hold\":" + n(std::max(.2, len - lead)) + "}"; });
  const int h = hookAt(p); o += "],\"hook\":" + quote(h < 0 ? std::string() : narrow(p.words[h].s)) + ",\"fade_out\":" + (p.out ? "true" : "false");
  if (!p.said.empty()) o += ",\"captions\":true"; if (p.tone > 0 && p.tone < cut::kTones) o += std::string(",\"tone\":\"") + kToneNames[p.tone] + "\""; if (!p.music.empty()) o += ",\"music_volume\":" + n(p.song); if (std::fabs(p.game - 1) > .01f) o += ",\"game_volume\":" + n(p.game); if (p.shape != cut::Vertical) o += std::string(",\"shape\":\"") + kShapeNames[std::clamp(p.shape, 0, 2)] + "\""; if (p.split) o += ",\"split\":true";
  return o + "}";
}
}
