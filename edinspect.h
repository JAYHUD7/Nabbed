// The Inspector's clip sections: Transform, Cropping, Composite, Speed Change and Audio, for the clip under the playhead.
#pragma once

static float clipEffects(float x, float y, float w);
static cut::Part* insPart() { if (E->p.parts.empty()) return nullptr; const int h = here(); if (h < 0 || h >= int(E->p.parts.size()) || E->p.parts[h].gap) return nullptr; return &E->p.parts[h]; }
static bool twiceAt(RF r) { static DWORD t = 0; static float x = -1, y = -1; const DWORD now = GetTickCount(); const bool two = now - t < GetDoubleClickTime() && std::fabs(x - r.left) < .5f && std::fabs(y - r.top) < .5f; t = two ? 0 : now; x = r.left; y = r.top; return two; }   // a second press on the same control soon after the first
using Getf = std::function<float()>; using Setf = std::function<void(float)>; using Showf = std::function<std::wstring(float)>;
static Showf fmt(const wchar_t* f, float mult = 1, float add = 0) { return [f, mult, add](float v) { wchar_t b[32]; swprintf(b, 32, f, (v + add) * mult); return std::wstring(b); }; }

static void insHead(const wchar_t* name, float x, float& y, float w, bool changed, std::function<void()> reset) {
  y += 4; fill(rc(x - 16, y, w + 32, 30), 0x1F1F24); fill(rc(x - 16, y + 29, w + 32, 1), Seam); { Raw keep; text(name, rc(x, y, w, 30), 12, 0xE8E8EE, 700); }
  if (changed) { RF r = rc(x + w - 24, y + 4, 22, 22); if (in(r)) fill(r, 0x3A3A40, 1, 3); icon(IUndo, x + w - 20, y + 8, 14, Soft); hit(r, [reset]{ mark(); reset(); touch(); }); hint(r, L"Reset this section"); } y += 38; }

static void numBox(RF r, Getf get, Setf set, float lo, float hi, float perPx, Showf show, float neutral) {   // drag left or right; Shift is finer; right-click resets
  const bool o = in(r) || (held && in(r)); fill(r, o ? 0x2C2C32 : 0x18181C, 1, 3); edge(r, 0xFFFFFF, .06f, 3, 1); const float v = get(); { Raw keep; text(show(v), rc(r.left, r.top, r.right - r.left - 7, r.bottom - r.top), 11, std::fabs(v - neutral) > 1e-5f ? 0xFFFFFF : Soft, 600, 2); }
  grab(r, [get, set, lo, hi, perPx, r, neutral](int ph) { static float s; static bool reset; if (ph == 0) { mark(); s = get(); reset = twiceAt(r); if (reset) { set(neutral); touch(); } return; } if (reset) return; if (ph == 2) return; set(std::clamp(s + (mouse.x - pressed.x) * perPx * (GetKeyState(VK_SHIFT) < 0 ? .1f : 1.f), lo, hi)); touch(); }, IDC_SIZEWE);
  rhit(r, [set, neutral]{ item(IUndo, L"Reset", L"", [set, neutral]{ mark(); set(neutral); touch(); }); }); }

static void insRow(const wchar_t* label, float x, float y, float w, Getf get, Setf set, float lo, float hi, float perPx, Showf show, float neutral, bool bar = true) {
  { Raw keep; text(label, rc(x, y, w * .36f, 24), 11, Soft, 500); } { RF lr = rc(x, y, w * .36f - 24, 24); hit(lr, [lr, set, neutral]{ if (twiceAt(lr)) { mark(); set(neutral); touch(); } }); hint(lr, L"Double-click to reset"); } const float bx = x + w - 92, bw = 70; const float v = get();
  if (bar) { const float sx = x + w * .36f, sw = bx - sx - 10; if (sw > 30) { const float k = std::clamp((v - lo) / (hi - lo), 0.f, 1.f), z = std::clamp((neutral - lo) / (hi - lo), 0.f, 1.f); fill(rc(sx, y + 11, sw, 2), 0x3A3A42, 1, 1); fill(rc(sx + sw * std::min(k, z), y + 11, sw * std::fabs(k - z), 2), Accent, 1, 1); fill(rc(sx + sw * k - 5, y + 7, 10, 10), 0xD8D8DE, 1, 5);
      RF t = rc(sx - 6, y, sw + 12, 24); grab(t, [get, set, lo, hi, sx, sw, t, neutral](int ph) { static bool reset; if (ph == 0) { mark(); reset = twiceAt(t); if (reset) { set(neutral); touch(); return; } } if (ph == 2 || reset) return; set(lo + std::clamp((mouse.x - sx) / sw, 0.f, 1.f) * (hi - lo)); touch(); }); } }
  numBox(rc(bx, y, bw, 24), get, set, lo, hi, perPx, show, neutral);
  if (std::fabs(v - neutral) > 1e-5f) { RF r = rc(x + w - 18, y + 3, 18, 18); icon(IUndo, x + w - 16, y + 5, 13, in(r) ? 0xFFFFFF : Mute); hit(r, [set, neutral]{ mark(); set(neutral); touch(); }); } }

static void insPair(const wchar_t* label, float x, float y, float w, Getf gx, Setf sx, Getf gy, Setf sy, float lo, float hi, float perPx, Showf show, float neutral) {
  { Raw keep; text(label, rc(x, y, w * .36f, 24), 11, Soft, 500); } { RF lr = rc(x, y, w * .36f - 24, 24); hit(lr, [lr, sx, sy, neutral]{ if (twiceAt(lr)) { mark(); sx(neutral); sy(neutral); touch(); } }); hint(lr, L"Double-click to reset"); } const float bw = (w * .64f - 44) / 2; float u = x + w * .36f;
  { Raw keep; text(L"X", rc(u, y, 12, 24), 10, Mute, 700); } numBox(rc(u + 12, y, bw, 24), gx, sx, lo, hi, perPx, show, neutral); u += 14 + bw + 4;
  { Raw keep; text(L"Y", rc(u, y, 12, 24), 10, Mute, 700); } numBox(rc(u + 12, y, bw, 24), gy, sy, lo, hi, perPx, show, neutral);
  if (std::fabs(gx() - neutral) > 1e-5f || std::fabs(gy() - neutral) > 1e-5f) { RF r = rc(x + w - 18, y + 3, 18, 18); icon(IUndo, x + w - 16, y + 5, 13, in(r) ? 0xFFFFFF : Mute); hit(r, [sx, sy, neutral]{ mark(); sx(neutral); sy(neutral); touch(); }); } }

static void flipBtn(const wchar_t* s, float x, float y, float w, bool on, std::function<void()> f) { RF r = rc(x, y, w, 24); fill(r, on ? 0x45454C : in(r) ? 0x2C2C32 : 0x18181C, 1, 3); { Raw keep; text(s, r, 11, on ? 0xFFFFFF : Soft, 600, 1); } hit(r, [f]{ mark(); f(); touch(); }); }

#define PF(field) [](){ auto* q = insPart(); return q ? q->field : 0.f; }, [](float v) { if (auto* q = insPart()) q->field = v; }

static double partT(const cut::Part* q) { const int i = int(q - E->p.parts.data()); return E->reel->pos() - E->p.start(i); }   // the playhead in seconds from this clip's start
static Getf KG(float cut::Part::* f, cut::Curve cut::Part::* c) { return [f, c]{ auto* q = insPart(); if (!q) return 0.f; return (q->*c).k.empty() ? q->*f : (q->*c).at(partT(q)); }; }
static Setf KS(float cut::Part::* f, cut::Curve cut::Part::* c, float cut::Part::* f2 = nullptr) { return [f, c, f2](float v) { auto* q = insPart(); if (!q) return; if (!(q->*c).k.empty()) (q->*c).set(partT(q), v); q->*f = v; if (f2) q->*f2 = v; }; }
static void keyDia(float x, float y, std::vector<cut::Curve cut::Part::*> cs, std::vector<float cut::Part::*> fs) {   // Resolve's keyframe diamond at the end of a row: filled when there is a key at the playhead
  cut::Part* q = insPart(); if (!q) return; const double t = partT(q); bool here = false, any = false; for (auto c : cs) { for (auto& k : (q->*c).k) if (std::fabs(k.t - t) < .02) here = true; any |= !(q->*c).k.empty(); }
  RF d = rc(x, y + 4, 16, 16); const bool o = in(d); const float cx = x + 8, cy = y + 12; poly({{cx, cy - 6}, {cx + 6, cy}, {cx, cy + 6}, {cx - 6, cy}}, here ? Accent : o ? 0xFFFFFF : any ? 0xB0B0B8 : 0x6A6A72); if (!here) poly({{cx, cy - 4}, {cx + 4, cy}, {cx, cy + 4}, {cx - 4, cy}}, 0x1C1C20);
  hit(d, [cs, fs, here]{ auto* q = insPart(); if (!q) return; const double t = partT(q); mark(); for (size_t i = 0; i < cs.size(); i++) { cut::Curve& c = q->*cs[i]; if (here) { for (auto& k : c.k) if (std::fabs(k.t - t) < .02) { c.drop(k.t); break; } if (c.k.empty()) q->*fs[i] = c.base; } else { const float v = c.k.empty() ? q->*fs[i] : c.at(t); c.set(t, v); } } touch(); });
  hint(d, here ? L"Remove the keyframe here" : any ? L"Add a keyframe here" : L"Keyframe: the value can change over time"); }
static void sizingPanel(RF r, int) {   // Resolve's Sizing palette on the Color page: the same transform as the Edit page's Inspector
  const float x = r.left + 10, w = std::min(460.f, r.right - r.left - 20); float y = r.top + 34;
  insRow(L"Zoom", x, y, w - 22, KG(&cut::Part::zx, &cut::Part::kz), KS(&cut::Part::zx, &cut::Part::kz, &cut::Part::zy), -.99f, 9, .005f, fmt(L"%.3f", 1, 1), 0); keyDia(x + w - 16, y, {&cut::Part::kz}, {&cut::Part::zx}); y += 30;
  insRow(L"Pan", x, y, w - 22, KG(&cut::Part::px, &cut::Part::kx), KS(&cut::Part::px, &cut::Part::kx), -3, 3, .002f, fmt(L"%.0f", 1080), 0); keyDia(x + w - 16, y, {&cut::Part::kx}, {&cut::Part::px}); y += 30;
  insRow(L"Tilt", x, y, w - 22, KG(&cut::Part::py, &cut::Part::ky), KS(&cut::Part::py, &cut::Part::ky), -3, 3, .002f, fmt(L"%.0f", 1080), 0); keyDia(x + w - 16, y, {&cut::Part::ky}, {&cut::Part::py}); y += 30;
  insRow(L"Rotate", x, y, w - 22, KG(&cut::Part::rot, &cut::Part::kr), KS(&cut::Part::rot, &cut::Part::kr), -180, 180, .2f, fmt(L"%.1f\u00B0"), 0); keyDia(x + w - 16, y, {&cut::Part::kr}, {&cut::Part::rot}); y += 36;
  { Raw keep; wrap(L"Double-click a name to reset it. These are the clip's Transform settings, shared with the Edit page.", rc(x, y, r.right - r.left - 20, 34), 11, Mute, 500); } }
static float clipVideo(float x, float y, float w) {          // returns where the next thing goes
  cut::Part* q = insPart(); if (!q) { text(L"Put the playhead on a clip to change it here.", rc(x, y, w, 20), 11, Mute); return y + 30; }
  static bool zlink = true;
  insHead(L"Transform", x, y, w, q->keyed() || q->zx || q->zy || q->px || q->py || q->rot || q->fh || q->fv, []{ if (auto* q = insPart()) { q->zx = q->zy = q->px = q->py = q->rot = 0; q->fh = q->fv = false; q->kz = q->kx = q->ky = q->kr = cut::Curve(); } });
  insPair(L"Zoom", x, y, w - 22, []{ auto* q = insPart(); return !q ? 0.f : q->kz.k.empty() ? q->zx : q->kz.at(partT(q)); }, [](float v) { if (auto* q = insPart()) { if (!q->kz.k.empty()) q->kz.set(partT(q), v); q->zx = v; if (zlink) q->zy = v; } }, []{ auto* q = insPart(); return !q ? 0.f : q->kz.k.empty() ? q->zy : q->kz.at(partT(q)); }, [](float v) { if (auto* q = insPart()) { if (!q->kz.k.empty()) q->kz.set(partT(q), v); q->zy = v; if (zlink) q->zx = v; } }, -.99f, 9, .005f, fmt(L"%.3f", 1, 1), 0); keyDia(x + w - 16, y, {&cut::Part::kz}, {&cut::Part::zx});
  { RF r = rc(x + (w - 22) * .36f - 22, y + 4, 18, 16); icon(ILink, x + (w - 22) * .36f - 21, y + 4, 15, zlink ? Accent : Mute); hit(r, []{ zlink = !zlink; }); hint(r, zlink ? L"Zoom X and Y move together" : L"Zoom X and Y move apart"); } y += 30;
  insPair(L"Position", x, y, w - 22, KG(&cut::Part::px, &cut::Part::kx), KS(&cut::Part::px, &cut::Part::kx), KG(&cut::Part::py, &cut::Part::ky), KS(&cut::Part::py, &cut::Part::ky), -3, 3, .002f, fmt(L"%.0f", 1080), 0); keyDia(x + w - 16, y, {&cut::Part::kx, &cut::Part::ky}, {&cut::Part::px, &cut::Part::py}); y += 30;
  insRow(L"Rotation Angle", x, y, w - 22, KG(&cut::Part::rot, &cut::Part::kr), KS(&cut::Part::rot, &cut::Part::kr), -360, 360, .25f, fmt(L"%.2f"), 0); keyDia(x + w - 16, y, {&cut::Part::kr}, {&cut::Part::rot}); y += 30;
  { Raw keep; text(L"Flip", rc(x, y, w * .36f, 24), 11, Soft, 500); } { const float bw = (w * .64f - 6) / 2; flipBtn(L"Horizontal", x + w * .36f, y, bw, q->fh, []{ if (auto* q = insPart()) q->fh = !q->fh; }); flipBtn(L"Vertical", x + w * .36f + bw + 6, y, bw, q->fv, []{ if (auto* q = insPart()) q->fv = !q->fv; }); } y += 32;
  const int pw = E->films[q->src]->pb.w, ph = E->films[q->src]->pb.h; auto px = [](int n) { return [n](float v) { wchar_t b[24]; swprintf(b, 24, L"%.0f", v * n); return std::wstring(b); }; };
  insHead(L"Cropping", x, y, w, q->crop[0] || q->crop[1] || q->crop[2] || q->crop[3], []{ if (auto* q = insPart()) for (auto& c : q->crop) c = 0; });
  insRow(L"Crop Left", x, y, w, PF(crop[0]), 0, .95f, .002f, px(pw), 0); y += 30; insRow(L"Crop Right", x, y, w, PF(crop[1]), 0, .95f, .002f, px(pw), 0); y += 30;
  insRow(L"Crop Top", x, y, w, PF(crop[2]), 0, .95f, .002f, px(ph), 0); y += 30; insRow(L"Crop Bottom", x, y, w, PF(crop[3]), 0, .95f, .002f, px(ph), 0); y += 30;
  insHead(L"Composite", x, y, w, q->opd != 0 || !q->ko.k.empty(), []{ if (auto* q = insPart()) { q->opd = 0; q->ko = cut::Curve(); } });
  insRow(L"Opacity", x, y, w - 22, KG(&cut::Part::opd, &cut::Part::ko), KS(&cut::Part::opd, &cut::Part::ko), -1, 0, .004f, fmt(L"%.2f", 100, 1), 0); keyDia(x + w - 16, y, {&cut::Part::ko}, {&cut::Part::opd}); y += 30;
  insHead(L"Speed Change", x, y, w, q->speed != 1, []{ if (auto* q = insPart()) { const cut::Project old = E->p; q->speed = 1; E->p.follow(old); } });
  insRow(L"Speed %", x, y, w, []{ auto* q = insPart(); return q ? float(q->speed) : 1.f; }, [](float v) { if (auto* q = insPart()) { const cut::Project old = E->p; q->speed = std::clamp(double(v), .1, 16.); E->p.follow(old); } }, .1f, 4, .005f, fmt(L"%.2f", 100), 1); y += 30;
  { wchar_t b[48]; swprintf(b, 48, L"Duration  %s", tcode(q->len()).substr(3).c_str()); Raw keep; text(b, rc(x, y, w, 22), 11, Mute, 500); } y += 26;
  { Raw keep; text(L"Freeze", rc(x, y, w * .36f, 24), 11, Soft, 500); } flipBtn(L"Freeze frame at playhead", x + w * .36f, y, w * .64f, false, []{ E->undo.pop_back(); freezePart(here()); }); y += 34;
  return clipEffects(x, y, w); }

static float clipAudio(float x, float y, float w) {
  cut::Part* q = insPart(); if (!q) { text(L"Put the playhead on a clip to change its sound here.", rc(x, y, w, 20), 11, Mute); return y + 30; }
  insHead(L"Volume", x, y, w, q->vol != 1 || q->pan != 0, []{ if (auto* q = insPart()) { q->vol = 1; q->pan = 0; } });
  insRow(L"Volume", x, y, w, []{ auto* q = insPart(); return q ? (q->vol <= 0 ? -60.f : std::max(-60.f, 20 * std::log10(q->vol))) : 0.f; }, [](float d) { if (auto* q = insPart()) q->vol = d <= -59.9f ? 0 : std::pow(10.f, d / 20); }, -60, 12, .1f, [](float d) { wchar_t b[24]; if (d <= -59.9f) return std::wstring(L"-inf"); swprintf(b, 24, L"%.2f", d); return std::wstring(b); }, 0); y += 30;
  insRow(L"Pan", x, y, w, PF(pan), -1, 1, .005f, fmt(L"%.0f", 100), 0); y += 34;
  return y; }
#undef PF
