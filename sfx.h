// Sound effects, made from scratch when they're needed. Nothing to download, nothing to license.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <vector>
namespace sfx {
static const wchar_t* const kNames[] = {L"Boom", L"Hit", L"Bass drop", L"Whoosh", L"Riser", L"Glitch", L"Ding", L"Pop", L"Shutter", L"Heartbeat", L"Air horn", L"Wrong"}; enum { kCount = 12 };
inline std::vector<int16_t> make(const std::wstring& name) {   // 48 kHz stereo
  int id = -1; for (int i = 0; i < kCount; i++) if (name == kNames[i]) id = i; if (id < 0) return {}; static const double len[] = {1.7, .4, 1.9, .62, 1.8, .45, 1.5, .13, .22, 1.05, 1.15, .75}; const double L = len[id], R = 48000, pi2 = 6.283185307; const size_t n = size_t(L * R); std::vector<double> a(n), b(n); std::mt19937 g(7); auto noise = [&] { return g() / 2147483648. - 1; };
  double ph = 0, lp = 0, lo = 0, bd = 0, q[6] = {}; auto thump = [&](double t, double hi, double low, double fall, double fade) { if (t < 0) return 0.; return std::sin(pi2 * (low * t + (hi - low) / fall * (1 - std::exp(-t * fall)))) * std::exp(-t * fade) * std::min(1., t / .002); };
  for (size_t i = 0; i < n; i++) { const double t = i / R, u = t / L, z = noise(); double v = 0, pan = 0; switch (id) {
    case 0: lp += (z - lp) * .03 * std::exp(-t * 1.5); v = std::tanh(2.2 * thump(t, 130, 38, 9, 2.4) + lp * 5 * std::exp(-t * 6)); break;
    case 1: lp += (z - lp) * .35; v = std::tanh(2.4 * thump(t, 260, 62, 30, 11) + lp * 1.6 * std::exp(-t * 55)); break;
    case 2: ph += pi2 * (30 + 150 * std::pow(1 - u, 2.2)) / R; v = std::tanh(1.8 * std::sin(ph)) * std::min(1., t / .01) * std::pow(1 - u, .7); break;
    case 3: case 4: { const double f = id == 3 ? 350 + 2600 * std::pow(std::sin(pi2 / 2 * u), 2) : 300 + 5200 * u * u, k = 2 * std::sin(pi2 / 2 * f / R); lo += k * bd; const double h = z - lo - .55 * bd; bd += k * h; if (id == 3) { v = bd * std::pow(std::sin(pi2 / 2 * u), 1.6); pan = u * 1.4 - .7; } else { ph += pi2 * (180 + 1100 * u * u) / R; v = (bd * .7 + .35 * std::sin(ph) + .18 * std::sin(ph * 2.01)) * u * u * std::min(1., (1 - u) / .02); } break; }
    case 5: { const int s = int(t / .032); if (!(i % 1536)) q[0] = 90 + (g() % 1900), q[1] = g() % 4 ? 1 : 0, q[2] = g() % 3; ph += q[0] / R; v = q[1] * (q[2] > 1 ? z * .6 : std::fmod(ph, 1.) < .5 ? .6 : -.6) * (1 - u * .4); pan = s % 2 ? .5 : -.5; break; }
    case 6: for (int k = 0; k < 4; k++) { static const double f[] = {1318.5, 2637, 3955.5, 5401}, w[] = {1, .5, .22, .12}, d[] = {3.2, 4.6, 7, 11}; v += w[k] * std::sin(pi2 * f[k] * t) * std::exp(-t * d[k]); } v *= std::min(1., t / .001); break;
    case 7: ph += pi2 * (260 + 900 * u) / R; v = std::sin(ph) * std::pow(1 - u, 2) * std::min(1., t / .002); break;
    case 8: { auto tick = [&](double at, double k) { return t < at ? 0 : std::exp(-(t - at) * k); }; lp += (z - lp) * .6; v = lp * (tick(.004, 130) + .75 * tick(.085, 70)) + .3 * thump(t - .085, 420, 160, 60, 60); break; }
    case 9: v = std::tanh(2 * thump(t, 95, 44, 22, 13) + 1.5 * thump(t - .27, 82, 40, 22, 12)); break;
    case 10: { static const double f[] = {466.2, 469, 587.3, 698.5, 702}; for (int k = 0; k < 5; k++) { q[k] = std::fmod(q[k] + f[k] * (1 - .03 * std::exp(-t * 30)) / R, 1.); v += (q[k] * 2 - 1) * .25; } lp += (v - lp) * .42; v = std::tanh(lp * 2) * std::min({1., t / .012, (L - t) / .09}); break; }
    default: { const double c = std::fmod(t, .38); ph += 148 / R; v = t > .1 && c > .28 ? 0 : (std::fmod(ph, 1.) < .5 ? .5 : -.5) + (std::fmod(ph * 1.06, 1.) < .5 ? .4 : -.4); lp += (v - lp) * .3; v = lp * std::min(1., (L - t) / .02); } }
    v *= std::min({1., t / .001, (L - t) / .008}); a[i] = v * (1 - std::max(0., pan)); b[i] = v * (1 + std::min(0., pan)); }
  double top = 1e-9; for (size_t i = 0; i < n; i++) top = std::max({top, std::fabs(a[i]), std::fabs(b[i])}); std::vector<int16_t> o(n * 2); for (size_t i = 0; i < n; i++) o[i*2] = int16_t(a[i] / top * 25000), o[i*2+1] = int16_t(b[i] / top * 25000); return o; }
}
