// Spots a sudden reaction (a yell, a burst of laughter) against how loud that person normally talks.
#pragma once
#include <cmath>
#include <cstdint>
struct React {
  double base = -34, acc = 0; int n = 0, wait = 0, heard = 0; uint32_t hist = 0;
  bool feed(const int16_t* d, int frames, int picky) {            // stereo 48 kHz; picky 0 = only huge, 2 = more moments
    static const double over[3] = {12.5, 9.5, 7}; bool fire = false;
    for (int i = 0; i < frames; i++) { double s = d ? (d[i*2] + d[i*2+1]) / 65536.0 : 0; acc += s * s; if (++n < 960) continue;
      double db = 10 * std::log10(acc / 960 + 1e-12); acc = 0; n = 0; if (wait > 0) { wait--; continue; }
      bool warm = heard < 300; if (db > -55 && warm) { heard++; base += (db - base) * (db > base ? .08 : db > base - 15 ? .03 : .004); hist = 0; continue; }   // first few seconds of talking: just learn
      bool hot = db > std::max(base + over[picky], -32.0); hist = (hist << 1) | hot;
      if (db > -55) base += (db - base) * (db > base - 15 ? .008 : .001);  // learns your talking level, slowly
      if (__builtin_popcount(hist & 0x3FFFFFFF) >= 14) { fire = true; hist = 0; wait = 1500; } }    // 0.3 s loud within 0.6 s, then rest 30 s
    return fire;
  }
};
