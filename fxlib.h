// Clip effects, built from the effects Direct2D already has on the graphics card. Preview and export both come through here.
#pragma once
#include "cut.h"
#include <d2d1_1.h>
#include <cmath>

namespace fxlib {
// Effect ids, written out so nothing extra has to be linked
static const GUID kBlur = {0x1feb6d69, 0x2fe6, 0x4ac9, {0x8c, 0x58, 0x1d, 0x7f, 0x93, 0xe7, 0xa6, 0xa5}};
static const GUID kDirBlur = {0x174319a6, 0x58e9, 0x49b2, {0xbb, 0x63, 0xca, 0xf2, 0xc8, 0x11, 0xa3, 0xdb}};
static const GUID kMatrix = {0x921F03D6, 0x641C, 0x47DF, {0x85, 0x2D, 0xB4, 0xBB, 0x61, 0x53, 0xAE, 0x11}};
static const GUID kArith = {0xfc151437, 0x049a, 0x4784, {0xa2, 0x4a, 0xf1, 0xc4, 0xda, 0xf2, 0x09, 0x87}};
static const GUID kAffine = {0x6AA97485, 0x6354, 0x4cfc, {0x90, 0x8C, 0xE4, 0xA7, 0x4F, 0x62, 0xC9, 0x6C}};
static const GUID kTurb = {0xCF2BB6AE, 0x889A, 0x4ad7, {0xBA, 0x29, 0xA2, 0xFD, 0x73, 0x2C, 0x9F, 0xC9}};
static const GUID kDisplace = {0xedc48364, 0x0417, 0x4111, {0x94, 0x50, 0x43, 0x84, 0x5f, 0xa9, 0xf8, 0x90}};
static const GUID kConvolve = {0x407f8c08, 0x5533, 0x4331, {0xa3, 0x41, 0x23, 0xcc, 0x38, 0x77, 0x84, 0x3e}};
static const GUID kMorph = {0xeae6c40d, 0x626a, 0x4c2d, {0xbf, 0xcb, 0x39, 0x10, 0x01, 0xab, 0xe2, 0x02}};
static const GUID kDiscrete = {0x90866fcd, 0x488e, 0x454b, {0xaf, 0x06, 0xe5, 0x04, 0x1b, 0x66, 0xc3, 0x6c}};
static const GUID kHue = {0x0f4458ec, 0x4b32, 0x491b, {0x9e, 0x85, 0xbd, 0x73, 0xf4, 0x4d, 0x3e, 0xb6}};
static const GUID kScale = {0x9daf9369, 0x3846, 0x4d0e, {0xa4, 0x4e, 0x0c, 0x60, 0x79, 0x34, 0xa5, 0xd7}};
static const GUID kCrop = {0xE23F7110, 0x0E9A, 0x4324, {0xAF, 0x47, 0x6A, 0x2C, 0x0C, 0x46, 0xF3, 0x5B}};

struct Kind { const wchar_t* name; const wchar_t* group; const wchar_t* a; const wchar_t* b; const wchar_t* c; bool color; float da, db, dc; };   // the names of its three settings; empty when unused
static const Kind kKinds[cut::kFxKinds] = {
  {L"Gaussian Blur", L"Blur", L"Strength", L"", L"", false, .3f, .5f, .5f},
  {L"Directional Blur", L"Blur", L"Strength", L"Angle", L"", false, .3f, .5f, .5f},
  {L"Zoom Blur", L"Blur", L"Strength", L"Center X", L"Center Y", false, .4f, .5f, .5f},
  {L"Sharpen", L"Blur", L"Amount", L"", L"", false, .4f, .5f, .5f},
  {L"Glow", L"Light", L"Intensity", L"Threshold", L"Spread", true, .5f, .6f, .4f},
  {L"Light Rays", L"Light", L"Intensity", L"Threshold", L"Length", true, .6f, .65f, .5f},
  {L"Vignette", L"Stylize", L"Amount", L"Size", L"Softness", true, .6f, .5f, .6f},
  {L"Film Grain", L"Stylize", L"Amount", L"Size", L"Colour", false, .35f, .3f, 0},
  {L"Chromatic Aberration", L"Stylize", L"Amount", L"", L"", false, .3f, .5f, .5f},
  {L"Mosaic", L"Stylize", L"Block Size", L"", L"", false, .3f, .5f, .5f},
  {L"Mirror", L"Transform", L"Mode", L"", L"", false, 0, .5f, .5f},
  {L"Invert", L"Color", L"Mix", L"", L"", false, 1, .5f, .5f},
  {L"Posterize", L"Color", L"Levels", L"", L"", false, .3f, .5f, .5f},
  {L"Black & White", L"Color", L"Mix", L"Contrast", L"", false, 1, .5f, .5f},
  {L"Sepia", L"Color", L"Mix", L"", L"", false, .8f, .5f, .5f},
  {L"Duotone", L"Color", L"Mix", L"", L"", true, .8f, .5f, .5f},
  {L"Hue Shift", L"Color", L"Angle", L"", L"", false, .25f, .5f, .5f},
  {L"Edge Detect", L"Stylize", L"Strength", L"Mix", L"", false, .5f, .8f, .5f},
  {L"Emboss", L"Stylize", L"Strength", L"Angle", L"Mix", false, .5f, .3f, 1},
  {L"Oil Paint", L"Stylize", L"Size", L"", L"", false, .3f, .5f, .5f},
  {L"Heat Wave", L"Warp", L"Amount", L"Scale", L"Speed", false, .3f, .4f, .4f},
  {L"Scan Lines", L"Retro", L"Amount", L"Density", L"Roll", false, .4f, .5f, .2f},
  {L"VHS", L"Retro", L"Amount", L"Noise", L"Wobble", false, .6f, .4f, .4f},
  {L"Letterbox", L"Transform", L"Bars", L"", L"", false, .3f, .5f, .5f},
  {L"Flicker", L"Light", L"Amount", L"Speed", L"", false, .3f, .5f, .5f},
  {L"Camera Shake", L"Motion", L"Amount", L"Speed", L"", false, .3f, .4f, .5f},
  {L"Beat Pulse", L"Motion", L"Amount", L"Tempo", L"", false, .4f, .4f, .5f},
  {L"Strobe", L"Light", L"Amount", L"Speed", L"", true, .5f, .4f, .5f},
};

struct Chain {                                               // one pass of effects over one picture
  ID2D1DeviceContext* dc; float w, h; double t;
  Com<ID2D1Effect> make(const GUID& g) { Com<ID2D1Effect> e; dc->CreateEffect(g, &e); return e; }
  static Com<ID2D1Image> hold(ID2D1Image* x) { Com<ID2D1Image> c; c.p = x; if (x) x->AddRef(); return c; }
  static Com<ID2D1Image> out(ID2D1Effect* e) { Com<ID2D1Image> o; if (e) e->GetOutput(&o); return o; }
  Com<ID2D1Image> matrix(ID2D1Image* in, const D2D1_MATRIX_5X4_F& m) { auto e = make(kMatrix); if (!e) return {}; e->SetValue(0, m); const BOOL c = TRUE; e->SetValue(2, c); e->SetInput(0, in); return out(e); }
  Com<ID2D1Image> blur(ID2D1Image* in, float sd) { auto e = make(kBlur); if (!e) return {}; e->SetValue(0, sd); e->SetValue(2, UINT32(1)); e->SetInput(0, in); return out(e); }
  Com<ID2D1Image> mixed(ID2D1Image* a, ID2D1Image* b, float ka, float kb, float k0 = 0) { auto e = make(kArith); if (!e) return {}; e->SetValue(0, D2D1::Vector4F(0, ka, kb, k0)); const BOOL c = TRUE; e->SetValue(1, c); e->SetInput(0, a); e->SetInput(1, b); return out(e); }   // ka * a + kb * b + k0
  Com<ID2D1Image> moved(ID2D1Image* in, const D2D1_MATRIX_3X2_F& m) { auto e = make(kAffine); if (!e) return {}; e->SetValue(2, m); e->SetValue(1, UINT32(1)); e->SetInput(0, in); return out(e); }
  Com<ID2D1Image> crop(ID2D1Image* in) { auto e = make(kCrop); if (!e) return {}; e->SetValue(0, D2D1::Vector4F(0, 0, w, h)); e->SetInput(0, in); return out(e); }
  Com<ID2D1Image> convolve(ID2D1Image* in, const float* k, float bias = 0) { auto e = make(kConvolve); if (!e) return {}; e->SetValue(2, UINT32(3)); e->SetValue(3, UINT32(3)); e->SetValue(4, reinterpret_cast<const BYTE*>(k), 9 * sizeof(float)); e->SetValue(5, 1.f); e->SetValue(6, bias); const BOOL keepA = TRUE; e->SetValue(8, keepA); e->SetValue(9, UINT32(1)); const BOOL c = TRUE; e->SetValue(10, c); e->SetInput(0, in); return out(e); }
  Com<ID2D1Image> noise(float freq, int seed, D2D1_VECTOR_2F at = {0, 0}, UINT32 oct = 2) { auto e = make(kTurb); if (!e) return {}; e->SetValue(0, at); e->SetValue(1, D2D1::Vector2F(w, h)); e->SetValue(2, D2D1::Vector2F(freq, freq)); e->SetValue(3, oct); e->SetValue(4, INT32(seed)); return out(e); }
  static D2D1_MATRIX_5X4_F gray(float mix, float contrast = 1) { D2D1_MATRIX_5X4_F m = {}; const float L[3] = {.2126f, .7152f, .0722f}; for (int o = 0; o < 3; o++) { for (int i = 0; i < 3; i++) m.m[i][o] = (mix * L[i] + (1 - mix) * (i == o ? 1.f : 0.f)) * contrast; m.m[4][o] = (1 - contrast) * .5f * mix; } m.m[3][3] = 1; return m; }
  Com<ID2D1Image> brights(ID2D1Image* in, float th) { D2D1_MATRIX_5X4_F m = {}; const float k = 1 / std::max(.05f, 1 - th); for (int o = 0; o < 3; o++) { m.m[o][o] = k; m.m[4][o] = -th * k; } m.m[3][3] = 1; return matrix(in, m); }   // only what is brighter than th, stretched back up
  Com<ID2D1Image> tinted(ID2D1Image* in, int col, float k) { D2D1_MATRIX_5X4_F m = {}; const float c[3] = {((col >> 16) & 255) / 255.f, ((col >> 8) & 255) / 255.f, (col & 255) / 255.f}; for (int o = 0; o < 3; o++) m.m[o][o] = k * c[o]; m.m[3][3] = 1; return matrix(in, m); }
  Com<ID2D1Image> zoomBlur(ID2D1Image* in, float amt, float cx, float cy) { Com<ID2D1Image> acc = hold(in); const int n = 8; for (int i = 1; i <= n; i++) { const float s = 1 + amt * .45f * i / n; auto m = D2D1::Matrix3x2F::Scale(s, s, D2D1::Point2F(cx * w, cy * h)); auto copy = moved(in, m); if (!copy) break; acc = mixed(acc, copy, float(i) / (i + 1), 1.f / (i + 1)); } return acc; }

  Com<ID2D1Image> one(ID2D1Image* in, const cut::Fx& f) {
    const float u = w / 1000;   // one setting step, the same on any size of picture
    switch (f.kind) {
      case cut::FxBlur: return blur(in, f.a * 40 * u);
      case cut::FxDirBlur: { auto e = make(kDirBlur); if (!e) return {}; e->SetValue(0, f.a * 60 * u); e->SetValue(1, f.b * 360); e->SetValue(3, UINT32(1)); e->SetInput(0, in); return out(e); }
      case cut::FxZoomBlur: return zoomBlur(in, f.a, f.b, f.c);
      case cut::FxSharpen: { const float k = f.a * 1.5f; const float m[9] = {0, -k, 0, -k, 1 + 4 * k, -k, 0, -k, 0}; return convolve(in, m); }
      case cut::FxGlow: { auto b = blur(brights(in, f.b * .9f), (4 + f.c * 40) * u); if (!b) return {}; return mixed(in, tinted(b, f.col, 1), 1, f.a * 2.5f); }
      case cut::FxRays: { auto b = zoomBlur(brights(in, f.b * .9f), .5f + f.c * 2.5f, .5f, .45f); if (!b) return {}; return mixed(in, tinted(b, f.col, 1), 1, f.a * 2); }
      case cut::FxGrain: { auto n = noise(.2f + (1 - f.b) * 1.3f, int(t * 24) * 7919 + 13, {0, 0}, 1); if (!n) return {}; D2D1_MATRIX_5X4_F m = {}; for (int o = 0; o < 3; o++) { m.m[0][o] = 1 - f.c; m.m[o][o] += f.c; } m.m[4][3] = 1; auto g = matrix(n, m); return mixed(in, g, 1, f.a * 1.6f, -f.a * .8f); }
      case cut::FxChroma: { const float d = f.a * 32 * u; D2D1_MATRIX_5X4_F r = {}, gb = {}; r.m[0][0] = 1; r.m[3][3] = 1; gb.m[1][1] = gb.m[2][2] = 1; gb.m[3][3] = 1; auto R = moved(matrix(in, r), D2D1::Matrix3x2F::Translation(d, 0)); auto G = matrix(in, gb); D2D1_MATRIX_5X4_F bm = {}; bm.m[2][2] = 1; bm.m[3][3] = 1; D2D1_MATRIX_5X4_F gm = {}; gm.m[1][1] = 1; gm.m[3][3] = 1; auto B = moved(matrix(in, bm), D2D1::Matrix3x2F::Translation(-d, 0)); auto Gn = matrix(in, gm); if (!R || !B || !Gn) return {}; (void)G; return mixed(mixed(R, Gn, 1, 1), B, 1, 1); }
      case cut::FxPixel: { const float s = 2 + f.a * 60 * u; auto e = make(kScale), e2 = make(kScale); if (!e || !e2) return {}; e->SetValue(0, D2D1::Vector2F(1 / s, 1 / s)); e->SetValue(2, UINT32(0)); e->SetInput(0, in); auto tiny = out(e); e2->SetValue(0, D2D1::Vector2F(s, s)); e2->SetValue(2, UINT32(0)); e2->SetInput(0, tiny); return out(e2); }
      case cut::FxMirror: { const int mode = std::clamp(int(f.a * 3.99f), 0, 3); auto flipX = moved(in, D2D1::Matrix3x2F::Scale(-1, 1, D2D1::Point2F(w / 2, 0))); auto flipY = moved(in, D2D1::Matrix3x2F::Scale(1, -1, D2D1::Point2F(0, h / 2))); auto half = [&](ID2D1Image* a, float x0, float y0, float x1, float y1) { auto e = make(kCrop); e->SetValue(0, D2D1::Vector4F(x0, y0, x1, y1)); e->SetInput(0, a); return out(e); };
        if (mode == 0) return mixed(half(in, 0, 0, w / 2, h), half(flipX, w / 2, 0, w, h), 1, 1); if (mode == 1) return mixed(half(flipX, 0, 0, w / 2, h), half(in, w / 2, 0, w, h), 1, 1); if (mode == 2) return mixed(half(in, 0, 0, w, h / 2), half(flipY, 0, h / 2, w, h), 1, 1); auto both = moved(in, D2D1::Matrix3x2F::Scale(-1, -1, D2D1::Point2F(w / 2, h / 2))); return mixed(mixed(half(in, 0, 0, w / 2, h / 2), half(flipX, w / 2, 0, w, h / 2), 1, 1), mixed(half(flipY, 0, h / 2, w / 2, h), half(both, w / 2, h / 2, w, h), 1, 1), 1, 1); }
      case cut::FxInvert: { D2D1_MATRIX_5X4_F m = {}; for (int o = 0; o < 3; o++) { m.m[o][o] = 1 - 2 * f.a; m.m[4][o] = f.a; } m.m[3][3] = 1; return matrix(in, m); }
      case cut::FxPoster: { const int n = 2 + int(f.a * 10); auto e = make(kDiscrete); if (!e) return {}; std::vector<float> tab(n); for (int i = 0; i < n; i++) tab[i] = float(i) / (n - 1); for (int c = 0; c < 3; c++) e->SetValue(c * 2, reinterpret_cast<const BYTE*>(tab.data()), UINT32(tab.size() * sizeof(float))); e->SetInput(0, in); return out(e); }
      case cut::FxMono: return matrix(in, gray(f.a, .6f + f.b * .8f));
      case cut::FxSepia: { D2D1_MATRIX_5X4_F m = {}; const float s[3][3] = {{.393f, .769f, .189f}, {.349f, .686f, .168f}, {.272f, .534f, .131f}}; for (int o = 0; o < 3; o++) for (int i = 0; i < 3; i++) m.m[i][o] = f.a * s[o][i] + (1 - f.a) * (i == o); m.m[3][3] = 1; return matrix(in, m); }
      case cut::FxDuo: { D2D1_MATRIX_5X4_F m = {}; const float L[3] = {.2126f, .7152f, .0722f}, c[3] = {((f.col >> 16) & 255) / 255.f, ((f.col >> 8) & 255) / 255.f, (f.col & 255) / 255.f}; for (int o = 0; o < 3; o++) for (int i = 0; i < 3; i++) m.m[i][o] = f.a * L[i] * c[o] * 1.4f + (1 - f.a) * (i == o); m.m[3][3] = 1; return matrix(in, m); }
      case cut::FxHue: { auto e = make(kHue); if (!e) return {}; e->SetValue(0, f.a * 360); e->SetInput(0, in); return out(e); }
      case cut::FxEdge: { const float k = .5f + f.a * 3; const float m[9] = {-k, -k, -k, -k, 8 * k, -k, -k, -k, -k}; auto e = tinted(matrix(convolve(in, m), gray(1)), 0xFFFFFF, 3); if (!e) return {}; return mixed(in, e, 1 - f.b, f.b); }
      case cut::FxEmboss: { const float k = .5f + f.a * 2, s = std::sin(f.b * 6.2832f) * k, c = std::cos(f.b * 6.2832f) * k; const float m[9] = {-c - s, -s, c - s, -c, 1, c, -c + s, s, c + s}; auto e = matrix(convolve(in, m, 0), gray(1)); if (!e) return {}; return mixed(in, e, 1 - f.c, f.c); }
      case cut::FxDilate: { auto e = make(kMorph), e2 = make(kMorph); if (!e || !e2) return {}; const UINT32 r = 2 + UINT32(f.a * 10 * u); e->SetValue(0, UINT32(1)); e->SetValue(1, r); e->SetValue(2, r); e->SetInput(0, in); e2->SetValue(0, UINT32(0)); e2->SetValue(1, r); e2->SetValue(2, r); auto d = out(e); e2->SetInput(0, d); return blur(out(e2), .8f * u); }   // grown then shrunk: small detail melts into flat strokes
      case cut::FxHeat: case cut::FxVhs: { const bool vhs = f.kind == cut::FxVhs; auto n = noise(vhs ? .004f : .004f + f.b * .03f, 3, D2D1::Vector2F(0, float(t * (vhs ? 30 : 10 + f.c * 120))), 2); auto e = make(kDisplace); if (!n || !e) return {}; e->SetValue(0, (vhs ? f.c * 40 : f.a * 140) * u); e->SetValue(1, UINT32(0)); e->SetValue(2, UINT32(vhs ? 3 : 1)); e->SetInput(0, in); e->SetInput(1, n); const float pad = 1 + 2.2f * (vhs ? f.c * 40 : f.a * 140) * u / std::min(w, h); auto w2 = moved(out(e), D2D1::Matrix3x2F::Scale(pad, pad, D2D1::Point2F(w / 2, h / 2))); if (!vhs) return w2; cut::Fx c; c.kind = cut::FxChroma; c.a = f.a * .5f; auto ch = one(w2, c); cut::Fx g; g.kind = cut::FxGrain; g.a = f.b * .6f; g.b = .2f; g.c = 1; auto gr = one(ch ? ch.p : w2.p, g); return gr ? gr : ch; }
      default: return {};   // drawn over the picture instead: see overlay
    } }
};

inline Com<ID2D1Image> chain(ID2D1DeviceContext* dc, ID2D1Image* in, D2D1_SIZE_F sz, const std::vector<cut::Fx>& list, double t) {   // every effect in order; returns nothing when none changes the pixels
  Chain c{dc, sz.width, sz.height, t}; Com<ID2D1Image> cur; for (auto& f : list) { if (!f.on) continue; auto o = c.one(cur ? cur.p : in, f); if (o) cur = o; } if (cur) cur = c.crop(cur); return cur; }
inline bool shapes(const std::vector<cut::Fx>& list) { for (auto& f : list) if (f.on && (f.kind == cut::FxVignette || f.kind == cut::FxScan || f.kind == cut::FxLetter || f.kind == cut::FxFlicker || f.kind == cut::FxStrobe || f.kind == cut::FxVhs)) return true; return false; }
inline D2D1_RECT_F gView{0, 0, 0, 0};   // the part of the frame that shows: overlays are framed to it, not to a picture that runs off the edges
inline void overlay(ID2D1RenderTarget* rt, D2D1_RECT_F r, const std::vector<cut::Fx>& list, double t) {   // the effects that are drawn on top: bars, lines, darkening, flashes
  if (gView.right > gView.left) r = D2D1::RectF(std::max(r.left, gView.left), std::max(r.top, gView.top), std::min(r.right, gView.right), std::min(r.bottom, gView.bottom)); if (r.right <= r.left || r.bottom <= r.top) return;
  const float W = r.right - r.left, H = r.bottom - r.top; Com<ID2D1SolidColorBrush> s; rt->CreateSolidColorBrush(D2D1::ColorF(0, 0), &s); if (!s) return;
  for (auto& f : list) { if (!f.on) continue;
    if (f.kind == cut::FxVignette) { D2D1_GRADIENT_STOP st[3] = {{0, D2D1::ColorF(UINT32(f.col == 0xFFFFFF ? 0 : f.col), 0)}, {std::clamp(.35f + f.b * .5f - f.c * .3f, .05f, .9f), D2D1::ColorF(UINT32(f.col == 0xFFFFFF ? 0 : f.col), 0)}, {1, D2D1::ColorF(UINT32(f.col == 0xFFFFFF ? 0 : f.col), std::min(1.f, f.a * 1.2f))}}; Com<ID2D1GradientStopCollection> gc; Com<ID2D1RadialGradientBrush> g; if (SUCCEEDED(rt->CreateGradientStopCollection(st, 3, &gc)) && SUCCEEDED(rt->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(D2D1::Point2F(r.left + W / 2, r.top + H / 2), {0, 0}, W * .75f, H * .75f), gc, &g))) rt->FillRectangle(r, g); }
    else if (f.kind == cut::FxScan || f.kind == cut::FxVhs) { const float a = f.kind == cut::FxVhs ? f.a * .18f : f.a * .5f, step = std::max(2.f, H / (120 + (f.kind == cut::FxVhs ? .5f : f.b) * 500)), roll = float(std::fmod(t * (f.kind == cut::FxVhs ? .1 : f.c) * 40, 1.)) * step * 2; s->SetColor(D2D1::ColorF(0, a)); for (float y = r.top + roll; y < r.bottom; y += step * 2) rt->FillRectangle(D2D1::RectF(r.left, y, r.right, std::min(r.bottom, y + step)), s); }
    else if (f.kind == cut::FxLetter) { const float b = H * f.a * .3f; s->SetColor(D2D1::ColorF(0)); rt->FillRectangle(D2D1::RectF(r.left, r.top, r.right, r.top + b), s); rt->FillRectangle(D2D1::RectF(r.left, r.bottom - b, r.right, r.bottom), s); }
    else if (f.kind == cut::FxFlicker) { const double sp = 6 + f.b * 30; const float v = float(.5 + .5 * std::sin(t * sp) * std::sin(t * sp * 1.7 + 1)); s->SetColor(D2D1::ColorF(0, f.a * .6f * v)); rt->FillRectangle(r, s); }
    else if (f.kind == cut::FxStrobe) { const double hz = 1 + f.b * 11; if (std::fmod(t * hz, 1.) < .5) { s->SetColor(D2D1::ColorF(UINT32(f.col), f.a)); rt->FillRectangle(r, s); } } } }
}
