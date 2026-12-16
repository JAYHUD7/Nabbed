// How busy the game sounds, in quarter seconds: loud for its own standards means gunfire, explosions, a crowd. Pure logic, so it can be tested.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <mutex>
#include <vector>
struct Loudness {
  std::mutex m; std::deque<std::pair<int64_t, float>> bins; double sum = 0; int64_t at = 0, n = 0;   // times in 100 ns
  void hear(const int16_t* s, int frames, int64_t t) {   // stereo
    if (!at || t - at > 7500000) sum = 0, n = 0, at = t;   // first sound, or after a stretch with none: start a new bin here
    for (int i = 0; i < frames * 2; i++) sum += double(s[i]) * s[i]; n += frames * 2; if (t - at < 2500000) return;
    std::lock_guard<std::mutex> l(m); bins.push_back({at, float(std::sqrt(sum / std::max<int64_t>(n, 1)))}); while (bins.size() > 600) bins.pop_front(); sum = 0; n = 0; at = t; }
  bool busy(int64_t a, int64_t b) {                    // anywhere between a and b
    std::lock_guard<std::mutex> l(m); if (bins.size() < 40) return false; std::vector<float> v; v.reserve(bins.size()); for (auto& x : bins) v.push_back(x.second); std::nth_element(v.begin(), v.begin() + v.size() / 2, v.end()); const float bar = std::max(v[v.size() / 2] * 2.2f, 350.f);
    for (auto& x : bins) if (x.first >= a && x.first <= b && x.second > bar) return true; return false; }
  int64_t startOf(int64_t t, int64_t from, int64_t room) { while (from > t - room + 10000000 && busy(from - 30000000, from)) from -= 10000000; return from; }   // the action was already going at from: go back to where it began, but not past room
  bool keepRolling(int64_t from, int64_t to, int64_t latest, int64_t most) { return to + 20000000 <= latest && to + 20000000 - from <= most && busy(to - 20000000, to); }   // still loud at the end: two more seconds
};
