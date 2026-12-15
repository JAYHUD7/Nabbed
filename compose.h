// Draws one finished frame of an edit. The editor's preview and the saved video both come from here, so they always match.
#pragma once
#include "nabbed.h"
#include "cut.h"
#include <d2d1.h>
#include <d2d1_1.h>
#include <d2d1helper.h>
#include <dwrite.h>
static constexpr int kTints[] = {0xFFFFFF, 0xFFD93B, 0xFF5A3C, 0x5CF28A, 0x4FD8FF, 0xFF6AD5};
struct Painter {
  ID2D1Factory* d2; IDWriteFactory* dw; std::wstring face; DWRITE_FONT_WEIGHT weight = DWRITE_FONT_WEIGHT_BLACK; Com<ID2D1StrokeStyle> round;
  struct Glyphs { Com<ID2D1Geometry> g; float w = 0, h = 0; uint64_t used = 0; }; std::map<std::wstring, Glyphs> made; uint64_t tick = 0;
  Painter(ID2D1Factory* a, IDWriteFactory* b) : d2(a), dw(b) {
    Com<IDWriteFontCollection> fc; dw->GetSystemFontCollection(&fc); face = L"Arial"; struct { const wchar_t* f; DWRITE_FONT_WEIGHT w; } tries[] = {{L"Segoe UI", DWRITE_FONT_WEIGHT_BLACK}, {L"Arial", DWRITE_FONT_WEIGHT_BLACK}, {L"Open Sans", DWRITE_FONT_WEIGHT_EXTRA_BOLD}};
    for (auto& t : tries) { UINT32 i; BOOL e = FALSE; if (fc && SUCCEEDED(fc->FindFamilyName(t.f, &i, &e)) && e) { face = t.f; weight = t.w; break; } } d2->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND), nullptr, 0, &round); }
  struct Shift : ID2D1SimplifiedGeometrySink {             // copies letter outlines into one shared shape, each at its own spot
    ID2D1GeometrySink* to; float x = 0, y = 0; explicit Shift(ID2D1GeometrySink* t) : to(t) {} D2D1_POINT_2F m(D2D1_POINT_2F p) { return {p.x + x, p.y + y}; }
    STDMETHODIMP QueryInterface(REFIID, void** o) override { *o = nullptr; return E_NOINTERFACE; } STDMETHODIMP_(ULONG) AddRef() override { return 1; } STDMETHODIMP_(ULONG) Release() override { return 1; }
    STDMETHODIMP_(void) SetFillMode(D2D1_FILL_MODE) override {} STDMETHODIMP_(void) SetSegmentFlags(D2D1_PATH_SEGMENT) override {} STDMETHODIMP_(void) BeginFigure(D2D1_POINT_2F p, D2D1_FIGURE_BEGIN b) override { to->BeginFigure(m(p), b); } STDMETHODIMP_(void) EndFigure(D2D1_FIGURE_END e) override { to->EndFigure(e); } STDMETHODIMP Close() override { return S_OK; }
    STDMETHODIMP_(void) AddLines(const D2D1_POINT_2F* p, UINT32 n) override { for (UINT32 i = 0; i < n; i++) to->AddLine(m(p[i])); }
    STDMETHODIMP_(void) AddBeziers(const D2D1_BEZIER_SEGMENT* q, UINT32 n) override { for (UINT32 i = 0; i < n; i++) to->AddBezier({m(q[i].point1), m(q[i].point2), m(q[i].point3)}); } };
  struct Tracer : IDWriteTextRenderer {                    // turns laid-out text into one shape, so it can be outlined properly
    Shift& to; explicit Tracer(Shift& s) : to(s) {}
    STDMETHODIMP QueryInterface(REFIID, void** o) override { *o = nullptr; return E_NOINTERFACE; } STDMETHODIMP_(ULONG) AddRef() override { return 1; } STDMETHODIMP_(ULONG) Release() override { return 1; }
    STDMETHODIMP IsPixelSnappingDisabled(void*, BOOL* b) override { *b = TRUE; return S_OK; } STDMETHODIMP GetCurrentTransform(void*, DWRITE_MATRIX* m) override { *m = {1, 0, 0, 1, 0, 0}; return S_OK; } STDMETHODIMP GetPixelsPerDip(void*, FLOAT* f) override { *f = 1; return S_OK; }
    STDMETHODIMP DrawUnderline(void*, FLOAT, FLOAT, DWRITE_UNDERLINE const*, IUnknown*) override { return S_OK; } STDMETHODIMP DrawStrikethrough(void*, FLOAT, FLOAT, DWRITE_STRIKETHROUGH const*, IUnknown*) override { return S_OK; } STDMETHODIMP DrawInlineObject(void*, FLOAT, FLOAT, IDWriteInlineObject*, BOOL, BOOL, IUnknown*) override { return S_OK; }
    STDMETHODIMP DrawGlyphRun(void*, FLOAT x, FLOAT y, DWRITE_MEASURING_MODE, DWRITE_GLYPH_RUN const* r, DWRITE_GLYPH_RUN_DESCRIPTION const*, IUnknown*) override { to.x = x; to.y = y; if (r->glyphCount) r->fontFace->GetGlyphRunOutline(r->fontEmSize, r->glyphIndices, r->glyphAdvances, r->glyphOffsets, r->glyphCount, r->isSideways, r->bidiLevel % 2, &to); return S_OK; } };
  Glyphs& glyphs(const cut::Words& w, float wide) {        // laid out on a 1080-wide sheet, middle at 0,0
    std::wstring k = std::to_wstring(int(w.size * 10000)) + L"/" + std::to_wstring(int(wide)) + L"/" + w.s; auto& m = made[k]; m.used = ++tick; if (m.g || m.w < 0) return m; if (made.size() > 40) for (auto i = made.begin(); i != made.end();) { if (i->second.used + 200 < tick) i = made.erase(i); else ++i; }
    Com<IDWriteTextFormat> f; Com<IDWriteTextLayout> l; float px = std::max(8.f, w.size * 1080), room = wide * .88f; m.w = -1; if (FAILED(dw->CreateTextFormat(face.c_str(), nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, px, L"en-us", &f))) return m; f->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); f->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_UNIFORM, px * 1.12f, px * .88f); if (FAILED(dw->CreateTextLayout(w.s.c_str(), UINT32(w.s.size()), f, room, 4000, &l))) return m;
    DWRITE_TEXT_METRICS t; l->GetMetrics(&t); m.w = t.width; m.h = t.height; Com<ID2D1PathGeometry> g; Com<ID2D1GeometrySink> k2; if (FAILED(d2->CreatePathGeometry(&g)) || FAILED(g->Open(&k2))) return m; k2->SetFillMode(D2D1_FILL_MODE_WINDING); Shift sh(k2); Tracer r(sh); l->Draw(nullptr, &r, -room / 2, -t.height / 2); if (SUCCEEDED(k2->Close())) g->QueryInterface(__uuidof(ID2D1Geometry), (void**)&m.g); return m; }
  // The spare byte in a video frame means nothing, so it is never read. Color changes happen on the graphics card. Without one, the picture is simply drawn as it is.
  ID2D1RenderTarget* of = nullptr; Com<ID2D1DeviceContext> dc; Com<ID2D1Effect> fx; void loose() { fx.reset(); dc.reset(); of = nullptr; }
  void paint(ID2D1RenderTarget* rt, ID2D1Bitmap* b, D2D1_RECT_F r, float a, const cut::Grade* g) {
    if (g && of != rt) { static const GUID kMatrix = {0x921F03D6, 0x641C, 0x47DF, {0x85, 0x2D, 0xB4, 0xBB, 0x61, 0x53, 0xAE, 0x11}}; loose(); of = rt; if (FAILED(rt->QueryInterface(__uuidof(ID2D1DeviceContext), (void**)&dc)) || FAILED(dc->CreateEffect(kMatrix, &fx))) { fx.reset(); logf("no color effects here"); } }
    if (!g || !fx) { rt->DrawBitmap(b, r, a, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR); return; }
    D2D1_MATRIX_5X4_F m = {}; for (int o = 0; o < 3; o++) { for (int i = 0; i < 3; i++) m.m[i][o] = g->m[o][i] * a; m.m[4][o] = g->m[o][3] * a; } m.m[4][3] = a; const UINT32 straight = 2; fx->SetValue(1, D2D1_PROPERTY_TYPE_ENUM, (const BYTE*)&straight, sizeof straight); const BOOL clamp = TRUE; fx->SetValue(2, D2D1_PROPERTY_TYPE_BOOL, (const BYTE*)&clamp, sizeof clamp); fx->SetInput(0, b); fx->SetValue(0, D2D1_PROPERTY_TYPE_MATRIX_5X4, (const BYTE*)&m, sizeof m); auto z = b->GetSize(); D2D1_MATRIX_3X2_F was; dc->GetTransform(&was); dc->SetTransform(D2D1::Matrix3x2F::Scale((r.right - r.left) / z.width, (r.bottom - r.top) / z.height) * D2D1::Matrix3x2F::Translation(r.left, r.top) * *(D2D1::Matrix3x2F*)&was);
    Com<ID2D1Image> out; fx->GetOutput(&out); dc->DrawImage(out, nullptr, nullptr, D2D1_INTERPOLATION_MODE_LINEAR, D2D1_COMPOSITE_MODE_SOURCE_OVER); dc->SetTransform(was); fx->SetInput(0, nullptr); }
  static cut::Box spread(const Glyphs& g, const cut::Words& w, cut::Box f) { float u = f.w / 1080 * (f.w > f.h ? f.h / f.w : 1), a = g.w * u + 30 * u, b = g.h * u + 16 * u; return {f.x + w.x * f.w - a / 2, f.y + w.y * f.h - b / 2, a, b}; }   // where words sit in a frame
  cut::Box where(const cut::Words& w, cut::Box f) { return spread(glyphs(w, f.w > f.h ? 1080 * f.w / f.h : 1080), w, f); }
  void words(ID2D1RenderTarget* rt, const cut::Words& w, cut::Box f, double T, double total) {
    double in = T - (w.all ? 0 : w.from), left = (w.all ? total : w.to) - T; if (in < -1e-6 || left <= 0 || w.s.empty()) return; Glyphs& g = glyphs(w, f.w > f.h ? 1080 * f.w / f.h : 1080); if (!g.g) return; float k = 1, a = 1; if (!w.all) { double q = std::clamp(in / .2, 0., 1.), c = 1.9; k = float(1 + (c + 1) * std::pow(q - 1, 3) + c * std::pow(q - 1, 2)) * .45f + .55f; a = float(std::min({1., in / .06 + .35, left / .1})); }   // pops in, with a little overshoot
    float u = f.w / 1080 * (f.w > f.h ? f.h / f.w : 1), px = w.size * 1080; D2D1_MATRIX_3X2_F was; rt->GetTransform(&was); rt->SetTransform(D2D1::Matrix3x2F::Scale(u * k, u * k) * D2D1::Matrix3x2F::Translation(f.x + w.x * f.w, f.y + w.y * f.h) * *(D2D1::Matrix3x2F*)&was);
    int tint = kTints[w.color]; bool light = ((tint >> 16 & 255) * 3 + (tint >> 8 & 255) * 6 + (tint & 255)) > 1300; Com<ID2D1SolidColorBrush> b; rt->CreateSolidColorBrush(D2D1::ColorF(UINT32(tint), a), &b); if (!b) { rt->SetTransform(was); return; } auto set = [&](int c, float o) { b->SetColor(D2D1::ColorF(UINT32(c), o * a)); };
    if (w.style == 1) { float x = g.w / 2 + px * .3f, y = g.h / 2 + px * .14f; rt->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(-x, -y, x, y), px * .24f, px * .24f), b); set(light ? 0x111216 : 0xFFFFFF, 1); rt->FillGeometry(g.g, b); }
    else if (w.style == 2) { set(0x2A0703, 1); rt->DrawGeometry(g.g, b, px * .2f, round); D2D1_GRADIENT_STOP s[2] = {{0, D2D1::ColorF(UINT32(w.color ? 0xFFFFFF : 0xFFE27A), a)}, {1, D2D1::ColorF(UINT32(w.color ? tint : 0xFF4A2E), a)}}; if (a < 1) set(tint, 1); Com<ID2D1GradientStopCollection> c; Com<ID2D1LinearGradientBrush> q; rt->CreateGradientStopCollection(s, 2, D2D1_GAMMA_2_2, D2D1_EXTEND_MODE_CLAMP, &c); if (c) rt->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0, -g.h / 2 + px * .15f}, {0, g.h / 2 - px * .1f}), c, &q); if (q) rt->FillGeometry(g.g, q); }
    else if (w.style == 3) { set(0, .16f); for (int i = 4; i > 0; i--) rt->DrawGeometry(g.g, b, px * .06f * i, round); set(tint, 1); rt->FillGeometry(g.g, b); }
    else { set(0, 1); rt->DrawGeometry(g.g, b, px * .19f, round); set(tint, 1); rt->FillGeometry(g.g, b); }
    rt->SetTransform(was); }
  // a: the frame on screen. b, mix: the next one, faded in, for slow motion. soft: the blurred copy behind a zoomed-out picture
  void frame(ID2D1RenderTarget* rt, cut::Box f, const cut::Project& p, double T, ID2D1Bitmap* a, ID2D1Bitmap* b, float mix, ID2D1Bitmap* soft) {
    auto R = [](cut::Box b) { return D2D1::RectF(b.x, b.y, b.x + b.w, b.y + b.h); }; rt->PushAxisAlignedClip(R(f), D2D1_ANTIALIAS_MODE_ALIASED); Com<ID2D1SolidColorBrush> q; rt->CreateSolidColorBrush(D2D1::ColorF(UINT32(p.back == cut::Dark ? 0x14161B : 0)), &q); if (q) rt->FillRectangle(R(f), q);
    const cut::Grade gr = cut::grade(p.tone, p.strength, p.light); const cut::Grade* g = p.tone || p.light != 0 ? &gr : nullptr;
    if (a) { auto z = a->GetSize(); for (int top = p.split && p.shape ? 1 : 0; top >= 0; top--) { cut::Box n = cut::pane(p, f, top), d = cut::place(z.width, z.height, n, p.look(T, top)); rt->PushAxisAlignedClip(R(n), D2D1_ANTIALIAS_MODE_ALIASED); if (soft && p.back == cut::Blur && (d.w < n.w - 1 || d.h < n.h - 1)) { auto s = soft->GetSize(); paint(rt, soft, R(cut::place(s.width, s.height, n, {1.12f, .5f, .5f})), 1, g); }
        paint(rt, a, R(d), 1, g); if (b && mix > .01f) paint(rt, b, R(d), mix, g); rt->PopAxisAlignedClip(); } }
    float dark, light; p.veil(T, dark, light); if (q) for (int k = 0; k < 2; k++) if (const float v = k ? light : dark; v > .003f) { q->SetColor(D2D1::ColorF(k ? 0xFFFFFF : 0, v)); rt->FillRectangle(R(f), q); }
    const double total = p.total(); for (auto& w : p.words) words(rt, w, f, T, total); rt->PopAxisAlignedClip(); }
};
