// Frame pacing. Frames are sampled on a steady clock that quietly lines itself up with the game's own frames, and every clip is
// written with perfectly even timing.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
struct Pacer {
  double step = 166666.67, at = 0, gap = 0; int64_t lastShown = 0; double lastGap = 0;   // all in 100 ns
  void start(double fps, int64_t now) { step = 1e7 / fps; at = double(now) + step; gap = 0; lastShown = 0; }
  int64_t due() const { return int64_t(at); }
  void next(int64_t now) { at += step; if (at < now - step * 3) at = now + step; }        // a long stall: carry on from here instead of racing to catch up
  // shown: when the newest frame reached the screen, count: frames shown since the last look
  void saw(int64_t shown, int count) {
    if (lastShown && shown > lastShown && count > 0) { double g = double(shown - lastShown) / count; if (g > 8000 && g < step * 3) gap = gap ? gap + (g - gap) * .06 : g; }
    lastShown = shown; if (!gap) return; double m = step / gap, r = std::round(m); if (r < 1 || std::fabs(m - r) > .03 * r) return;   // only when the two rates fit together evenly
    double off = std::fmod(at - double(shown), gap); if (off < 0) off += gap; double err = off - gap * .5; at -= std::clamp(err * .08, -3000., 3000.);   // aim for the middle between two frames, where nothing can be missed or doubled
  }
};
// Nearest rate to what was asked for that the source divides into evenly (144 -> 72, 165 -> 55, 240 -> 60, a game locked at 60 -> 60).
inline double evenRate(double source, double want) { if (source < 20) return want; double best = source, cost = 1e9; for (int k = 1; k <= 12; k++) { double r = source / k, c = std::fabs(std::log(r / want)); if (r < want * .9) c += .2; if (c < cost) cost = c, best = r; } return best > want * 1.6 ? want : best; }
// Watches how fast the game really draws, and only calls it steady when it stays put.
struct Rate { int64_t t0 = 0, last = 0; int n = 0; double hz = 0, prev = 0; bool steady = false;
  bool saw(int64_t shown, int count) { if (!t0) { t0 = shown; n = 0; return false; } n += count; if (shown - t0 < 20000000) return false; prev = hz; hz = n * 1e7 / double(shown - t0); steady = prev > 0 && std::fabs(hz / prev - 1) < .02; t0 = shown; n = 0; return true; } };
// Gives the frames of one clip exactly even times. t: recorded times in, even times out. fps: the rate each frame was taken at.
inline void evenTimes(std::vector<int64_t>& t, const std::vector<float>& fps) { if (t.empty()) return; int64_t prev = t[0]; double at = 0; for (size_t i = 0; i < t.size(); i++) { if (i) { const double step = 1e7 / fps[i], n = double(t[i] - prev) / step; at += step * (n < 1.6 ? 1 : std::round(n)); } prev = t[i]; t[i] = int64_t(std::llround(at)); } }
