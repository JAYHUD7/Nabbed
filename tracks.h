// The pro editor's building blocks: keyframes with easing, speed curves, layers stacked over the main video, sound clips on their own tracks, and colour.
// No Windows in here, so all of it can be tested anywhere. cut.h's Project holds these.
#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>
namespace cut {
enum { Linear, Smooth, EaseIn, EaseOut, Hold, kEases };   // how a value travels from one keyframe to the next
inline double ease(int e, double t) { t = std::clamp(t, 0., 1.); switch (e) { case Smooth: return t * t * (3 - 2 * t); case EaseIn: return t * t * t; case EaseOut: return 1 - std::pow(1 - t, 3); case Hold: return 0; default: return t; } }
struct Key { double t = 0; float v = 0; int e = Smooth; };   // t: seconds from the start of whatever owns the curve
struct Curve {                                             // a value that can change over time. No keys: it stays at base
  float base = 0; std::vector<Key> k;
  Curve() = default; Curve(float b) : base(b) {}
  bool moves() const { return k.size() > 1; }
  float at(double t) const { if (k.empty()) return base; if (t <= k.front().t) return k.front().v; if (t >= k.back().t) return k.back().v; size_t i = 1; while (i < k.size() && k[i].t < t) i++; const Key &a = k[i - 1], &b = k[i]; const double d = b.t - a.t; if (d <= 1e-9) return b.v; return float(a.v + (b.v - a.v) * ease(a.e, (t - a.t) / d)); }
  void set(double t, float v, int e = Smooth) { if (k.empty()) { base = v; } for (auto& x : k) if (std::fabs(x.t - t) < 1e-3) { x.v = v; x.e = e; return; } k.push_back({t, v, e}); std::sort(k.begin(), k.end(), [](const Key& a, const Key& b) { return a.t < b.t; }); }
  bool drop(double t) { for (size_t i = 0; i < k.size(); i++) if (std::fabs(k[i].t - t) < 1e-3) { k.erase(k.begin() + i); if (k.size() == 1) { base = k[0].v; k.clear(); } return true; } return false; }
  void shift(double by, double lo, double hi) { std::vector<Key> o; for (auto x : k) { x.t += by; if (x.t >= lo - 1e-6 && x.t <= hi + 1e-6) o.push_back(x); } if (o.empty() && !k.empty()) base = at(lo - by); k = o; }   // move keys with a trim, dropping the ones that fall off
};

// Speed that changes over time. Keys are in clip seconds (where in the source), values are speed (1 = normal).
// The edit's clock and the clip's clock are tied by: edit time = the integral of 1 / speed over clip time.
struct Speed {
  Curve c{1};
  bool moves() const { return c.moves(); }
  static constexpr int kSteps = 64;                        // per second of clip; plenty for smooth ramps
  double editLen(double from, double to) const { if (!moves()) return (to - from) / std::max(.05f, c.base); double t = 0, s = from; const double h = 1. / kSteps; while (s < to - 1e-9) { const double n = std::min(to, s + h), m = (s + n) / 2; t += (n - s) / std::max(.05, double(c.at(m))); s = n; } return t; }
  double clipAt(double from, double to, double T) const {  // clip time reached after T seconds of edit time
    if (!moves()) return std::clamp(from + T * std::max(.05f, c.base), from, to); double t = 0, s = from; const double h = 1. / kSteps; while (s < to - 1e-9) { const double n = std::min(to, s + h), m = (s + n) / 2, sp = std::max(.05, double(c.at(m))), d = (n - s) / sp; if (t + d >= T) return s + (T - t) * sp; t += d; s = n; } return to; }
  float at(double clip) const { return std::max(.05f, c.at(clip)); }
};

struct Win { int shape = 0; bool inv = false; float x = .5f, y = .5f, w = .5f, h = .5f, soft = .3f, rot = 0; bool operator==(const Win& o) const { return shape == o.shape && inv == o.inv && x == o.x && y == o.y && w == o.w && h == o.h && soft == o.soft && rot == o.rot; } };
struct Qual { bool on = false, inv = false, feather = true; int col = 0x808080; float tol = .2f; };   // the qualifier: the node's grade only where the picture is near this colour   // a power window: 0 none, 1 circle, 2 rectangle. x y: middle, w h: size, all parts of the frame
struct Color {                                             // plain colour fixes on top of the look (tone). 0 means unchanged
  float exposure = 0, contrast = 0, saturation = 0, temperature = 0, tint = 0, highlights = 0, shadows = 0, vignette = 0;
  float lift[4] = {}, gamma[4] = {}, gain[4] = {}, offset[4] = {}; std::vector<float> curve[4]; float mix[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}; Win win; Qual qual; std::vector<float> hc[4]; float blur = 0, sharpen = 0;   // hc: hue vs hue, hue vs sat, hue vs lum, lum vs sat as x y pairs, .5 is unchanged   // the Blur palette: 0 to 1 each   // mix: the RGB mixer, each output channel out of red, green, blue. wheels: red, green, blue, then all three. curves: all, red, green, blue as x y pairs between 0 and 1
  bool primaries() const { for (int i = 0; i < 4; i++) if (lift[i] || gamma[i] || gain[i] || offset[i] || !curve[i].empty()) return true; return false; }
  bool mixed() const { for (int r = 0; r < 3; r++) for (int k = 0; k < 3; k++) if (std::fabs(mix[r][k] - (r == k ? 1.f : 0.f)) > 1e-5f) return true; return false; }
  bool hued() const { for (auto& v : hc) if (v.size() >= 2) return true; return false; }
  bool plain() const { return !hued() && !blur && !sharpen && !mixed() && !exposure && !contrast && !saturation && !temperature && !tint && !highlights && !shadows && !vignette && !primaries(); }
};
// 3x4 colour matrix the renderer applies per pixel, from the fixes that are straight lines. Highlights, shadows and vignette are curves, done in the shader.
inline void colorMatrix(const Color& c, float m[3][4]) {
  const float gain = std::pow(2.f, c.exposure), con = 1 + c.contrast, sat = 1 + c.saturation; const float lr = .2126f, lg = .7152f, lb = .0722f;
  const float wr = 1 + c.temperature * .12f + c.tint * .04f, wg = 1 - c.tint * .08f, wb = 1 - c.temperature * .12f + c.tint * .04f; const float w[3] = {wr, wg, wb};
  for (int r = 0; r < 3; r++) { for (int k = 0; k < 3; k++) { const float lum = k == 0 ? lr : k == 1 ? lg : lb; m[r][k] = ((1 - sat) * lum + (r == k ? sat : 0)) * con * gain * w[r]; } m[r][3] = (1 - con) * .5f; }
  if (c.mixed()) { float o[3][4]; for (int r = 0; r < 3; r++) for (int k = 0; k < 4; k++) { float v = 0; for (int j = 0; j < 3; j++) v += c.mix[r][j] * m[j][k]; o[r][k] = v; } for (int r = 0; r < 3; r++) for (int k = 0; k < 4; k++) m[r][k] = o[r][k]; } }

enum { Normal, Screen, Add, Multiply, Overlay, kBlends };
struct Crop { float l = 0, t = 0, r = 0, b = 0; bool none() const { return !l && !t && !r && !b; } };   // share cut off each side
struct Move {                                              // where a layer sits: centre in the frame (0-1), size as share of the frame's width, turn in degrees
  Curve x{.5f}, y{.5f}, size{1}, turn{0}, opacity{1};
};
struct Layer {                                             // a video, picture or second clip stacked over the main track
  int track = 1, src = 0; double at = 0, from = 0, to = 0; Speed speed; Move move; Crop crop; Color color; int blend = Normal; float round = 0, border = 0; int borderColor = 0xFFFFFF; float vol = 0; bool shadow = false;   // track 1 sits just above the main video. vol: its own sound, off by default
  std::wstring pic;                                        // a still picture instead of a clip, when set
  double len() const { return pic.empty() ? speed.editLen(from, to) : to - from; }
  double end() const { return at + len(); }
  bool on(double T) const { return T >= at - 1e-9 && T < end(); }
  double clip(double T) const { return pic.empty() ? speed.clipAt(from, to, T - at) : 0; }
};
struct Sound {                                             // a sound clip on its own track: music, a voice line, an effect
  int track = 0; std::wstring file; double at = 0, from = 0, to = 0; Curve gain{1}; double fadeIn = 0, fadeOut = 0; bool duck = false;   // duck: dips when people talk
  double len() const { return to - from; } double end() const { return at + len(); }
  float level(double T) const { if (T < at || T >= end()) return 0; const double t = T - at, l = len(); float g = gain.at(t); if (fadeIn > 0 && t < fadeIn) g *= float(t / fadeIn); if (fadeOut > 0 && l - t < fadeOut) g *= float((l - t) / fadeOut); return g; }
};
// Lays out layers so none on the same track overlap: a clip dropped on top of another is pushed to the next free track.
inline int freeTrack(const std::vector<Layer>& v, int want, double a, double b, int skip = -1) { for (int t = std::max(1, want); t < 16; t++) { bool ok = true; for (size_t i = 0; i < v.size(); i++) if (int(i) != skip && v[i].track == t && a < v[i].end() - 1e-6 && b > v[i].at + 1e-6) { ok = false; break; } if (ok) return t; } return want; }
inline int freeTrack(const std::vector<Sound>& v, int want, double a, double b, int skip = -1) { for (int t = std::max(0, want); t < 16; t++) { bool ok = true; for (size_t i = 0; i < v.size(); i++) if (int(i) != skip && v[i].track == t && a < v[i].end() - 1e-6 && b > v[i].at + 1e-6) { ok = false; break; } if (ok) return t; } return want; }
}
