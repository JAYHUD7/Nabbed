#include "../cut.h"
#include <cstdio>
using namespace cut; int bad = 0, n = 0; void ok(bool c, const char* w) { n++; if (!c) { bad++; printf("BAD %s\n", w); } }
int main() {
  Curve c{2}; ok(c.at(5) == 2, "flat"); c.set(0, 0, Linear); c.set(2, 10, Linear); ok(std::fabs(c.at(1) - 5) < 1e-4, "linear mid"); ok(c.at(-1) == 0 && c.at(9) == 10, "ends");
  c.k[0].e = Smooth; ok(std::fabs(c.at(1) - 5) < 1e-4 && c.at(.5) < 2.5f, "smooth"); c.drop(2); ok(!c.moves() && c.base == 0, "drop to one");
  Speed s; ok(std::fabs(s.editLen(0, 4) - 4) < 1e-9, "speed 1"); s.c.base = .5f; ok(std::fabs(s.editLen(0, 4) - 8) < 1e-9 && std::fabs(s.clipAt(0, 4, 2) - 1) < 1e-9, "speed half");
  Speed r; r.c.set(0, 1, Linear); r.c.set(2, .25f, Linear); r.c.set(4, 1, Linear); double L = r.editLen(0, 4); ok(L > 4 && L < 16, "ramp longer"); 
  bool mono = true; double prev = -1; for (double T = 0; T <= L; T += .01) { double x = r.clipAt(0, 4, T); if (x < prev - 1e-9) mono = false; prev = x; } ok(mono, "ramp monotonic"); ok(std::fabs(r.clipAt(0, 4, L) - 4) < 1e-3, "ramp end"); ok(std::fabs(r.clipAt(0, 4, r.editLen(0, 2)) - 2) < 2e-3, "ramp inverse");
  printf("ramp len %.3f\n", L);
  Color k; float m[3][4]; colorMatrix(k, m); ok(std::fabs(m[0][0] - 1) < 1e-5 && std::fabs(m[0][1]) < 1e-5 && std::fabs(m[0][3]) < 1e-5, "identity colour");
  std::vector<Layer> v(1); v[0].track = 1; v[0].from = 0; v[0].to = 5; ok(freeTrack(v, 1, 2, 3) == 2 && freeTrack(v, 1, 5, 6) == 1, "free track");
  Sound so; so.at = 1; so.to = 4; so.fadeIn = 1; ok(so.level(.5) == 0 && std::fabs(so.level(1.5) - .5f) < 1e-4 && so.level(3) == 1, "sound fades");
  { Project p; p.files = {L"a.mp4", L"cam.mp4"}; Part q; q.to = 10; q.color.exposure = .5f; p.parts = {q}; Layer y; y.src = 1; y.at = 2; y.to = 5; y.round = .1f; y.crop.l = .2f; y.move.size.set(0, .3f); y.move.size.set(1, .6f, EaseOut); y.move.x.base = .8f; y.color.saturation = -1; p.layers.push_back(y); Layer pic; pic.pic = L"C:\\x\\logo.png"; pic.to = 3; pic.track = 2; p.layers.push_back(pic); Sound u; u.file = L"song.mp3"; u.to = 30; u.fadeOut = 2; u.duck = true; u.gain.set(0, .5f); u.gain.set(4, 1); p.sounds.push_back(u);
    Project r; ok(unpack(pack(p), r), "layers load"); ok(r.layers.size() == 2 && r.sounds.size() == 1, "counts"); ok(r.parts[0].color.exposure == .5f, "part colour"); ok(std::fabs(r.layers[0].move.size.at(.5) - p.layers[0].move.size.at(.5)) < 1e-4 && r.layers[0].move.size.k[1].e == EaseOut, "layer keys"); ok(r.layers[0].move.x.base == .8f && r.layers[0].crop.l == .2f && r.layers[0].color.saturation == -1 && std::fabs(r.layers[0].round - .1f) < 1e-4, "layer look"); ok(r.layers[1].pic == L"C:\\x\\logo.png" && r.layers[1].track == 2, "picture layer"); ok(r.sounds[0].duck && r.sounds[0].file == L"song.mp3" && std::fabs(r.sounds[0].gain.at(2) - p.sounds[0].gain.at(2)) < 1e-4, "sound track"); ok(pack(r) == pack(p), "same again"); }
  printf("%d checks, %d bad\n", n, bad); return bad; }
