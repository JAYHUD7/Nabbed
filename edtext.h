// Text in the Inspector, Resolve style: in, out and loop animations with their own length and ease, then outline, shadow, background, spacing, angle and opacity.
#pragma once

static const wchar_t* const kTxNames[cut::kTxAnims] = {L"None", L"Fade", L"Pop", L"Zoom In", L"Zoom Out", L"Slide Up", L"Slide Down", L"Slide Left", L"Slide Right", L"Typewriter", L"Wipe", L"Spin", L"Drop", L"Flip", L"Stretch", L"Glitch", L"Elastic", L"Blur"};
static const wchar_t* const kLoopNames[cut::kLoops] = {L"None", L"Pulse", L"Float", L"Wiggle", L"Shake", L"Flicker", L"Spin", L"Bounce", L"Breathe", L"Swing"};
static const wchar_t* const kEaseNames[4] = {L"Linear", L"Ease In", L"Ease Out", L"Ease In & Out"};
static cut::Words* curWords(int k) { return k >= 0 && k < int(E->p.words.size()) ? &E->p.words[k] : nullptr; }
static void previewWords(int k, bool tail) { auto* w = curWords(k); if (!w || w->all) return; E->reel->seek(tail ? std::max(w->from, w->to - w->outD - .4) : w->from); E->reel->play(true); }
static void adopt(cut::Words& w) { if (w.inA >= 0) return; if (w.all) { w.inA = w.outA = cut::TxNone; return; } w.inA = w.anim == cut::Type ? cut::TxType : w.anim == cut::Rise ? cut::TxSlideUp : w.anim == cut::Slam ? cut::TxZoomOut : w.anim == cut::SlideIn ? cut::TxSlideRight : w.anim == cut::FadeIn ? cut::TxFade : w.anim == cut::Still ? cut::TxNone : cut::TxPop; w.outA = w.anim == cut::FadeIn ? cut::TxFade : cut::TxNone; w.inD = w.inA == cut::TxType ? std::max(.3f, std::min(3.f, w.s.size() / 22.f)) : .4f; }   // the older one-word animations become the new ones the first time they are tuned
static Getf wget(int k, float cut::Words::* m) { return [k, m]{ auto* w = curWords(k); return w ? w->*m : 0.f; }; }
static Setf wset(int k, float cut::Words::* m) { return [k, m](float v) { if (auto* w = curWords(k)) { adopt(*w); w->*m = v; touch(); } }; }
static void wrow(const wchar_t* label, float x, float& y, float w, int k, float cut::Words::* m, float lo, float hi, float perPx, Showf show, float neutral) { insRow(label, x, y, w, wget(k, m), wset(k, m), lo, hi, perPx, show, neutral); y += 30; }
static void colorRow(const wchar_t* label, float x, float& y, float w, int k, int cut::Words::* m) { auto* t = curWords(k); if (!t) return; { Raw keep; text(label, rc(x, y, w * .36f, 22), 11, Soft, 500); } swatchRow(x + w * .36f, y + 1, w * .64f, t->*m, [k, m](int c) { if (auto* w = curWords(k)) { mark(); adopt(*w); w->*m = c; touch(); } }); y += 30; }

static void animBlock(const wchar_t* head, float x, float& y, float w, int k, bool out) {
  auto* t = curWords(k); if (!t) return; const int cur = out ? t->outA : std::max(0, t->inA);
  ddRow(head, kTxNames[cur], x, y, w, [k, out]{ for (int i = 0; i < cut::kTxAnims; i++) { if (i == 1 || i == 9 || i == 11 || i == 15) sep(); auto* t = curWords(k); const bool on = t && (out ? t->outA : std::max(0, t->inA)) == i; item(on ? ICheck : IWand, kTxNames[i], L"", [k, out, i]{ if (auto* w = curWords(k)) { mark(); adopt(*w); (out ? w->outA : w->inA) = i; touch(); previewWords(k, out); } }); } });
  if (!cur) return; wrow(L"Duration", x, y, w, k, out ? &cut::Words::outD : &cut::Words::inD, .05f, 5, .01f, fmt(L"%.2f s"), out ? .3f : .4f);
  if (cur != cut::TxPop && cur != cut::TxDrop && cur != cut::TxElastic) ddRow(L"Ease", kEaseNames[std::clamp(out ? t->outE : t->inE, 0, 3)], x, y, w, [k, out]{ for (int i = 0; i < 4; i++) { auto* t = curWords(k); const bool on = t && (out ? t->outE : t->inE) == i; item(on ? ICheck : IWand, kEaseNames[i], L"", [k, out, i]{ if (auto* w = curWords(k)) { mark(); adopt(*w); (out ? w->outE : w->inE) = i; touch(); previewWords(k, out); } }); } }); }

static void textMore(float x, float y, float w, int k) {
  auto* t = curWords(k); if (!t) return; adopt(*t); y += 8;
  insHead(L"Animation", x, y, w, t->inA > 0 || t->outA > 0 || t->loopA > 0, [k]{ if (auto* w = curWords(k)) { w->inA = cut::TxNone; w->outA = cut::TxNone; w->loopA = cut::LpNone; } });
  if (t->all) { Raw keep; wrap(L"In and out play at the start and end of the video. Pick Part of it above to time them.", rc(x, y, w, 34), 11, Mute, 500); y += 38; }
  animBlock(L"In", x, y, w, k, false); animBlock(L"Out", x, y, w, k, true);
  ddRow(L"Loop", kLoopNames[std::clamp(t->loopA, 0, cut::kLoops - 1)], x, y, w, [k]{ for (int i = 0; i < cut::kLoops; i++) { auto* t = curWords(k); item(t && t->loopA == i ? ICheck : IWand, kLoopNames[i], L"", [k, i]{ if (auto* w = curWords(k)) { mark(); adopt(*w); w->loopA = i; touch(); previewWords(k, false); } }); } });
  if (t->loopA) { wrow(L"Speed", x, y, w, k, &cut::Words::loopSpd, .1f, 5, .01f, fmt(L"%.2fx"), 1); wrow(L"Amount", x, y, w, k, &cut::Words::loopAmt, 0, 1, .005f, fmt(L"%.0f%%", 100), .5f); }
  { RF b = rc(x, y + 2, w, 28); fill(b, in(b) ? 0x34343A : 0x26262C, 1, 4); icon(IRight, x + 10, y + 9, 13, Soft); { Raw keep; text(L"Play it", rc(x + 30, y + 2, w - 40, 28), 11, 0xE8E8EE, 600); } hit(b, [k]{ previewWords(k, false); }); y += 40; }
  insHead(L"Style", x, y, w, t->ol > 0 || t->sh > 0 || t->box > 0 || t->spacing != 0 || t->rot != 0 || t->opac < 1, [k]{ if (auto* w = curWords(k)) { w->ol = w->sh = w->box = w->spacing = w->rot = 0; w->opac = 1; } });
  wrow(L"Opacity", x, y, w, k, &cut::Words::opac, 0, 1, .005f, fmt(L"%.0f%%", 100), 1);
  wrow(L"Rotation", x, y, w, k, &cut::Words::rot, -180, 180, .5f, fmt(L"%.1f\u00B0"), 0);
  wrow(L"Tracking", x, y, w, k, &cut::Words::spacing, -.2f, 1, .002f, fmt(L"%.0f", 100), 0);
  wrow(L"Outline", x, y, w, k, &cut::Words::ol, 0, 1, .005f, fmt(L"%.0f%%", 100), 0); if (t->ol > 0) colorRow(L"Outline color", x, y, w, k, &cut::Words::olCol);
  wrow(L"Shadow", x, y, w, k, &cut::Words::sh, 0, 1, .005f, fmt(L"%.0f%%", 100), 0); if (t->sh > 0) { wrow(L"Distance", x, y, w, k, &cut::Words::shDist, 0, 1, .005f, fmt(L"%.0f%%", 100), .5f); wrow(L"Angle", x, y, w, k, &cut::Words::shAng, 0, 360, .5f, fmt(L"%.0f\u00B0"), 135); colorRow(L"Shadow color", x, y, w, k, &cut::Words::shCol); }
  wrow(L"Background", x, y, w, k, &cut::Words::box, 0, 1, .005f, fmt(L"%.0f%%", 100), 0); if (t->box > 0) { wrow(L"Padding", x, y, w, k, &cut::Words::boxPad, 0, 1, .005f, fmt(L"%.0f%%", 100), .35f); wrow(L"Corners", x, y, w, k, &cut::Words::boxRad, 0, 1, .005f, fmt(L"%.0f%%", 100), .3f); colorRow(L"Box color", x, y, w, k, &cut::Words::boxCol); }
  fill(rc(x, y + 8, 1, 1), 0, 0); hit(rc(x, y + 6, 1, 6), []{}); }
