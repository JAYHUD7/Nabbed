// The effects library (hover to preview, click to add) and each clip's effect stack in the Inspector.
#pragma once

static const int kSwatches[] = {0xFFFFFF, 0xFFD27A, 0xFF8A3D, 0xFF4D5E, 0xE76BFF, 0x8A7BFF, 0x4FA8FF, 0x4FE3D8, 0x5CF28A, 0xC8FF4F, 0x000000};
static const wchar_t* const kFxGroups[] = {L"Blur", L"Light", L"Color", L"Stylize", L"Retro", L"Warp", L"Motion", L"Transform"};

static void addFx(int kind) { cut::Part* q = insPart(); if (!q) { say(L"Put the playhead on a clip, or click one, to add an effect to it."); return; } if (q->fx.size() >= 32) return; mark(); cut::Fx f; f.kind = kind; const auto& k = fxlib::kKinds[kind]; f.a = k.da; f.b = k.db; f.c = k.dc; f.col = kind == cut::FxVignette ? 0x000000 : kind == cut::FxDuo ? 0x4FA8FF : kind == cut::FxGlow ? 0xFFD27A : 0xFFFFFF; q->fx.push_back(f); E->fxOpen = int(q->fx.size()) - 1; touch(); say(std::wstring(k.name) + L" added. Tune it in the Inspector."); }

static void fxLibrary(float x, float y, float w) {           // grouped like the big editors' effects library
  E->hoverFx = -1; { Raw keep; text(L"Hover to preview on the clip. Click to add it.", rc(x, y, w, 18), 11, Mute, 500); } y += 28;
  for (const wchar_t* g : kFxGroups) { { Raw keep; text(g, rc(x, y, w, 20), 11, Soft, 700); } y += 24;
    for (int k = 0; k < cut::kFxKinds; k++) { if (wcscmp(fxlib::kKinds[k].group, g)) continue; RF r = rc(x, y, w, 30); const bool o = in(r); fill(r, o ? 0x2E2E34 : 0x1D1D22, 1, 4); if (o) { edge(r, Accent, .6f, 4, 1); E->hoverFx = k; poke(); }
      fill(rc(x + 8, y + 7, 16, 16), 0x3A3A42, 1, 3); icon(IWand, x + 9, y + 8, 14, o ? Accent : Soft); { Raw keep; text(fxlib::kKinds[k].name, rc(x + 34, y, w - 70, 30), 12, 0xE8E8EE, 500); }
      { RF a = rc(x + w - 30, y + 4, 24, 22); if (o) { fill(a, in(a) ? Accent : 0x45454C, 1, 4); icon(IPlus, x + w - 25, y + 7, 14, 0xFFFFFF); } }
      const int kind = k; hit(r, [kind]{ addFx(kind); }); y += 34; } y += 8; } }

static void swatchRow(float x, float y, float w, int cur, std::function<void(int)> pick) { const float s = std::min(20.f, (w - 10 * 4) / 11); for (int i = 0; i < 11; i++) { RF r = rc(x + i * (s + 4), y, s, s); fill(r, kSwatches[i], 1, s / 2); if (kSwatches[i] == cur) edge(rc(r.left - 2, r.top - 2, s + 4, s + 4), Accent, 1, s / 2 + 2, 2); else edge(r, 0xFFFFFF, .15f, s / 2, 1); const int c = kSwatches[i]; hit(r, [pick, c]{ mark(); pick(c); touch(); }); } }

static float clipEffects(float x, float y, float w) {
  cut::Part* q = insPart(); if (!q) return y; const int n = int(q->fx.size());
  insHead(L"Effects", x, y, w, n > 0, []{ if (auto* q = insPart()) q->fx.clear(); });
  if (!n) { Raw keep; text(L"No effects on this clip. Open Effects (top left) and click one.", rc(x, y, w, 20), 11, Mute, 500); y += 28; }
  for (int i = 0; i < n; i++) { auto& f = q->fx[i]; const auto& k = fxlib::kKinds[std::clamp(f.kind, 0, cut::kFxKinds - 1)]; const bool open = E->fxOpen == i;
    RF hd = rc(x, y, w, 28); fill(hd, 0x26262C, 1, 4);
    { RF t = rc(x + 6, y + 6, 16, 16); fill(t, f.on ? Accent : 0x3A3A42, 1, 8); if (f.on) fill(rc(x + 10, y + 10, 8, 8), 0xFFFFFF, 1, 4); hit(t, [i]{ if (auto* q = insPart()) if (i < int(q->fx.size())) { mark(); q->fx[i].on = !q->fx[i].on; touch(); } }); hint(t, L"Switch this effect on or off"); }
    { Raw keep; text(k.name, rc(x + 30, y, w - 120, 28), 12, f.on ? 0xF2F2F6 : Mute, 600); }
    float bx = x + w - 24; auto mini = [&](int ic, const wchar_t* tip, std::function<void()> fn) { RF r = rc(bx, y + 4, 20, 20); if (in(r)) fill(r, 0x3A3A40, 1, 3); icon(ic, bx + 3, y + 7, 14, in(r) ? 0xFFFFFF : Soft); hit(r, fn); hint(r, tip); bx -= 22; };
    mini(ITrash, L"Remove", [i]{ if (auto* q = insPart()) if (i < int(q->fx.size())) { mark(); q->fx.erase(q->fx.begin() + i); E->fxOpen = -1; touch(); } });
    if (i + 1 < n) mini(IDown, L"Move down", [i]{ if (auto* q = insPart()) if (i + 1 < int(q->fx.size())) { mark(); std::swap(q->fx[i], q->fx[i + 1]); E->fxOpen = i + 1; touch(); } });
    if (i > 0) mini(IUp, L"Move up", [i]{ if (auto* q = insPart()) if (i > 0 && i < int(q->fx.size())) { mark(); std::swap(q->fx[i], q->fx[i - 1]); E->fxOpen = i - 1; touch(); } });
    hit(rc(x + 26, y, bx - x - 20, 28), [i]{ E->fxOpen = E->fxOpen == i ? -1 : i; }); y += 32;
    if (!open) continue;
    auto row = [&](const wchar_t* name, int which, float def) { if (!*name) return; insRow(name, x + 8, y, w - 8, [i, which]{ auto* q = insPart(); if (!q || i >= int(q->fx.size())) return 0.f; auto& f = q->fx[i]; return which == 0 ? f.a : which == 1 ? f.b : f.c; }, [i, which](float v) { auto* q = insPart(); if (!q || i >= int(q->fx.size())) return; auto& f = q->fx[i]; (which == 0 ? f.a : which == 1 ? f.b : f.c) = v; }, 0, 1, .003f, fmt(L"%.0f", 100), def); y += 30; };
    row(k.a, 0, k.da); row(k.b, 1, k.db); row(k.c, 2, k.dc);
    if (f.kind == cut::FxMirror) { static const wchar_t* const m[] = {L"Left to right", L"Right to left", L"Top to bottom", L"Four ways"}; { Raw keep; text(m[std::clamp(int(f.a * 3.99f), 0, 3)], rc(x + 8, y - 4, w, 18), 10, Mute, 500); } y += 18; }
    if (k.color) { { Raw keep; text(L"Color", rc(x + 8, y, w * .36f, 22), 11, Soft, 500); } swatchRow(x + w * .36f, y + 1, w * .64f, f.col, [i](int c) { if (auto* q = insPart()) if (i < int(q->fx.size())) q->fx[i].col = c; }); y += 30; }
    y += 6; }
  { RF r = rc(x, y, w, 30); fill(r, in(r) ? 0x2E2E34 : 0x1D1D22, 1, 4); edge(r, 0xFFFFFF, .08f, 4, 1); icon(IPlus, x + 10, y + 8, 14, Soft); { Raw keep; text(L"Add effect", rc(x + 30, y, w - 40, 30), 12, 0xE8E8EE, 600); }
    hit(r, []{ menu.clear(); for (const wchar_t* g : kFxGroups) { sep(); for (int k = 0; k < cut::kFxKinds; k++) if (!wcscmp(fxlib::kKinds[k].group, g)) { const int kind = k; item(IWand, fxlib::kKinds[k].name, g, [kind]{ addFx(kind); }); } } menuAt = mouse; }); y += 40; }
  return y; }
