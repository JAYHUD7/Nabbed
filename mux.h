// Small MP4 writer: H.264 (Annex B in) or AV1 (OBUs in) + AAC, index at the front so clips open instantly.
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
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

inline void turned(W& w, int by, int x, int y) {            // phone videos are stored sideways, with a note saying how far to turn them
  const uint32_t one = 0x10000, neg = 0xFFFF0000, X = uint32_t(x) << 16, Y = uint32_t(y) << 16; if (by != 90 && by != 180 && by != 270) { matrix(w); return; } const uint32_t m[3][9] = {{0, one, 0, neg, 0, 0, Y, 0, 0x40000000}, {neg, 0, 0, 0, neg, 0, X, Y, 0x40000000}, {0, neg, 0, one, 0, 0, 0, X, 0x40000000}}; for (auto v : m[by / 90 - 1]) w.u32(v); }

// What players need to know up front, the same for a short clip and a two-hour recording.
struct Head { int w = 0, h = 0, codec = 0, turn = 0; Bytes seq; std::vector<Bytes> ps; };   // seq: AV1's header. ps: parameter sets, unique
struct Track { bool video = false; std::vector<uint32_t> size, dt, keys; std::vector<std::pair<uint64_t, uint32_t>> chunks; Bytes asc; int rate = 48000; uint64_t dur() const { if (!video) return size.size() * 1024ull; uint64_t n = 0; for (auto d : dt) n += d; return n; } };   // chunks: where each run of samples starts, and how many are in it
inline bool head(Head& o, const Pkt& first, const Bytes& hdr, int w, int h, int codec) {
  o.w = w; o.h = h; o.codec = codec; const bool hevc = codec == HEVC; if (codec == AV1) { o.seq = seqObu(first.d->data(), first.d->size()); if (o.seq.empty()) o.seq = seqObu(hdr.data(), hdr.size()); return !o.seq.empty(); }
  auto take = [&](const uint8_t* p, size_t n) { for (auto& x : split(p, n)) { int t = type(x, hevc); if (isParam(t, hevc) && t != (hevc ? 35 : 9)) { Bytes c(x.p, x.p + x.n); bool dup = false; for (auto& q : o.ps) dup |= q == c; if (!dup) o.ps.push_back(c); } } };
  take(first.d->data(), first.d->size()); if (o.ps.empty() && !hdr.empty()) take(hdr.data(), hdr.size()); return !o.ps.empty(); }
inline uint32_t sample(const Pkt& p, const Head& h, Bytes& o) {             // one picture, length-prefixed the way MP4 wants it
  const size_t at = o.size(); const bool hevc = h.codec == HEVC; if (h.codec == AV1) { bool has = false; auto os = obus(p.d->data(), p.d->size()); for (auto& x : os) has |= x.type == 1; if (p.key && !has) o.insert(o.end(), h.seq.begin(), h.seq.end()); for (auto& x : os) if (x.type != 2 && x.type != 15) o.insert(o.end(), x.p, x.p + x.n); }
  else for (auto& x : split(p.d->data(), p.d->size())) if (!isParam(type(x, hevc), hevc)) { for (int i = 3; i >= 0; i--) o.push_back(uint8_t(x.n >> (8 * i))); o.insert(o.end(), x.p, x.p + x.n); } return uint32_t(o.size() - at); }
inline int64_t tick(int64_t t) { return (t * 9 + 500) / 1000; }             // 100 ns -> 90 kHz
inline void ftyp(W& w, int codec) { w.box("ftyp", [&]{ w.s("isom"); w.u32(512); w.s("isom"); w.s("iso2"); w.s(codec == AV1 ? "av01" : codec == HEVC ? "hvc1" : "avc1"); w.s("mp41"); }); }
inline void moov(W& w, const Head& H, const std::vector<Track>& tr, uint64_t shift) {   // shift: added to every chunk's place
  const bool hevc = H.codec == HEVC, av1 = H.codec == AV1; uint64_t ms = 0; for (auto& t : tr) ms = std::max(ms, t.dur() * 1000 / (t.video ? 90000 : t.rate)); auto pick = [&](int t) { std::vector<const Bytes*> r; for (auto& x : H.ps) if (type({x.data(), x.size()}, hevc) == t) r.push_back(&x); return r; };
  w.box("moov", [&]{
    w.box("mvhd", [&]{ w.u32(0); w.u32(0); w.u32(0); w.u32(1000); w.u32(uint32_t(ms)); w.u32(0x10000); w.u16(0x100); w.z(10); matrix(w); w.z(24); w.u32(uint32_t(tr.size() + 1)); });
    for (size_t id = 1; id <= tr.size(); id++) { const Track& a = tr[id - 1]; const bool video = a.video; const uint64_t dur = a.dur();
      w.box("trak", [&]{
        w.box("tkhd", [&]{ w.u32(id > 2 ? 0 : 3); w.u32(0); w.u32(0); w.u32(uint32_t(id)); w.u32(0); w.u32(uint32_t(dur * 1000 / (video ? 90000 : a.rate))); w.z(8); w.u32(0); w.u16(video ? 0 : 0x100); w.u16(0); if (video) turned(w, H.turn, H.w, H.h); else matrix(w); w.u32(video ? H.w << 16 : 0); w.u32(video ? H.h << 16 : 0); });
        w.box("mdia", [&]{
          w.box("mdhd", [&]{ w.u32(0); w.u32(0); w.u32(0); w.u32(video ? 90000 : a.rate); w.u32(uint32_t(dur)); w.u16(0x55C4); w.u16(0); });
          w.box("hdlr", [&]{ w.u32(0); w.u32(0); w.s(video ? "vide" : "soun"); w.z(12); w.u8('H'); w.u8(0); });
          w.box("minf", [&]{
            if (video) w.box("vmhd", [&]{ w.u32(1); w.z(8); }); else w.box("smhd", [&]{ w.u32(0); w.u32(0); });
            w.box("dinf", [&]{ w.box("dref", [&]{ w.u32(0); w.u32(1); w.box("url ", [&]{ w.u32(1); }); }); });
            w.box("stbl", [&]{
              w.box("stsd", [&]{ w.u32(0); w.u32(1);
                if (video) w.box(av1 ? "av01" : hevc ? "hvc1" : "avc1", [&]{ w.z(6); w.u16(1); w.z(16); w.u16(H.w); w.u16(H.h); w.u32(0x480000); w.u32(0x480000); w.u32(0); w.u16(1); w.z(32); w.u16(24); w.u16(0xFFFF);
                  if (av1) w.box("av1C", [&]{ auto c = av1C(H.seq); w.raw(c.data(), c.size()); }); else if (!hevc) w.box("avcC", [&]{ auto S = pick(7), P = pick(8); if (S.empty()) return; w.u8(1); w.u8((*S[0])[1]); w.u8((*S[0])[2]); w.u8((*S[0])[3]); w.u8(0xFF);
                    w.u8(uint32_t(0xE0 | S.size())); for (auto x : S) { w.u16(uint32_t(x->size())); w.raw(x->data(), x->size()); } w.u8(uint32_t(P.size())); for (auto x : P) { w.u16(uint32_t(x->size())); w.raw(x->data(), x->size()); }
                    int pr = (*S[0])[1]; if (pr == 100 || pr == 110 || pr == 122) { w.u8(0xFD); w.u8(0xF8); w.u8(0xF8); w.u8(0); } });
                  else w.box("hvcC", [&]{ auto S = pick(33); if (S.empty()) return; Bytes r; int zeros = 0; for (size_t i = 2; i < S[0]->size() && r.size() < 16; i++) { uint8_t c = (*S[0])[i]; if (zeros >= 2 && c == 3) { zeros = 0; continue; } zeros = c ? 0 : zeros + 1; r.push_back(c); }
                    w.u8(1); w.raw(&r[1], 12); w.u16(0xF000); w.u8(0xFC); w.u8(0xFD); w.u8(0xF8); w.u8(0xF8); w.u16(0); w.u8((((r[0] >> 1 & 7) + 1) << 3) | ((r[0] & 1) << 2) | 3); w.u8(3);
                    for (int t : {32, 33, 34}) { auto L = pick(t); w.u8(0x80 | t); w.u16(uint32_t(L.size())); for (auto x : L) { w.u16(uint32_t(x->size())); w.raw(x->data(), x->size()); } } });
                  w.box("colr", [&]{ w.s("nclx"); w.u16(1); w.u16(1); w.u16(1); w.u8(0); }); });
                else w.box("mp4a", [&]{ w.z(6); w.u16(1); w.z(8); w.u16(2); w.u16(16); w.u32(0); w.u32(a.rate << 16);
                  w.box("esds", [&]{ int n = int(a.asc.size()); w.u32(0); w.u8(3); w.u8(23 + n); w.u16(2); w.u8(0); w.u8(4); w.u8(15 + n); w.u8(0x40); w.u8(0x15); w.z(3); w.u32(192000); w.u32(160000); w.u8(5); w.u8(n); w.raw(a.asc.data(), n); w.u8(6); w.u8(1); w.u8(2); }); });
              });
              w.box("stts", [&]{ w.u32(0); if (!video) { w.u32(1); w.u32(uint32_t(a.size.size())); w.u32(1024); return; }
                std::vector<std::pair<uint32_t,uint32_t>> r; for (auto d : a.dt) if (!r.empty() && r.back().second == d) r.back().first++; else r.push_back({1, d});
                w.u32(uint32_t(r.size())); for (auto& x : r) { w.u32(x.first); w.u32(x.second); } });
              if (video) w.box("stss", [&]{ w.u32(0); w.u32(uint32_t(a.keys.size())); for (auto x : a.keys) w.u32(x); });
              w.box("stsc", [&]{ w.u32(0); std::vector<std::pair<uint32_t, uint32_t>> r; for (size_t i = 0; i < a.chunks.size(); i++) if (r.empty() || r.back().second != a.chunks[i].second) r.push_back({uint32_t(i + 1), a.chunks[i].second}); w.u32(uint32_t(r.size())); for (auto& x : r) { w.u32(x.first); w.u32(x.second); w.u32(1); } });
              w.box("stsz", [&]{ w.u32(0); w.u32(0); w.u32(uint32_t(a.size.size())); for (auto x : a.size) w.u32(x); });
              const bool big = !a.chunks.empty() && a.chunks.back().first + shift > 0xFFFFFFFFull; w.box(big ? "co64" : "stco", [&]{ w.u32(0); w.u32(uint32_t(a.chunks.size())); for (auto& c : a.chunks) { const uint64_t x = c.first + shift; if (big) w.u32(uint32_t(x >> 32)); w.u32(uint32_t(x)); } });
            });
          });
        });
      }); }
  });
}
inline Bytes write(const std::vector<Pkt>& pk, const Bytes& seqHdr, int width, int height, int codec, const std::vector<AacTrack>& tracks) {
  Head h; if (pk.empty() || !head(h, pk[0], seqHdr, width, height, codec)) return {}; std::vector<Track> tr(1); Track& v = tr[0]; v.video = true; const size_t N = pk.size(); Bytes vd;
  for (size_t i = 0; i < N; i++) { v.size.push_back(sample(pk[i], h, vd)); if (pk[i].key) v.keys.push_back(uint32_t(i + 1)); v.dt.push_back(i + 1 < N ? uint32_t(std::max<int64_t>(1, tick(pk[i+1].t - pk[0].t) - tick(pk[i].t - pk[0].t))) : i ? v.dt.back() : 1500); } v.chunks = {{0, uint32_t(N)}};
  uint64_t at = vd.size(); for (auto& t : tracks) { if (t.frames.empty()) continue; Track a; a.asc = t.asc; a.rate = t.rate; a.chunks = {{at, uint32_t(t.frames.size())}}; for (auto& f : t.frames) a.size.push_back(uint32_t(f.size())), at += f.size(); tr.push_back(a); }
  W w; auto build = [&](uint64_t s) { w.b.clear(); ftyp(w, codec); moov(w, h, tr, s); }; build(0); build(w.b.size() + 8);
  w.u32(uint32_t(8 + at)); w.s("mdat"); w.b.reserve(w.b.size() + at); w.raw(vd.data(), vd.size()); for (auto& t : tracks) for (auto& f : t.frames) w.raw(f.data(), f.size());
  return std::move(w.b);
}
// The moments a clip can start at without re-encoding, in seconds, read from a file's index.
inline std::vector<double> starts(FILE* f) {
  Bytes m; uint64_t p = 0; auto seek = [&](uint64_t x) {
#ifdef _WIN32
    return !_fseeki64(f, int64_t(x), SEEK_SET);
#else
    return !fseeko(f, off_t(x), SEEK_SET);
#endif
  }; auto be = [](const uint8_t* b, int n) { uint64_t v = 0; while (n--) v = v << 8 | *b++; return v; };
  for (int i = 0; i < 64; i++) { uint8_t b[16] = {}; if (!seek(p) || fread(b, 1, 16, f) < 8) break; uint64_t z = be(b, 4), h = 8; if (z == 1) z = be(b + 8, 8), h = 16; if (z < h) break; if (!memcmp(b + 4, "moov", 4)) { if (z > 200000000) break; m.resize(size_t(z - h)); if (!seek(p + h) || fread(m.data(), 1, m.size(), f) != m.size()) m.clear(); break; } p += z; }
  using S = Nal; auto kids = [&](S s, const char* n) { std::vector<S> r; for (size_t i = 0; i + 8 <= s.n;) { const size_t z = size_t(be(s.p + i, 4)); if (z < 8 || z > s.n - i) break; if (!memcmp(s.p + i + 4, n, 4)) r.push_back({s.p + i + 8, z - 8}); i += z; } return r; }; auto one = [&](S s, const char* n) { auto v = kids(s, n); return v.empty() ? S{nullptr, 0} : v[0]; };
  std::vector<double> o; for (auto& t : kids({m.data(), m.size()}, "trak")) {
    const S d = one(t, "mdia"), h = one(d, "hdlr"), md = one(d, "mdhd"), st = one(one(d, "minf"), "stbl"), ss = one(st, "stss"), tt = one(st, "stts"); if (h.n < 12 || memcmp(h.p + 8, "vide", 4) || md.n < 24 || ss.n < 8 || tt.n < 8) continue; const double hz = double(be(md.p + (md.p[0] == 1 ? 20 : 12), 4)); if (hz <= 0) break;
    const size_t nt = std::min<size_t>(size_t(be(tt.p + 4, 4)), (tt.n - 8) / 8), nk = std::min<size_t>(size_t(be(ss.p + 4, 4)), (ss.n - 8) / 4); size_t e = 0; uint64_t at = 0, n = 1; for (size_t k = 0; k < nk; k++) { const uint64_t w = be(ss.p + 8 + k * 4, 4); while (e < nt) { const uint64_t c = be(tt.p + 8 + e * 8, 4), q = be(tt.p + 12 + e * 8, 4); if (w < n + c) { o.push_back(double(at + (w - n) * q) / hz); break; } n += c; at += c * q; e++; } } break; }
  return o; }
// Writes a recording of any length straight to disk as it happens. Only the index is kept in memory, and it goes at the end.
struct Stream {
  FILE* f = nullptr; uint64_t at = 0, box = 0; Head h; std::vector<Track> tr; int64_t last = -1; bool ok = false; ~Stream() { if (f) fclose(f); }
  void put(const void* p, size_t n) { if (ok && n) { ok = fwrite(p, 1, n, f) == n; at += n; } }
  bool open(FILE* file, const Pkt& first, const Bytes& hdr, int w, int hh, int codec, const std::vector<Bytes>& ascs) { f = file; if (!f || !head(h, first, hdr, w, hh, codec)) return false; ok = true; tr.resize(1 + ascs.size()); tr[0].video = true; for (size_t i = 0; i < ascs.size(); i++) tr[i+1].asc = ascs[i]; W b; ftyp(b, codec); box = b.b.size(); b.u32(1); b.s("mdat"); b.z(8); put(b.b.data(), b.b.size()); return ok; }
  void video(const std::vector<Pkt>& v) { if (v.empty()) return; Bytes o; Track& t = tr[0]; t.chunks.push_back({at, uint32_t(v.size())}); for (auto& p : v) { const int64_t k = tick(p.t); if (last >= 0) t.dt.push_back(uint32_t(std::max<int64_t>(1, k - last))); last = k; t.size.push_back(sample(p, h, o)); if (p.key) t.keys.push_back(uint32_t(t.size.size())); } put(o.data(), o.size()); }   // p.t: time in the recording
  void audio(size_t i, const std::vector<Bytes>& v) { if (v.empty() || i + 1 >= tr.size()) return; Track& t = tr[i+1]; t.chunks.push_back({at, uint32_t(v.size())}); for (auto& x : v) { t.size.push_back(uint32_t(x.size())); put(x.data(), x.size()); } }
  bool close() { if (!f) return false; Track& t = tr[0]; if (t.size.empty()) ok = false; if (ok) { t.dt.push_back(t.dt.empty() ? 1500 : t.dt.back()); const uint64_t n = at - box; while (tr.size() > 1 && tr.back().size.empty()) tr.pop_back(); W w; moov(w, h, tr, 0); put(w.b.data(), w.b.size()); W s; s.u32(uint32_t(n >> 32)); s.u32(uint32_t(n)); ok = ok && !fseek(f, long(box + 8), SEEK_SET) && fwrite(s.b.data(), 1, 8, f) == 8; } const bool r = !fclose(f) && ok; f = nullptr; return r; }
};
}
