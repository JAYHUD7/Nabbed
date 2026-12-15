// A fixed-size sound buffer on the same clock as the picture. Sound is always joined end to end; it is never dropped to fit the clock.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <mutex>
#include <vector>
struct Audio {
  std::mutex m; std::vector<int16_t> b; int64_t cap = 0, next = 0; double lag = 0; int gaps = 0;
  void reset(int secs) { std::lock_guard<std::mutex> l(m); cap = int64_t(secs) * 48000; b.assign(cap * 2, 0); b.shrink_to_fit(); next = 0; lag = 0; gaps = 0; }
  void one(int16_t x, int16_t y) { int64_t k = next % cap * 2; b[k] = x; b[k+1] = y; next++; }
  // Everything that arrived since the last call. `now` (100 ns) is when its last sample was heard.
  void put(int64_t now, const int16_t* d, int n) {
    std::lock_guard<std::mutex> l(m); if (!cap || n <= 0 || n > cap) return; const int64_t end = now / 625 * 3; if (!next) next = std::max<int64_t>(1, end - n);
    int64_t off = end - (next + n);                        // how far the clock is ahead of the sound
    if (off > 9600) { for (int64_t i = std::min(off, cap); i-- > 0;) { if (off > cap) { next += off - cap; off = cap; } one(0, 0); } lag = 0; gaps++; }   // 0.2 s: the PC really was silent
    else lag += (off - lag) * .02;
    const int fix = lag > 1400 ? 1 : lag < -1400 ? -1 : 0;   // two clocks never agree perfectly: nudge by one sample in 480, far too little to hear
    for (int i = 0; i < n; i++) { int16_t x = d ? d[i*2] : 0, y = d ? d[i*2+1] : 0; if (fix && d && i % 480 == 240 && i + 1 < n) { x = int16_t((x + d[i*2+2]) / 2); y = int16_t((y + d[i*2+3]) / 2); if (fix < 0) i++; else one(d[i*2], d[i*2+1]); } one(x, y); }
  }
  void mix(int64_t t0, std::vector<int16_t>& out) {
    mixAt(t0 / 625 * 3, out); }
  void mixAt(int64_t p, std::vector<int16_t>& out) {       // p: sample number on the clock, so long recordings can be read in pieces that join perfectly
    std::lock_guard<std::mutex> l(m); if (!cap || !next) return;
    for (size_t i = 0; i < out.size() / 2; i++) { int64_t q = p + i; if (q >= next || q < next - cap || q < 0) continue;
      for (int c = 0; c < 2; c++) { int v = out[i*2+c] + b[q % cap * 2 + c]; out[i*2+c] = int16_t(std::clamp(v, -32768, 32767)); } }
  }
};
