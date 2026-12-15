// What an edit is: parts of clips in a row, how each one is framed, words, music. No Windows in here, so all of it can be tested anywhere.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cwchar>
#include <memory>
#include <string>
#include <vector>
namespace cut {
struct Look { float zoom = 1, x = .5f, y = .5f; };         // zoom 1 fills the frame, smaller shows more. x, y: which point of the picture sits in the middle
struct Box { float x = 0, y = 0, w = 0, h = 0; };
struct Part { int src = 0; double from = 0, to = 0, speed = 1; Look a, b{3}; bool glide = false; double len() const { return (to - from) / speed; } };   // b: the top half when the screen is split
struct Words { std::wstring s; double from = 0, to = 0; bool all = true; float x = .5f, y = .24f, size = .09f; int style = 0, color = 0; };   // size: part of the frame's width
enum { Original, Vertical, Square }; enum { Blur, Dark, Black };
static constexpr double kShort = .1;                       // no part gets shorter than this

struct Project {
  std::vector<std::wstring> files; std::vector<Part> parts; std::vector<Words> words; int shape = Vertical, back = Blur; bool split = false; float share = .36f, game = 1, song = .6f, mic = 1; std::wstring music; double songAt = 0;
  double total() const { double t = 0; for (auto& p : parts) t += p.len(); return t; }
  double start(int i) const { double t = 0; for (int k = 0; k < i && k < int(parts.size()); k++) t += parts[k].len(); return t; }
  int at(double T) const { double t = 0; for (size_t i = 0; i < parts.size(); i++) { t += parts[i].len(); if (T < t - 1e-9) return int(i); } return int(parts.size()) - 1; }
  double source(double T) const { int i = at(T); if (i < 0) return 0; auto& p = parts[i]; return std::clamp(p.from + (T - start(i)) * p.speed, p.from, p.to); }
  bool joined(int i) const { if (i < 1 || i >= int(parts.size())) return false; auto &p = parts[i - 1], &q = parts[i]; return p.src == q.src && std::fabs(p.to - q.from) < 1e-4; }
  Look look(double T, bool top) const {                    // framing at a moment, sliding in from the part before when asked to
    int i = at(T); if (i < 0) return {}; Look n = top ? parts[i].b : parts[i].a; if (!parts[i].glide || i == 0) return n; Look o = top ? parts[i-1].b : parts[i-1].a; double d = std::min(.3, parts[i].len() * .6), t = std::clamp((T - start(i)) / d, 0., 1.); float k = float(1 - std::pow(1 - t, 3));
    return {std::exp(std::log(o.zoom) + (std::log(n.zoom) - std::log(o.zoom)) * k), o.x + (n.x - o.x) * k, o.y + (n.y - o.y) * k}; }
  bool cuttable(double T) const { int i = at(T); if (i < 0) return false; double l = T - start(i); return l >= kShort && parts[i].len() - l >= kShort; }
  int cutAt(double T) {                                    // index of the part that now begins at T
    int i = at(T); if (i < 0) return -1; double l = T - start(i); if (l < kShort) return i; if (parts[i].len() - l < kShort) return i + 1; Part q = parts[i]; q.from = parts[i].to = parts[i].from + l * parts[i].speed; q.glide = false; parts.insert(parts.begin() + i + 1, q); return i + 1; }
  std::pair<int, int> take(double T, double secs) { int i = cutAt(T); if (i < 0) return {0, 0}; if (i >= int(parts.size())) i = int(parts.size()) - 1; double s = start(i); int j = cutAt(std::min(total(), s + secs)); return {i, std::max(i + 1, j)}; }   // carve out a moment: parts [first, last)
  void follow(const Project& old) {                        // words stay with the moment they were put on when parts move around them
    for (auto& w : words) { double n = total(), l = w.to - w.from; if (w.all) { w.from = 0; w.to = n; continue; } int i = old.at(w.from); double s = old.source(w.from), T = w.from; bool got = false; if (i >= 0) for (size_t k = 0; k < parts.size() && !got; k++) if (parts[k].src == old.parts[i].src && s >= parts[k].from - 1e-6 && s < parts[k].to) { T = start(int(k)) + (s - parts[k].from) / parts[k].speed; got = true; } w.from = std::clamp(T, 0., std::max(0., n - .3)); w.to = std::min(n, w.from + l); } }
};

// Where the picture lands inside a pane. It never leaves a gap it doesn't have to.
inline Box place(float sw, float sh, Box p, Look l) { float s = std::max(p.w / sw, p.h / sh) * l.zoom, w = sw * s, h = sh * s; auto at = [](float p, float s, float c) { return std::clamp(p / 2 - c * s, std::min(0.f, p - s), std::max(0.f, p - s)); }; return {p.x + at(p.w, w, l.x), p.y + at(p.h, h, l.y), w, h}; }
inline float whole(float sw, float sh, float pw, float ph) { return std::min(pw / sw, ph / sh) / std::max(pw / sw, ph / sh); }     // the zoom that shows everything
inline Look settle(float sw, float sh, float pw, float ph, Look l) { float lo = whole(sw, sh, pw, ph); l.zoom = std::clamp(l.zoom, lo, 6.f); Box b = place(sw, sh, {0, 0, pw, ph}, l); l.x = (pw / 2 - b.x) / b.w; l.y = (ph / 2 - b.y) / b.h; return l; }   // pull the point back to where the picture really is
inline Box pane(const Project& p, Box f, bool top) { if (!p.split || p.shape == Original) return f; float h = std::round(f.h * p.share); return top ? Box{f.x, f.y, f.w, h} : Box{f.x, f.y + h, f.w, f.h - h}; }

// ---------- sound ----------
using Pcm = std::shared_ptr<std::vector<int16_t>>;         // 48 kHz stereo
inline void mix(const Project& p, const std::vector<Pcm>& clips, const Pcm& music, int64_t at, int n, int16_t* out, const std::vector<Pcm>& mics = {}) {   // mics: your voice on its own, when the clip has it
  const double total = p.total(); int i = -1; double s0 = 0, s1 = -1; bool in = false, tail = false; const double ramp = .003;
  for (int k = 0; k < n; k++) { double T = (at + k) / 48000., v[2] = {}; if (T < total) { if (T >= s1 || i < 0) { i = p.at(T); s0 = p.start(i); s1 = s0 + p.parts[i].len(); in = i > 0 && !(p.joined(i) && p.parts[i-1].speed == p.parts[i].speed); tail = i + 1 < int(p.parts.size()) && !(p.joined(i + 1) && p.parts[i+1].speed == p.parts[i].speed); }
      const Part& q = p.parts[i]; for (int way = 0; way < 2; way++) { auto& set = way ? mics : clips; const double gain = way ? p.mic : p.game; if (q.src >= int(set.size()) || !set[q.src] || gain <= 0) continue; auto& c = *set[q.src]; double x = (q.from + (T - s0) * q.speed) * 48000, g = gain; size_t a = size_t(x); double f = x - a; if (in && T - s0 < ramp) g *= (T - s0) / ramp; if (tail && s1 - T < ramp) g *= (s1 - T) / ramp; if ((a + 2) * 2 <= c.size()) for (int h = 0; h < 2; h++) v[h] += (c[a*2+h] * (1 - f) + c[a*2+2+h] * f) * g; }
      if (music && p.song > 0) { size_t a = size_t(std::max(0., (p.songAt + T) * 48000)); double g = p.song * std::min({1., T / .03, (total - T) / .8}); if ((a + 1) * 2 <= music->size()) for (int h = 0; h < 2; h++) v[h] += (*music)[a*2+h] * g; } }
    for (int h = 0; h < 2; h++) { double x = v[h] / 32768, m = std::fabs(x); if (m > .85) x = std::copysign(.85 + .15 * std::tanh((m - .85) / .15), x); out[k*2+h] = int16_t(std::lround(x * 32767)); } }
}

// ---------- picture ----------
inline void backdrop(const uint8_t* px, int w, int h, std::vector<uint8_t>& out, int& W, int& H) {   // a soft, dim copy of the frame, small enough to be nearly free
  const int a = 40, b = std::max(8, a * h / w); std::vector<float> s(size_t(a) * b * 3), t(s.size()); for (int y = 0; y < b; y++) for (int x = 0; x < a; x++) { int c[3] = {}, n = 0; for (int j = y * h / b; j < (y + 1) * h / b; j += std::max(1, h / b / 6)) for (int i = x * w / a; i < (x + 1) * w / a; i += std::max(1, w / a / 6)) { const uint8_t* q = px + (size_t(j) * w + i) * 4; c[0] += q[0]; c[1] += q[1]; c[2] += q[2]; n++; } for (int k = 0; k < 3; k++) s[(y * a + x) * 3 + k] = float(c[k]) / std::max(1, n); }
  for (int r = 0; r < 2; r++) { for (int y = 0; y < b; y++) for (int x = 0; x < a; x++) for (int k = 0; k < 3; k++) { float v = 0; for (int d = -2; d <= 2; d++) v += s[(y * a + std::clamp(x + d, 0, a - 1)) * 3 + k]; t[(y * a + x) * 3 + k] = v / 5; } for (int y = 0; y < b; y++) for (int x = 0; x < a; x++) for (int k = 0; k < 3; k++) { float v = 0; for (int d = -2; d <= 2; d++) v += t[(std::clamp(y + d, 0, b - 1) * a + x) * 3 + k]; s[(y * a + x) * 3 + k] = v / 5; } }
  W = a * 6; H = b * 6; out.resize(size_t(W) * H * 4); static const auto wt = [] { std::vector<float> o(24); for (int i = 0; i < 6; i++) { float f = (i + .5f) / 6; o[i*4] = (1-f)*(1-f)*(1-f)/6; o[i*4+1] = (3*f*f*f - 6*f*f + 4)/6; o[i*4+2] = (-3*f*f*f + 3*f*f + 3*f + 1)/6; o[i*4+3] = f*f*f/6; } return o; }();
  std::vector<float> m(size_t(W) * b * 3); for (int y = 0; y < b; y++) for (int x = 0; x < W; x++) for (int k = 0; k < 3; k++) { float v = 0; for (int d = 0; d < 4; d++) v += wt[x % 6 * 4 + d] * s[(y * a + std::clamp(x / 6 + d - 1, 0, a - 1)) * 3 + k]; m[(y * W + x) * 3 + k] = v; }
  for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { uint8_t* o = &out[(size_t(y) * W + x) * 4]; for (int k = 0; k < 3; k++) { float v = 0; for (int d = 0; d < 4; d++) v += wt[y % 6 * 4 + d] * m[(std::clamp(y / 6 + d - 1, 0, b - 1) * W + x) * 3 + k]; o[k] = uint8_t(std::clamp(v * .6f + 4, 0.f, 255.f)); } o[3] = 255; } }
inline void toNv12(const uint8_t* s, int pitch, int w, int y0, int y1, int h, uint8_t* o) {   // BT.709, rows y0 to y1 (both even)
  for (int y = y0; y < y1; y += 2) { const uint8_t *a = s + size_t(y) * pitch, *b = a + pitch; uint8_t *Y = o + size_t(y) * w, *Z = Y + w, *C = o + size_t(h + y / 2) * w; for (int x = 0; x < w; x++) { Y[x] = uint8_t((11966 * a[x*4+2] + 40254 * a[x*4+1] + 4064 * a[x*4] + 1081344) >> 16); Z[x] = uint8_t((11966 * b[x*4+2] + 40254 * b[x*4+1] + 4064 * b[x*4] + 1081344) >> 16); }
    for (int x = 0; x < w; x += 2) { int B = a[x*4] + a[x*4+4] + b[x*4] + b[x*4+4], G = a[x*4+1] + a[x*4+5] + b[x*4+1] + b[x*4+5], R = a[x*4+2] + a[x*4+6] + b[x*4+2] + b[x*4+6]; C[x] = uint8_t((-6596 * R - 22189 * G + 28785 * B + 33685504) >> 18); C[x+1] = uint8_t((28785 * R - 26145 * G - 2640 * B + 33685504) >> 18); } } }

// ---------- saving your place ----------
inline std::wstring pack(const Project& p) { std::wstring o = L"nabbed edit 1\n"; wchar_t b[400]; auto esc = [](const std::wstring& s) { std::wstring q; for (auto c : s) if (c == L'\\') q += L"\\\\"; else if (c == L'\n') q += L"\\n"; else q += c; return q; };
  swprintf(b, 400, L"frame %d %d %d %.4f %.3f %.3f %.3f\n", p.shape, p.back, int(p.split), p.share, p.game, p.song, p.songAt); o += b; swprintf(b, 400, L"mic %.3f\n", p.mic); o += b; for (auto& f : p.files) o += L"file " + esc(f) + L"\n"; if (!p.music.empty()) o += L"music " + esc(p.music) + L"\n";
  for (auto& q : p.parts) { swprintf(b, 400, L"part %d %.6f %.6f %.3f %.4f %.4f %.4f %.4f %.4f %.4f %d\n", q.src, q.from, q.to, q.speed, q.a.zoom, q.a.x, q.a.y, q.b.zoom, q.b.x, q.b.y, int(q.glide)); o += b; }
  for (auto& w : p.words) { swprintf(b, 400, L"words %.4f %.4f %d %.4f %.4f %.4f %d %d ", w.from, w.to, int(w.all), w.x, w.y, w.size, w.style, w.color); o += b + esc(w.s) + L"\n"; } return o; }
inline bool unpack(const std::wstring& s, Project& p) { if (s.find(L" edit 1\n") > 8) return false; Project o; auto un = [](const std::wstring& s) { std::wstring q; for (size_t i = 0; i < s.size(); i++) if (s[i] == L'\\' && i + 1 < s.size()) q += s[++i] == L'n' ? L'\n' : s[i]; else q += s[i]; return q; };
  for (size_t i = 0; i < s.size();) { size_t e = s.find(L'\n', i); if (e == std::wstring::npos) e = s.size(); std::wstring l = s.substr(i, e - i); i = e + 1; int x, y, z, g = 0, n = 0; if (l.rfind(L"file ", 0) == 0) o.files.push_back(un(l.substr(5))); else if (l.rfind(L"music ", 0) == 0) o.music = un(l.substr(6));
    else if (l.rfind(L"frame ", 0) == 0) { if (swscanf(l.c_str(), L"frame %d %d %d %f %f %f %lf", &x, &y, &z, &o.share, &o.game, &o.song, &o.songAt) != 7) return false; o.shape = std::clamp(x, 0, 2); o.back = std::clamp(y, 0, 2); o.split = z; }
    else if (l.rfind(L"mic ", 0) == 0) swscanf(l.c_str(), L"mic %f", &o.mic);
    else if (l.rfind(L"part ", 0) == 0) { Part q; if (swscanf(l.c_str(), L"part %d %lf %lf %lf %f %f %f %f %f %f %d", &q.src, &q.from, &q.to, &q.speed, &q.a.zoom, &q.a.x, &q.a.y, &q.b.zoom, &q.b.x, &q.b.y, &g) != 11) return false; q.glide = g; if (!(q.to > q.from) || !(q.speed >= .1 && q.speed <= 8) || !(q.a.zoom > .01f) || !(q.b.zoom > .01f)) return false; o.parts.push_back(q); }
    else if (l.rfind(L"words ", 0) == 0) { Words w; if (swscanf(l.c_str(), L"words %lf %lf %d %f %f %f %d %d %n", &w.from, &w.to, &z, &w.x, &w.y, &w.size, &w.style, &w.color, &n) != 8) return false; w.all = z; w.style = std::clamp(w.style, 0, 3); w.color = std::clamp(w.color, 0, 5); w.s = un(n < int(l.size()) ? l.substr(n) : L""); o.words.push_back(w); } }
  if (o.parts.empty()) return false; for (auto& q : o.parts) if (q.src < 0 || q.src >= int(o.files.size())) return false; p = o; return true; }

// ---------- finished edits, made from the moments in a session ----------
struct Mark { double at = 0; std::wstring name; }; struct Found { std::wstring file; double secs = 0; std::vector<Mark> marks; };
inline int worth(const std::wstring& n) { std::wstring s; for (auto c : n) s += wchar_t(c < 128 ? tolower(c) : c); auto has = [&](std::initializer_list<const wchar_t*> l) { for (auto* x : l) if (s.find(x) != std::wstring::npos) return true; return false; }; return has({L"ace", L"penta", L"rampage", L"team wipe", L"nuclear", L"wiped"}) ? 6 : has({L"quad", L"ultra", L"4 kill", L"best play", L"play of"}) ? 5 : has({L"triple", L"3 kill", L"hat trick", L"baron", L"epic"}) ? 4 : has({L"double", L"2 kill", L"goal", L"knockout", L"k.o"}) ? 3 : has({L"win", L"victory", L"champion"}) ? 2 : 1; }
inline Words title(const std::wstring& n, double from, double to) { Words w; for (auto c : n) w.s += wchar_t(c < 128 ? toupper(c) : c); w.all = false; w.from = from; w.to = to; w.style = 2; w.size = .105f; w.y = .2f; return w; }
inline void base(Project& p, const Project* look) { if (look && !look->parts.empty()) { p.shape = look->shape; p.back = look->back; p.split = look->split; p.share = look->share; } }
inline Part shaped(const Project* look) { Part q; if (look && !look->parts.empty()) q.a = look->parts[0].a, q.b = look->parts[0].b; else q.a.zoom = .5f; return q; }
// One clip: the build-up, the moment slowed down and closer, then back out. Triggers fire just after the moment itself, so the slow part sits a little before.
inline Project single(const Found& f, const Project* look = nullptr) { Project p; base(p, look); p.files = {f.file}; Part q = shaped(look); if (f.marks.empty()) { q.from = std::max(0., f.secs - 12); q.to = f.secs; p.parts = {q}; return p; }
  size_t b = 0; for (size_t i = 1; i < f.marks.size(); i++) if (worth(f.marks[i].name) >= worth(f.marks[b].name)) b = i; const double m = std::clamp(f.marks[b].at, 0., f.secs), first = std::min(m, f.marks[0].at); double a = std::max(0., first - 5), z = std::min(f.secs, m + 3), s0 = std::max(a, m - 1.3), s1 = std::min(z, m - .3);
  if (z - a < 1) { q.from = std::max(0., f.secs - 12); q.to = f.secs; p.parts = {q}; return p; } if (s1 - s0 < .4 || s0 - a < .4 || z - s1 < .4) { q.from = a; q.to = z; p.parts = {q}; p.words = {title(f.marks[b].name, std::max(0., m - a - .6), std::min(z - a, m - a + 2))}; return p; }
  Part x = q; x.from = a; x.to = s0; Part y = q; y.from = s0; y.to = s1; y.speed = .5; y.glide = true; y.a.zoom *= 1.5f; Part w = q; w.from = s1; w.to = z; w.glide = true; p.parts = {x, y, w}; const double t = p.start(2); p.words = {title(f.marks[b].name, t - .25, std::min(p.total(), t + 2.2))}; return p; }
// A whole session: the best moments in the order they happened, quick cuts, the biggest one saved for last.
inline Project reel(std::vector<Found> v, const Project* look = nullptr, size_t most = 6) { Project p; base(p, look); v.erase(std::remove_if(v.begin(), v.end(), [](const Found& f) { return f.marks.empty() || f.secs < 1; }), v.end()); if (v.empty()) return p; auto top = [](const Found& f) { int m = 0; for (auto& k : f.marks) m = std::max(m, worth(k.name)); return m; };
  std::vector<size_t> o(v.size()); for (size_t i = 0; i < o.size(); i++) o[i] = i; std::stable_sort(o.begin(), o.end(), [&](size_t a, size_t b) { return top(v[a]) > top(v[b]); }); const size_t best = o[0]; if (o.size() > most) o.resize(most); std::sort(o.begin(), o.end()); o.erase(std::find(o.begin(), o.end(), best)); o.push_back(best);
  for (size_t i : o) { const bool last = i == best; Project s = single(v[i], look); int src = int(p.files.size()); p.files.push_back(v[i].file); const double t = p.total(); if (last) { for (auto q : s.parts) { if (q.from == s.parts[0].from && s.parts.size() == 3) q.from = std::max(q.from, q.to - 2.5); q.src = src; p.parts.push_back(q); } const double cut = s.total() - (p.total() - t); for (auto w : s.words) { w.from = std::max(0., w.from - cut) + t; w.to = std::min(p.total(), w.to - cut + t); p.words.push_back(w); } }
    else { size_t b = 0; for (size_t k = 1; k < v[i].marks.size(); k++) if (worth(v[i].marks[k].name) > worth(v[i].marks[b].name)) b = k; double m = std::clamp(v[i].marks[b].at, 0., v[i].secs); Part q = shaped(look); q.src = src; q.from = std::max(0., m - 2.8); q.to = std::min(v[i].secs, m + .9); if (q.to - q.from < .5) q.from = std::max(0., q.to - 2); p.parts.push_back(q); const double e = p.total(); p.words.push_back(title(v[i].marks[b].name, std::max(t, e - 1.5), e)); } } return p; }

// ---------- cutting on the beat ----------
struct Beat { double every = 0, first = 0; };
inline Beat beats(const std::vector<int16_t>& s, double from, double secs) {   // tempo and phase from how sharply the sound rises
  const int hop = 480; const size_t a = size_t(std::max(0., from) * 48000), n = std::min(size_t(secs * 100), s.size() / 2 > a ? (s.size() / 2 - a) / hop : 0); Beat r; if (n < 300) return r; std::vector<double> e(n), o(n); double lo = 0; for (size_t i = 0; i < n; i++) { double x = 0, y = 0; for (int k = 0; k < hop; k++) { double v = (s[(a + i * hop + k) * 2] + s[(a + i * hop + k) * 2 + 1]) / 65536.; lo += (v - lo) * .02; x += lo * lo; y += v * v; } e[i] = std::log(1e-5 + x * 4 + y); } for (size_t i = 2; i < n; i++) o[i] = std::max(0., e[i] - .5 * (e[i-1] + e[i-2])); double mean = 0; for (auto v : o) mean += v; mean /= n; if (mean < 1e-6) return r; for (auto& v : o) v -= mean;
  double best = 0; int lag = 0; for (int L = 33; L <= 100; L++) { double c = 0; for (int h = 1; h <= 4; h++) { double q = 0; for (size_t i = 0; i + L * h < n; i++) q += o[i] * std::max({o[i + L * h], i + L * h + 1 < n ? o[i + L * h + 1] * .8 : 0., o[i + L * h - 1] * .8}); c += q / (n - L * h); } c *= std::exp(-.5 * std::pow(std::log2(L / 48.) / .9, 2)); if (c > best) best = c, lag = L; } if (!lag || best <= 0) return r;
  double top = -1e300; for (double P = lag - 1.2; P <= lag + 1.2; P += .01) for (double f = 0; f < P; f += 1) { double q = 0; for (double t = f; t < n - 1; t += P) q += o[size_t(t + .5)]; q /= n / P; if (q > top) top = q, r.every = P / 100, r.first = f / 100; } if (top < mean * 1.2) return Beat(); return r; }
inline bool onBeat(Project& p, Beat b, const std::vector<double>& secs) {   // nudges every cut to the nearest beat by making parts a touch longer or shorter
  if (b.every <= 0 || p.parts.size() < 2) return false; const Project old = p; for (size_t k = 0; k + 1 < p.parts.size(); k++) { auto& q = p.parts[k]; const bool j = p.joined(int(k + 1)); const double s = p.start(int(k)), t = s + q.len(); double want = std::round((t - b.first) / b.every) * b.every + b.first; for (int tries = 0; tries < 6; tries++, want += want <= s + .3 ? b.every : -b.every) { double to = q.from + (want - s) * q.speed, most = j ? p.parts[k+1].to - .3 * p.parts[k+1].speed : secs[q.src]; if (want > s + .3 && to <= most + 1e-9) { q.to = to; if (j) p.parts[k+1].from = to; break; } } } p.follow(old); return true; }
}
