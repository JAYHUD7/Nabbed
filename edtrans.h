// Transitions: the library list, the Inspector's Transition tab, and dragging a transition's edges on the timeline.
#pragma once

struct TrGroup { const wchar_t* name; std::vector<int> kinds; };
static const TrGroup kTrGroups[] = {
  {L"Dissolve", {cut::Dissolve, cut::BlurDissolve, cut::DipColor, cut::ZoomBlend}},
  {L"Wipe", {cut::Wipe, cut::Iris, cut::Clock, cut::BarnDoor}},
  {L"Motion", {cut::Push, cut::Slide, cut::Whip, cut::Zoom, cut::Spin}},
  {L"Stylize", {cut::Flash, cut::GlitchCut}},
};
static bool hasDirection(int e) { return e == cut::Push || e == cut::Whip || e == cut::Wipe || e == cut::Clock || e == cut::BarnDoor; }
static bool hasSoftness(int e) { return e == cut::Wipe || e == cut::Iris; }

static void setTransition(int k, int e) { if (k <= 0 || k >= int(E->p.parts.size())) return; mark(); E->p.parts[k].enter = e; touch(); E->transSel = e ? k : -1; if (e) E->tab = 13; E->reel->seek(std::max(0., E->p.start(k) - std::max(.6, E->p.tlen(k)))); E->reel->play(true); }

static void transitionLibrary(float x, float y, float w) {
  const int k = cutHere(); { Raw keep; text(k <= 0 ? L"Add a second clip to put a transition between them." : L"Click one to put it on the cut nearest the playhead.", rc(x, y, w, 18), 11, Mute, 500); } y += 28;
  for (auto& g : kTrGroups) { { Raw keep; text(g.name, rc(x, y, w, 20), 11, Soft, 700); } y += 24;
    for (int e : g.kinds) { RF r = rc(x, y, w, 30); const bool on = k > 0 && E->p.parts[k].enter == e, o = in(r); fill(r, on ? 0x3A2A26 : o ? 0x2E2E34 : 0x1D1D22, 1, 4); if (on || o) edge(r, Accent, on ? 1 : .6f, 4, 1);
      { RF ic = rc(x + 8, y + 7, 26, 16); fill(ic, 0x3A3A42, 1, 3); fill(rc(x + 8, y + 7, 13, 16), 0x5A5A66, 1, 3); }
      { Raw keep; text(kEnterShown[e], rc(x + 42, y, w - 50, 30), 12, 0xE8E8EE, 500); } hint(r, kEnterAbout[e]); hit(r, [k, e]{ setTransition(k, e); }); y += 34; } y += 8; } }

static float transitionTab(float x, float y, float w) {     // the Inspector, when a transition is picked
  const int k = E->transSel; if (k <= 0 || k >= int(E->p.parts.size()) || !E->p.parts[k].enter) { Raw keep; text(L"Click a transition on the timeline to change it here.", rc(x, y, w, 20), 11, Mute, 500); return y + 30; }
  auto& q = E->p.parts[k]; const int e = q.enter;
  insHead(L"Transition", x, y, w, false, []{});
  { Raw keep; text(L"Type", rc(x, y, w * .36f, 26), 11, Soft, 500); RF r = rc(x + w * .36f, y, w * .64f, 26); fill(r, in(r) ? 0x2C2C32 : 0x18181C, 1, 3); edge(r, 0xFFFFFF, .06f, 3, 1); text(kEnterShown[e], rc(r.left + 8, y, r.right - r.left - 30, 26), 11, 0xFFFFFF, 600); icon(IDown, r.right - 20, y + 6, 14, Soft);
    hit(r, [k]{ menu.clear(); for (auto& g : kTrGroups) { sep(); for (int t : g.kinds) item(E->p.parts[k].enter == t ? ICheck : IWand, kEnterShown[t], g.name, [k, t]{ setTransition(k, t); }); } sep(); item(IClose, L"Remove transition", L"", [k]{ setTransition(k, cut::Cut); }); menuAt = mouse; }); } y += 34;
  if (cut::twoPictures(e)) { insRow(L"Duration", x, y, w, [k]{ return k < int(E->p.parts.size()) ? float(E->p.tlen(k)) : 0.f; }, [k](float v) { if (k < int(E->p.parts.size())) E->p.parts[k].tlen = std::clamp(v, .05f, 4.f); }, .05f, 3, .005f, [](float v) { wchar_t b[32]; swprintf(b, 32, L"%.2fs  %df", v, int(std::lround(v * 60))); return std::wstring(b); }, e == cut::Whip ? .3f : .6f); y += 34;
    { static const wchar_t* kE[] = {L"None", L"In", L"Out", L"In & Out"}; Raw keep; text(L"Ease", rc(x, y, w * .36f, 26), 11, Soft, 500); RF r = rc(x + w * .36f, y, w * .64f, 26); fill(r, in(r) ? 0x2C2C32 : 0x18181C, 1, 3); edge(r, 0xFFFFFF, .06f, 3, 1); text(kE[std::clamp(q.tease, 0, 3)], rc(r.left + 8, y, r.right - r.left - 30, 26), 11, 0xFFFFFF, 600); icon(IDown, r.right - 20, y + 6, 14, Soft);
      hit(r, [k]{ menu.clear(); const int cur = E->p.parts[k].tease; for (int i = 0; i < 4; i++) item(i == cur ? ICheck : ISliders, kE[i], L"", [k, i]{ if (k < int(E->p.parts.size())) { mark(); E->p.parts[k].tease = i; touch(); } }); menuAt = mouse; }); } y += 34;
    if (hasDirection(e)) { { Raw keep; text(e == cut::Clock ? L"Turn" : e == cut::BarnDoor ? L"Doors" : L"Direction", rc(x, y, w * .36f, 26), 11, Soft, 500); } std::vector<std::wstring> o = e == cut::Clock ? std::vector<std::wstring>{L"Clockwise", L"Anti"} : e == cut::BarnDoor ? std::vector<std::wstring>{L"Sideways", L"Sideways", L"Up & down", L"Up & down"} : std::vector<std::wstring>{L"Left", L"Right", L"Up", L"Down"}; if (e == cut::BarnDoor) o = {L"Sideways", L"Up & down"};
      const int cur = e == cut::BarnDoor ? (q.tdir >= 2 ? 1 : 0) : std::min(q.tdir, int(o.size()) - 1); seg(x + w * .36f, y, w * .64f, o, cur, 4910, [k, e](int i) { if (k < int(E->p.parts.size())) { mark(); E->p.parts[k].tdir = e == cut::BarnDoor ? i * 2 : i; touch(); } }); y += 40; }
    if (hasSoftness(e)) { insRow(L"Softness", x, y, w, [k]{ return k < int(E->p.parts.size()) ? E->p.parts[k].tsoft : 0.f; }, [k](float v) { if (k < int(E->p.parts.size())) E->p.parts[k].tsoft = v; }, 0, 1, .003f, fmt(L"%.0f", 100), .15f); y += 34; }
    if (e == cut::DipColor) { { Raw keep; text(L"Color", rc(x, y, w * .36f, 22), 11, Soft, 500); } swatchRow(x + w * .36f, y + 1, w * .64f, q.tcol, [k](int c) { if (k < int(E->p.parts.size())) E->p.parts[k].tcol = c; }); y += 32; } }
  else { Raw keep; text(L"This one happens on the cut itself, so it has no length to set.", rc(x, y, w, 20), 11, Mute, 500); y += 28; }
  y += 6; { const float bw = (w - 8) / 2; flipBtn(L"Play it", x, y, bw, false, [k]{ E->undo.pop_back(); E->reel->seek(std::max(0., E->p.start(k) - std::max(.6, E->p.tlen(k)))); E->reel->play(true); }); flipBtn(L"Use on every cut", x + bw + 8, y, bw, false, [k]{ if (k >= int(E->p.parts.size())) return; const auto t = E->p.parts[k]; for (size_t i = 1; i < E->p.parts.size(); i++) { auto& o = E->p.parts[i]; o.enter = t.enter; o.tlen = t.tlen; o.tease = t.tease; o.tdir = t.tdir; o.tcol = t.tcol; o.tsoft = t.tsoft; } say(L"Every cut now uses this transition."); }); } y += 34;
  return y; }
