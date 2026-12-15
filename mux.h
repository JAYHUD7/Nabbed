// Small MP4 writer: H.264 (Annex B in) or AV1 (OBUs in) + AAC, index at the front so clips open instantly.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
using Bytes = std::vector<uint8_t>;
struct Pkt { std::shared_ptr<Bytes> d; int64_t t = 0; bool key = false; int64_t a = 0; float fps = 60; };   // t: clock, 100 ns. a: recorded time, which skips any gap
struct AacTrack { Bytes asc; std::vector<Bytes> frames; int rate = 48000; };  // 1024 samples a frame

namespace mux {
struct Nal { const uint8_t* p; size_t n; };
inline std::vector<Nal> split(const uint8_t* b, size_t n) {
  std::vector<Nal> v; size_t i = 0; const uint8_t* cur = nullptr;
  auto end = [&](const uint8_t* e) { if (!cur) return; while (e > cur && e[-1] == 0) --e; if (e > cur) v.push_back({cur, size_t(e - cur)}); };
  while (i + 3 <= n) {
    if (b[i] == 0 && b[i+1] == 0 && b[i+2] == 1) { end(b + i); cur = b + i + 3; i += 3; } else ++i;
  }
  end(b + n); return v;
}
inline int type(const Nal& n, bool hevc) { return hevc ? (n.p[0] >> 1) & 63 : n.p[0] & 31; }
inline bool isParam(int t, bool hevc) { return hevc ? (t >= 32 && t <= 35) : (t == 7 || t == 8 || t == 9); }

enum Codec { H264 = 0, HEVC = 1, AV1 = 2 };
struct Obu { int type; const uint8_t *p, *body; size_t n, len; };          // whole unit, and its payload
inline std::vector<Obu> obus(const uint8_t* b, size_t n) {
  std::vector<Obu> v; size_t i = 0; while (i < n) { size_t s = i; uint8_t h = b[i++]; if (h & 0x80) break; if (h & 4) i++; uint64_t len = 0; if (h & 2) { int sh = 0; for (;;) { if (i >= n || sh > 56) return v; uint8_t c = b[i++]; len |= uint64_t(c & 127) << sh; sh += 7; if (!(c & 128)) break; } } else { if (i > n) return v; len = n - i; } if (len > n - std::min(i, n)) return v; v.push_back({(h >> 3) & 15, b + s, b + i, size_t(i + len - s), size_t(len)}); i += len; }
  return v;
}
inline Bytes seqObu(const uint8_t* b, size_t n) { for (auto& o : obus(b, n)) if (o.type == 1) { Bytes r{0x0A}; size_t l = o.len; do { r.push_back(uint8_t((l & 127) | (l > 127 ? 128 : 0))); l >>= 7; } while (l); r.insert(r.end(), o.body, o.body + o.len); return r; } return {}; }
inline bool av1Key(const uint8_t* b, size_t n) { for (auto& o : obus(b, n)) if ((o.type == 6 || o.type == 3) && o.len) return !(o.body[0] & 0x80) && !(o.body[0] & 0x60); return false; }
inline Bytes av1C(const Bytes& seq) {                                      // the few header fields players want up front
  size_t h = 1; while (h < seq.size() && seq[h] & 128) h++; h++; size_t bit = h * 8; auto u = [&](int c) { uint32_t v = 0; while (c--) { v = v << 1 | (bit / 8 < seq.size() ? seq[bit/8] >> (7 - bit % 8) & 1 : 0); bit++; } return v; };
  uint32_t prof = u(3), lvl = 0, tier = 0; u(1); if (u(1)) lvl = u(5); else { bool dm = false; if (u(1)) { u(32); u(32); if (u(1)) { int z = 0; while (!u(1) && z < 32) z++; u(z); } if ((dm = u(1))) { u(5); u(32); u(5); u(5); } } u(1); u(5); u(12); lvl = u(5); if (lvl > 7) tier = u(1); }
  Bytes r{0x81, uint8_t(prof << 5 | lvl), uint8_t(tier << 7 | 0x0C), 0}; r.insert(r.end(), seq.begin(), seq.end()); return r;
}
// Is this picture really a clean starting point? Reads the stream itself instead of trusting the encoder's flag.
inline bool isKey(const uint8_t* b, size_t n, int codec) {
  if (codec == AV1) return av1Key(b, n); const bool hevc = codec == HEVC;
  for (size_t i = 0; i + 3 < n; i++) if (b[i] == 0 && b[i+1] == 0 && b[i+2] == 1) { int t = hevc ? (b[i+3] >> 1) & 63 : b[i+3] & 31;
      if (hevc ? (t >= 16 && t <= 21) : t == 5) return true; if (hevc ? t < 16 : (t >= 1 && t <= 4)) return false; i += 3; }
  return false;
}
struct W {
  Bytes b;
  void u8(uint32_t v) { b.push_back(uint8_t(v)); }
  void u16(uint32_t v) { u8(v >> 8); u8(v); }
  void u32(uint32_t v) { u16(v >> 16); u16(v); }
  void s(const char* c) { b.insert(b.end(), c, c + 4); }
  void z(int n) { b.insert(b.end(), n, 0); }
  void raw(const uint8_t* p, size_t n) { b.insert(b.end(), p, p + n); }
  template <class F> void box(const char* t, F f) {
    size_t at = b.size(); u32(0); s(t); f(); uint32_t n = uint32_t(b.size() - at);
    for (int i = 0; i < 4; i++) b[at + i] = uint8_t(n >> (24 - 8 * i));
  }
};
inline void matrix(W& w) { const uint32_t m[9] = {0x10000,0,0,0,0x10000,0,0,0,0x40000000}; for (auto x : m) w.u32(x); }

inline Bytes write(const std::vector<Pkt>& pk, const Bytes& seqHdr, int width, int height, int codec, const std::vector<AacTrack>& tracks) {
  if (pk.empty()) return {}; const bool hevc = codec == HEVC, av1 = codec == AV1; Bytes seq;
  std::vector<Bytes> ps;                       // parameter sets, unique
  auto take = [&](const uint8_t* p, size_t n) {
    for (auto& x : split(p, n)) { int t = type(x, hevc);
      if (isParam(t, hevc) && t != (hevc ? 35 : 9)) { Bytes c(x.p, x.p + x.n); bool dup = false; for (auto& o : ps) dup |= o == c; if (!dup) ps.push_back(c); } }
  };
  if (av1) { seq = seqObu(pk[0].d->data(), pk[0].d->size()); if (seq.empty()) seq = seqObu(seqHdr.data(), seqHdr.size()); if (seq.empty()) return {}; } else {
  take(pk[0].d->data(), pk[0].d->size());
  if (ps.empty() && !seqHdr.empty()) take(seqHdr.data(), seqHdr.size());
  if (ps.empty()) return {}; }

  Bytes vd; std::vector<uint32_t> vs;          // samples, length-prefixed
  for (auto& p : pk) { size_t at = vd.size();
    if (av1) { bool has = false; auto os = obus(p.d->data(), p.d->size()); for (auto& o : os) has |= o.type == 1; if (p.key && !has) vd.insert(vd.end(), seq.begin(), seq.end()); for (auto& o : os) if (o.type != 2 && o.type != 15) vd.insert(vd.end(), o.p, o.p + o.n); }
    else for (auto& x : split(p.d->data(), p.d->size())) if (!isParam(type(x, hevc), hevc)) {
      for (int i = 3; i >= 0; i--) vd.push_back(uint8_t(x.n >> (8 * i))); vd.insert(vd.end(), x.p, x.p + x.n); }
    vs.push_back(uint32_t(vd.size() - at)); }
  const size_t N = pk.size(); std::vector<uint32_t> dt(N);
  auto tick = [&](size_t i) { return ((pk[i].t - pk[0].t) * 9 + 500) / 1000; };   // 100 ns -> 90 kHz
  for (size_t i = 0; i + 1 < N; i++) dt[i] = uint32_t(std::max<int64_t>(1, tick(i+1) - tick(i)));
  dt[N-1] = N > 1 ? dt[N-2] : 1500;
  uint64_t vdur = 0; for (auto d : dt) vdur += d;
  std::vector<const AacTrack*> as; for (auto& t : tracks) if (!t.frames.empty()) as.push_back(&t); const bool au = !as.empty();
  std::vector<size_t> az; size_t asz = 0; for (auto* t : as) { size_t n = 0; for (auto& f : t->frames) n += f.size(); az.push_back(n); asz += n; }
  uint32_t ms = uint32_t(std::max<uint64_t>(vdur / 90, au ? uint64_t(as[0]->frames.size()) * 1024 * 1000 / as[0]->rate : 0));

  auto pick = [&](int t) { std::vector<const Bytes*> r; for (auto& x : ps) if (type({x.data(), x.size()}, hevc) == t) r.push_back(&x); return r; };
  W w;
  auto build = [&](uint32_t voff) {
    w.b.clear();
    w.box("ftyp", [&]{ w.s("isom"); w.u32(512); w.s("isom"); w.s("iso2"); w.s(av1 ? "av01" : hevc ? "hvc1" : "avc1"); w.s("mp41"); });
    w.box("moov", [&]{
      w.box("mvhd", [&]{ w.u32(0); w.u32(0); w.u32(0); w.u32(1000); w.u32(ms); w.u32(0x10000); w.u16(0x100); w.z(10); matrix(w); w.z(24); w.u32(uint32_t(as.size() + 2)); });
      auto trak = [&](int id, bool video) { static const AacTrack none; const AacTrack& a = video ? none : *as[id - 2]; const uint64_t adur = a.frames.size() * 1024ull; size_t before = 0; for (int i = 0; i + 2 < id; i++) before += az[i];
        w.box("trak", [&]{
          w.box("tkhd", [&]{ w.u32(id > 2 ? 0 : 3); w.u32(0); w.u32(0); w.u32(id); w.u32(0); w.u32(uint32_t(video ? vdur / 90 : adur * 1000 / a.rate)); w.z(8); w.u32(0); w.u16(video ? 0 : 0x100); w.u16(0); matrix(w); w.u32(video ? width << 16 : 0); w.u32(video ? height << 16 : 0); });
          w.box("mdia", [&]{
            w.box("mdhd", [&]{ w.u32(0); w.u32(0); w.u32(0); w.u32(video ? 90000 : a.rate); w.u32(uint32_t(video ? vdur : adur)); w.u16(0x55C4); w.u16(0); });
            w.box("hdlr", [&]{ w.u32(0); w.u32(0); w.s(video ? "vide" : "soun"); w.z(12); w.u8('H'); w.u8(0); });
            w.box("minf", [&]{
              if (video) w.box("vmhd", [&]{ w.u32(1); w.z(8); }); else w.box("smhd", [&]{ w.u32(0); w.u32(0); });
              w.box("dinf", [&]{ w.box("dref", [&]{ w.u32(0); w.u32(1); w.box("url ", [&]{ w.u32(1); }); }); });
              w.box("stbl", [&]{
                w.box("stsd", [&]{ w.u32(0); w.u32(1);
                  if (video) w.box(av1 ? "av01" : hevc ? "hvc1" : "avc1", [&]{ w.z(6); w.u16(1); w.z(16); w.u16(width); w.u16(height); w.u32(0x480000); w.u32(0x480000); w.u32(0); w.u16(1); w.z(32); w.u16(24); w.u16(0xFFFF);
                    if (av1) w.box("av1C", [&]{ auto c = av1C(seq); w.raw(c.data(), c.size()); }); else if (!hevc) w.box("avcC", [&]{ auto S = pick(7), P = pick(8); if (S.empty()) return; w.u8(1); w.u8((*S[0])[1]); w.u8((*S[0])[2]); w.u8((*S[0])[3]); w.u8(0xFF);
                      w.u8(0xE0 | S.size()); for (auto x : S) { w.u16(x->size()); w.raw(x->data(), x->size()); } w.u8(P.size()); for (auto x : P) { w.u16(x->size()); w.raw(x->data(), x->size()); }
                      int pr = (*S[0])[1]; if (pr == 100 || pr == 110 || pr == 122) { w.u8(0xFD); w.u8(0xF8); w.u8(0xF8); w.u8(0); } });
                    else w.box("hvcC", [&]{ auto S = pick(33); if (S.empty()) return; Bytes r; int zeros = 0; for (size_t i = 2; i < S[0]->size() && r.size() < 16; i++) { uint8_t c = (*S[0])[i]; if (zeros >= 2 && c == 3) { zeros = 0; continue; } zeros = c ? 0 : zeros + 1; r.push_back(c); }
                      w.u8(1); w.raw(&r[1], 12); w.u16(0xF000); w.u8(0xFC); w.u8(0xFD); w.u8(0xF8); w.u8(0xF8); w.u16(0); w.u8((((r[0] >> 1 & 7) + 1) << 3) | ((r[0] & 1) << 2) | 3); w.u8(3);
                      for (int t : {32, 33, 34}) { auto L = pick(t); w.u8(0x80 | t); w.u16(L.size()); for (auto x : L) { w.u16(x->size()); w.raw(x->data(), x->size()); } } });
                    w.box("colr", [&]{ w.s("nclx"); w.u16(1); w.u16(1); w.u16(1); w.u8(0); }); });
                  else w.box("mp4a", [&]{ w.z(6); w.u16(1); w.z(8); w.u16(2); w.u16(16); w.u32(0); w.u32(a.rate << 16);
                    w.box("esds", [&]{ int n = a.asc.size(); w.u32(0); w.u8(3); w.u8(23 + n); w.u16(2); w.u8(0); w.u8(4); w.u8(15 + n); w.u8(0x40); w.u8(0x15); w.z(3); w.u32(192000); w.u32(160000); w.u8(5); w.u8(n); w.raw(a.asc.data(), n); w.u8(6); w.u8(1); w.u8(2); }); });
                });
                w.box("stts", [&]{ w.u32(0); if (!video) { w.u32(1); w.u32(a.frames.size()); w.u32(1024); return; }
                  std::vector<std::pair<uint32_t,uint32_t>> r; for (auto d : dt) if (!r.empty() && r.back().second == d) r.back().first++; else r.push_back({1, d});
                  w.u32(r.size()); for (auto& x : r) { w.u32(x.first); w.u32(x.second); } });
                if (video) w.box("stss", [&]{ w.u32(0); std::vector<uint32_t> k; for (size_t i = 0; i < N; i++) if (pk[i].key) k.push_back(i + 1); w.u32(k.size()); for (auto x : k) w.u32(x); });
                w.box("stsc", [&]{ w.u32(0); w.u32(1); w.u32(1); w.u32(video ? N : a.frames.size()); w.u32(1); });
                w.box("stsz", [&]{ w.u32(0); w.u32(0); w.u32(video ? N : a.frames.size()); if (video) for (auto x : vs) w.u32(x); else for (auto& f : a.frames) w.u32(f.size()); });
                w.box("stco", [&]{ w.u32(0); w.u32(1); w.u32(video ? voff : uint32_t(voff + vd.size() + before)); });
              });
            });
          });
        });
      };
      trak(1, true); for (size_t i = 0; i < as.size(); i++) trak(int(i) + 2, false);
    });
  };
  build(0); build(uint32_t(w.b.size() + 8));
  w.u32(uint32_t(8 + vd.size() + asz)); w.s("mdat"); w.b.reserve(w.b.size() + vd.size() + asz); w.raw(vd.data(), vd.size()); for (auto* t : as) for (auto& f : t->frames) w.raw(f.data(), f.size());
  return std::move(w.b);
}
}
