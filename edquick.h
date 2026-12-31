// The quick editor, inside Nabbed itself: for people who want a simple edit without Nabbed Studio. One big viewer, the edit as a strip you trim and
// split, and four easy panels: Trim, Format, Text, Sound. Export is one click. "Open in Nabbed Studio" carries the same edit over for the full editor.
#pragma once

static bool qTrimming = false; static double qFrozen = 0;
static void quickStrip(RF r) {   // the whole edit: drag a clip's ends to trim it, click to move the playhead
  auto& p = E->p; fill(r, 0x141417, 1, 10); if (p.parts.empty()) { Raw keep; text(L"Add a clip to start.", r, 12, 0x8A8A94, 500, 1); return; }
  const double total = std::max(.1, qTrimming ? qFrozen : p.total()); const float x0 = r.left + 16, w = r.right - r.left - 32, pps = float(w / total), ty = r.top + 22, th = r.bottom - r.top - 32; const double T = E->reel->pos(); const int h = here();
  { Raw keep; const int step = total > 120 ? 30 : total > 40 ? 10 : total > 12 ? 2 : 1; for (int s = 0; s <= int(total); s += step) { const float x = x0 + s * pps; fill(rc(x, r.top + 6, 1, 6), 0xFFFFFF, .25f); wchar_t b[16]; swprintf(b, 16, L"%d:%02d", s / 60, s % 60); text(b, rc(x + 3, r.top + 3, 50, 12), 9, 0x7C7C84, 500); } }
  grab(rc(x0 - 6, r.top, w + 12, r.bottom - r.top), [x0, pps, total](int ph) { if (ph == 0) E->reel->play(false); E->reel->seek(std::clamp(double(mouse.x - x0) / pps, 0., std::max(0., total - .02))); }, IDC_ARROW);
  for (size_t i = 0; i < p.parts.size(); i++) { const auto& q = p.parts[i]; if (q.gap) continue; const float a = x0 + float(p.start(int(i)) * pps), b = a + float(q.len() * pps); RF c = rc(a + 1, ty, std::max(2.f, b - a - 2), th); fill(c, 0x24242A, 1, 6);
    { auto& f = *E->films[q.src]; std::lock_guard<std::mutex> l(f.m); if (!f.v.empty() && b - a > 8) { const float iw = th * 16 / 9; rt->PushAxisAlignedClip(c, D2D1_ANTIALIAS_MODE_ALIASED); for (float x = a; x < b; x += iw) { const double at = q.from + (x - a) / pps * q.speed; size_t k = 0; for (size_t m = 1; m < f.v.size(); m++) if (std::fabs(f.v[m]->at - at) < std::fabs(f.v[k]->at - at)) k = m; auto& z = *f.v[k]; if (!z.b) rt->CreateBitmap(D2D1::SizeU(z.w, z.h), z.px.data(), z.w * 4, D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE), 96, 96), &z.b); if (z.b) picture(z.b, rc(x, ty, iw, th), 0); } rt->PopAxisAlignedClip(); } }
    if (std::fabs(q.speed - 1) > .01) { wchar_t s[16]; swprintf(s, 16, L"%gx", std::round(q.speed * 100) / 100); RF sb = rc(a + 6, ty + 5, width(s, 10, 700) + 12, 18); fill(sb, 0x000000, .65f, 4); Raw keep; text(s, sb, 10, 0xFFFFFF, 700, 1); }
    const bool sel = int(i) == h; edge(c, sel ? Hot : 0x000000, sel ? 1.f : .6f, 6, sel ? 2.f : 1.f);
    const int k = int(i); const double secs = E->films[q.src]->pb.secs;
    for (int side = 0; side < 2; side++) { RF hd = side ? rc(b - 13, ty, 12, th) : rc(a + 1, ty, 12, th); const bool o = in(hd) || (held && qTrimming); if (sel || in(c)) { fill(hd, o ? 0xFFFFFF : Hot, o ? 1.f : .9f, 5); for (int g = 0; g < 2; g++) fill(rc(hd.left + 4 + g * 3, hd.top + th / 2 - 8, 1.5f, 16), 0x000000, .55f); }
      grab(hd, [k, side, pps, secs](int ph) { static double v0; if (k >= int(E->p.parts.size())) return; auto& q = E->p.parts[k]; if (ph == 0) { mark(); v0 = side ? q.to : q.from; qFrozen = E->p.total(); qTrimming = true; E->reel->play(false); return; }
        if (ph == 2) { qTrimming = false; touch(); return; } const double d = (mouse.x - pressed.x) / pps * q.speed; if (side) q.to = std::clamp(v0 + d, q.from + .25, secs); else q.from = std::clamp(v0 + d, 0., q.to - .25); touch(); const double s = E->p.start(k); E->reel->seek(side ? s + std::max(0., q.len() - .03) : s); }, IDC_SIZEWE);
      hint(hd, side ? L"Drag to trim the end" : L"Drag to trim the start"); } }
  const float px = x0 + float(T * pps); fill(rc(px - 1, r.top + 2, 2, r.bottom - r.top - 4), 0xFFFFFF); poly({{px - 6, r.top + 2}, {px + 6, r.top + 2}, {px, r.top + 10}}, 0xFFFFFF); }

static void qButton(const wchar_t* s, int ic, float& x, float y, bool accent, std::function<void()> f, const wchar_t* tip) { const float bw = width(s, 11, 600) + (ic >= 0 ? 40 : 24); RF b = rc(x, y, bw, 32); const bool o = in(b); fill(b, accent ? (o ? 0xF06A4F : Hot) : o ? 0x34343C : 0x26262C, 1, 8); if (ic >= 0) icon(ic, b.left + 12, b.top + 8, 16, accent ? 0xFFFFFF : o ? 0xFFFFFF : Soft); { Raw keep; text(s, rc(b.left + (ic >= 0 ? 34 : 12), b.top, bw - (ic >= 0 ? 40 : 24), 32), 11, 0xFFFFFF, 600); } hit(b, f); if (tip) hint(b, tip); x += bw + 8; }

#define QF(field) [](){ auto* q = insPart(); return q ? q->field : 0.f; }, [](float v) { if (auto* q = insPart()) q->field = v; }
static void quickTrimPanel(float x, float y, float w) {
  { Raw keep; text(L"Drag the bright ends of a clip in the strip to trim it.", rc(x, y, w, 18), 11, 0xB0B0B8, 500); text(L"Split cuts at the playhead.", rc(x, y + 20, w, 18), 11, 0xB0B0B8, 500); } y += 52;
  cut::Part* q = insPart(); if (!q) return;
  insHead(L"This part", x, y, w, std::fabs(q->speed - 1) > .01 || q->vfi > 0 || q->vfo > 0, []{ if (auto* q = insPart()) { q->speed = 1; q->vfi = q->vfo = 0; } });
  { Raw keep; text(L"Speed", rc(x, y, w * .36f, 28), 11, Soft, 500); } { const float sp[] = {.25f, .5f, 1, 1.5f, 2, 4}; const wchar_t* sn[] = {L"0.25x", L"0.5x", L"1x", L"1.5x", L"2x", L"4x"}; const float bw = (w * .64f - 5 * 4) / 6; for (int i = 0; i < 6; i++) { RF b = rc(x + w * .36f + i * (bw + 4), y, bw, 28); const bool on = std::fabs(q->speed - sp[i]) < .01f; fill(b, on ? Hot : in(b) ? 0x34343C : 0x26262C, 1, 6); { Raw keep; text(sn[i], b, 10, 0xFFFFFF, 600, 1); } const float v = sp[i]; hit(b, [v]{ if (auto* q = insPart()) { mark(); const double keep = q->len() * q->speed; q->speed = v; (void)keep; touch(); } }); } } y += 38;
  insRow(L"Fade in", x, y, w, QF(vfi), 0, 3, .01f, fmt(L"%.1f s"), 0); y += 30; insRow(L"Fade out", x, y, w, QF(vfo), 0, 3, .01f, fmt(L"%.1f s"), 0); y += 30;
  insRow(L"Clip volume", x, y, w, QF(vol), 0, 3.98f, .01f, fmt(L"%.0f%%", 100), 1); y += 30; }

static void quickSoundPanel(float x, float y, float w) {
  auto& p = E->p; RF r = rc(x, y, w, 64); fill(r, 0x1C1C22, 1, 10); edge(r, p.norm ? Hot : 0xFFFFFF, p.norm ? .9f : .08f, 10, 1); { Raw keep; text(L"Even out loudness", rc(r.left + 14, r.top + 8, w - 90, 22), 12, 0xFFFFFF, 700); text(L"-14 LUFS, the level YouTube and TikTok play at", rc(r.left + 14, r.top + 32, w - 90, 20), 10, 0x9A9AA2, 500); }
  RF t = rc(r.right - 62, r.top + 20, 46, 24); fill(t, p.norm ? Hot : 0x3A3A42, 1, 12); fill(rc(p.norm ? t.right - 22 : t.left + 2, t.top + 2, 20, 20), 0xFFFFFF, 1, 10); hit(r, []{ mark(); E->p.norm = !E->p.norm; if (E->p.norm) { E->p.normStd = 0; E->p.normLufs = -14; E->p.normPeak = -1; } touch(); }); hint(r, L"Makes the export as loud as YouTube and TikTok expect, without clipping");
  drawSoundTab(x, y + 80, w); }

static void drawQuickPage(float W, float H) {
  fill(rc(0, 0, W, H), 0x0E0E11); const float topH = 52, stripH = std::clamp(H * .2f, 120.f, 170.f), barH = 48, panW = W >= 1500 ? 400.f : 360.f, viewH = H - topH - stripH - barH - 16;
  E->libW = 0; E->insW = panW; E->srcBox = {};
  { RF tb = rc(0, 0, W, topH); fill(tb, 0x16161A); fill(rc(0, topH - 1, W, 1), 0x000000, .6f); float bx = 12; qButton(L"Back", IBack, bx, 10, false, []{ closeEditor(); }, L"Back to your clips. Your edit is kept");
    { Raw keep; text(E->c ? E->c->game : L"", rc(bx + 8, 0, W / 2 - bx, topH), 14, 0xF0F0F4, 700); }
    float rx = W - 12; auto right = [&](const wchar_t* s, int ic, bool acc, std::function<void()> f, const wchar_t* tip) { const float bw = width(s, 11, 600) + (ic >= 0 ? 40 : 24) + (s[0] ? 0 : -8); rx -= bw + 8; float x = rx + 8; qButton(s, ic, x, 10, acc, f, tip); };
    right(L"Export", IShare, true, []{ menu.clear(); item(IVideo, L"Best quality", L"", []{ export_(Best); }); item(IVideo, L"Under 10 MB (Discord)", L"", []{ export_(Small); }); item(IImage, L"GIF", L"", []{ export_(Gif); }); menuAt = {mouse.x - 120, mouse.y + 18}; }, L"Save the finished video next to the clip");
#ifndef NABBED_STUDIO
    right(L"Open in Nabbed Studio", IFilm, false, []{ E->changed = true; const CP c = E->c; const cut::Project p = E->p; const std::wstring slot = E->slot; closeEditor(); toStudio(c, &p, slot); }, L"The full editor: pages like DaVinci Resolve, colour, Fusion and more");
#endif
    right(L"", IRedo, false, []{ back(true); }, L"Redo (Ctrl+Y)"); right(L"", IUndo, false, []{ back(false); }, L"Undo (Ctrl+Z)"); }
  const RF view = rc(12, topH + 10, W - panW - 34, viewH); E->foot = H - view.bottom; drawProgramViewer(view);
  { const RF P = rc(W - panW - 12, topH + 10, panW, viewH); fill(P, 0x17171B, 1, 12); const wchar_t* tabs[] = {L"Trim", L"Format", L"Text", L"Sound"}; const int ics[] = {IScissors, ICrop, IType, IMusic}; const float tw = (panW - 16) / 4;
    for (int i = 0; i < 4; i++) { RF b = rc(P.left + 8 + i * tw, P.top + 8, tw - 4, 54); const bool on = E->qPanel == i, o = in(b); fill(b, on ? 0x2A2A32 : o ? 0x222228 : 0x17171B, 1, 8); if (on) fill(rc(b.left + 14, b.bottom - 3, tw - 32, 3), Hot, 1, 2); icon(ics[i], b.left + tw / 2 - 10, b.top + 9, 18, on ? 0xFFFFFF : Soft); { Raw keep; text(tabs[i], rc(b.left, b.top + 30, tw - 4, 18), 11, on ? 0xFFFFFF : 0xA0A0A8, 600, 1); } const int k = i; hit(b, [k]{ E->qPanel = k; E->scroll = 0; E->typing = false; }); }
    E->panelEnd = P.bottom; pane(rc(P.left + 8, P.top + 72, panW - 16, viewH - 80), E->scroll, E->scrollMax, [](float x, float y, float w) { switch (E->qPanel) { case 0: quickTrimPanel(x, y, w); break; case 1: drawFrameTab(x, y, w); break; case 2: drawTextTab(x, y, w); break; default: quickSoundPanel(x, y, w); } }); }
  { const float by = view.bottom + 8; float bx = 12;
    qButton(L"Split", IScissors, bx, by + 1, false, []{ slice(); }, L"Cut at the playhead (Ctrl+B)"); qButton(L"Delete part", ITrash, bx, by + 1, false, []{ if (E->p.parts.size() > 1) removePart(); else say(L"That's the only part. Trim it instead."); }, L"Take out the part under the playhead"); qButton(L"Add clip", IPlus, bx, by + 1, false, []{ E->pickFor = 0; E->picking = true; E->pick = 0; E->reel->play(false); }, L"Join another clip onto the end"); }
  quickStrip(rc(12, H - stripH - 8, W - 24, stripH)); if (E->picking) drawPicker(W, H); drawKeys(W, H); }
