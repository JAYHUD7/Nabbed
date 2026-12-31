// The Edit page's keyboard, the way the big editors do it: shuttle, edit points, in and out on the timeline, nudging.
#pragma once

static constexpr double kFrame = 1 / 60.;
static double snapFrame(double t) { return std::floor(t * 60 + .5) / 60; }

// J K L. Each extra press of L or J doubles the speed; K stops. Hold K and tap J or L to step one frame.
static void shuttle(double want) { E->reel->play(false); E->shut = want; if (want == 1) { E->shut = 0; E->reel->play(true); } poke(); }
static void shuttleTick() {                                   // runs every frame while shuttling: moves the playhead itself
  static LARGE_INTEGER last{}; LARGE_INTEGER now, hz; QueryPerformanceCounter(&now); QueryPerformanceFrequency(&hz); const double dt = last.QuadPart ? std::min(.1, double(now.QuadPart - last.QuadPart) / hz.QuadPart) : 0; last = now;
  if (E->shut == 0) return; if (E->reel->playing()) { E->shut = 0; return; } const double T = E->reel->pos() + E->shut * dt, total = E->p.total(); E->reel->seek(std::clamp(T, 0., total)); if (T <= 0 || T >= total) E->shut = 0; poke(); }
static void keyJ() { if (GetKeyState('K') < 0) { E->reel->play(false); E->shut = 0; E->reel->seek(std::max(0., E->reel->pos() - kFrame)); return; } const double s = E->reel->playing() ? 1 : E->shut; shuttle(s < 0 ? std::max(-32., s * 2) : -1); }
static void keyL() { if (GetKeyState('K') < 0) { E->reel->play(false); E->shut = 0; E->reel->seek(std::min(E->p.total(), E->reel->pos() + kFrame)); return; } const double s = E->reel->playing() ? 1 : E->shut; shuttle(s >= 1 ? std::min(32., s * 2) : 1); }

// every place the playhead can stop: cuts on every track, clip ends, the start and the end
static std::vector<double> editStops() { std::vector<double> v = {0, E->p.total()}; for (size_t i = 1; i < E->p.parts.size(); i++) v.push_back(E->p.start(int(i))); for (auto& L : E->p.layers) { v.push_back(L.at); v.push_back(L.at + L.len()); } for (auto& u : E->p.sounds) { v.push_back(u.at); v.push_back(u.end()); } std::sort(v.begin(), v.end()); return v; }
static void jump(const std::vector<double>& stops, bool back) { const double T = E->reel->pos(); double to = T; if (back) { for (double q : stops) if (q < T - .008) to = q; } else for (double q : stops) if (q > T + .008) { to = q; break; } E->reel->play(false); E->shut = 0; E->reel->seek(to); }

// in and out on the timeline
static bool hasRange() { return E->tin >= 0 && E->tout > E->tin + .01; }
static void rangeOrClip(double& a, double& b) { const double total = E->p.total(); a = E->tin >= 0 ? E->tin : 0; b = E->tout >= 0 ? E->tout : total; }
static void markClip() { if (E->p.parts.empty()) return; const int i = here(); E->tin = E->p.start(i); E->tout = E->tin + E->p.parts[i].len(); poke(); }
static void shiftAfter(double at, double by) {               // other tracks follow a ripple
  for (auto& L : E->p.layers) if (L.at >= at - 1e-4) L.at = std::max(0., L.at + by); for (auto& u : E->p.sounds) if (u.at >= at - 1e-4) u.at = std::max(0., u.at + by); { std::map<long long, std::pair<int, std::wstring>> mi; for (auto& m : E->p.marks) { auto it = E->p.markInfo.find(std::llround(m * 1000)); if (m >= at - 1e-4) m = std::max(0., m + by); if (it != E->p.markInfo.end()) mi[std::llround(m * 1000)] = it->second; } if (E->typeTarget == &E->markBuf) E->typeTarget = nullptr; E->p.markInfo = mi; } }
static void cutRange(bool ripple) {                          // Backspace leaves a gap, Delete closes it up
  double a, b; rangeOrClip(a, b); b = std::min(b, E->p.total()); if (b - a < .02) return; mark(); const cut::Project old = E->p; const int i0 = cutExact(a), i1 = b < E->p.total() - 1e-3 ? cutExact(b) : int(E->p.parts.size()); E->p.parts.erase(E->p.parts.begin() + i0, E->p.parts.begin() + std::max(i0, i1)); if (!ripple) E->p.parts.insert(E->p.parts.begin() + i0, gapOf(b - a)); trimGaps();
  if (!E->p.parts.empty()) E->p.parts[0].enter = cut::Cut; E->p.follow(old); if (ripple) shiftAfter(b, -(b - a)); E->tin = E->tout = -1; touch(); E->reel->seek(std::min(a, std::max(0., E->p.total() - .02))); }

// trim the clip under the playhead to the playhead. Ctrl+Shift ripples, plain Shift leaves a gap
static void trimTo(bool end, bool ripple) { if (E->p.parts.empty()) return; if (ripple) { trimHere(end); return; } const double T = E->reel->pos(); const int i = here(); if (E->p.parts[i].gap) return; const double s = E->p.start(i), e = s + E->p.parts[i].len(); if (T - s < .05 || e - T < .05) return; mark(); const cut::Project old = E->p; const int c = cutExact(T); const int lose = end ? c : c - 1; E->p.parts[lose] = gapOf(E->p.parts[lose].len()); trimGaps(); E->p.follow(old); touch(); }

// edit points: V picks the cut nearest the playhead, U cycles between both sides, the outgoing end and the incoming start
static void pickEdit() { if (E->p.parts.size() < 2) { E->editSel = -1; return; } const double T = E->reel->pos(); int best = 1; for (size_t i = 1; i < E->p.parts.size(); i++) if (std::fabs(E->p.start(int(i)) - T) < std::fabs(E->p.start(best) - T)) best = int(i); E->editSel = best; E->editSide = 0; E->reel->play(false); E->reel->seek(E->p.start(best)); poke(); }
static void moveEdit(double d) {                             // , and . with an edit point picked
  const int n = E->editSel; if (n <= 0 || n >= int(E->p.parts.size())) { E->editSel = -1; return; } mark(); E->base = E->p; const cut::Project old = E->p;
  if (E->editSide == 0) rollEdit(n, true, d); else if (E->editSide == 1) { auto& q = E->p.parts[n - 1]; const auto& q0 = E->base.parts[n - 1]; grow(q, q0, std::clamp(d, -(q0.len() - .1), room(q0, true)), true); } else { auto& q = E->p.parts[n]; const auto& q0 = E->base.parts[n]; grow(q, q0, -std::clamp(d, -room(q0, false), q0.len() - .1), false); }
  E->p.follow(old); if (E->editSide) shiftAfter(old.start(n) + (E->editSide == 1 ? 0 : .001), E->p.total() - old.total()); touch(); E->reel->seek(E->p.start(n)); }
static void nudge(double d) {                                // , and . move the picked clip along by a frame
  if (E->editSel > 0) { moveEdit(d); return; } if (E->tab == 7 && E->lay >= 0 && E->lay < int(E->p.layers.size())) { mark(); auto& L = E->p.layers[E->lay]; L.at = std::max(0., L.at + d); touch(); return; } if (E->tab == 8 && E->tr >= 0 && E->tr < int(E->p.sounds.size())) { mark(); auto& u = E->p.sounds[E->tr]; u.at = std::max(0., u.at + d); touch(); return; }
  if (E->p.parts.empty()) return; const int n = here(); const double T = E->reel->pos(); if (n == 0 && d < 0) return; if (n == 0 || n + 1 >= int(E->p.parts.size())) { if (E->p.parts[n].gap) return; mark(); const cut::Project old = E->p; if (d > 0) E->p.parts.insert(E->p.parts.begin() + n, gapOf(d)); else { auto& g = E->p.parts[n - 1]; if (!g.gap || g.len() < -d + .01) { E->p = old; E->undo.pop_back(); return; } g.to += d; } E->p.follow(old); touch(); E->reel->seek(std::max(0., T + d)); return; }
  mark(); E->base = E->p; const cut::Project old = E->p; slideEdit(n, d); E->p.follow(old); touch(); E->reel->seek(std::max(0., T + d)); }
static void swapClip(bool right) { const int n = here(), m = n + (right ? 1 : -1); if (m < 0 || m >= int(E->p.parts.size())) return; mark(); const cut::Project old = E->p; std::swap(E->p.parts[n], E->p.parts[m]); for (int k : {n, m}) if (k == 0) E->p.parts[k].enter = cut::Cut; E->p.follow(old); touch(); E->reel->seek(E->p.start(m) + .01); }

// Shift+F11: the source's in to out squeezed or stretched into the timeline's in to out
static void fitToFill() { if (!srcV.c) { say(L"Open a clip in the Source viewer first."); return; } if (!hasRange()) { say(L"Mark an in and an out on the timeline first (I and O)."); return; } CP c = srcV.c; if (!playable(c)) return; mark(); const int s = fileOf(c); if (s < 0) { E->undo.pop_back(); return; } const cut::Project old = E->p; cut::Part q = partFrom(s, srcIn, srcOut); q.speed = std::clamp((q.to - q.from) / (E->tout - E->tin), .1, 16.); overwritePart(q, E->tin); E->p.follow(old); touch(); E->reel->seek(E->tin); }

// Alt+V: the copied clip's look, sound and speed onto the clip under the playhead
static void pasteAttributes() { if (clipboard.empty() || E->p.parts.empty()) { say(L"Copy a clip first (Ctrl+C)."); return; } const int n = here(); if (E->p.parts[n].gap) return; mark(); const auto& c = clipboard[0]; auto& q = E->p.parts[n]; q.color = c.color; q.nodes = c.nodes; q.vol = c.vol; q.effect = c.effect; q.tint = c.tint; touch(); say(L"Pasted the colour, volume and effect."); }

static bool fusionKey(UINT k, bool ctl, bool shf);
static bool resolveKey(UINT k, bool ctl, bool shf, bool alt) { if (fusionKey(k, ctl, shf)) return true;   // true when the key was one of these
  const double T = E->reel->pos();
  if (E->tab == 4 && ctl && !alt && (k == 'C' || k == 'V')) { const int h = here(); if (!gradable(h)) return true; if (k == 'C') { copiedC = E->p.parts[h].color; copiedN = E->p.parts[h].nodes; copied = true; say(L"Grade copied. Ctrl+V pastes it on another clip"); } else if (copied) { mark(); E->p.parts[h].color = copiedC; E->p.parts[h].nodes = copiedN; colNode = 0; touch(); say(L"Grade pasted"); } return true; }   // the Color page copies grades, not clips
  if (k == 'J' && !ctl) { keyJ(); return true; } if (k == 'L' && !ctl) { keyL(); return true; } if (k == 'K' && !ctl) { E->shut = 0; E->reel->play(false); return true; }
  if (k == VK_SPACE) { if (E->shut) { E->shut = 0; return true; } return false; }
  if (k == VK_UP || k == VK_DOWN) { if (shf) { auto m = E->p.marks; std::sort(m.begin(), m.end()); jump(m, k == VK_UP); } else jump(editStops(), k == VK_UP); return true; }
  if (k == VK_LEFT || k == VK_RIGHT) { E->shut = 0; return false; }
  if (k == 'I' || k == 'O') { if (E->srcFocus && srcV.p) return false; double& v = k == 'I' ? E->tin : E->tout; if (alt) v = -1; else if (shf) { if (v >= 0) { E->reel->play(false); E->reel->seek(v); } } else { v = snapFrame(T); if (E->tin >= 0 && E->tout >= 0 && E->tout <= E->tin) (k == 'I' ? E->tout : E->tin) = -1; } return true; }
  if (k == 'X' && alt) { if (E->srcFocus) srcIn = srcOut = -1; else E->tin = E->tout = -1; return true; } if (k == 'X' && !ctl) { markClip(); return true; }
  if (k == 'Q' && !ctl) { E->srcFocus = !E->srcFocus; if (cfg.edOne) E->showSrc = E->srcFocus; return true; }
  if (k == 'V' && !ctl && !alt) { pickEdit(); return true; } if (k == 'U' && !ctl) { if (E->editSel > 0) E->editSide = (E->editSide + 1) % 3; else pickEdit(); return true; }
  if (k == 'V' && alt) { pasteAttributes(); return true; }
  if (k == VK_OEM_COMMA || k == VK_OEM_PERIOD) { const double d = (k == VK_OEM_COMMA ? -1 : 1) * kFrame * (shf ? 5 : 1); if (ctl && shf) swapClip(k == VK_OEM_PERIOD); else nudge(d); return true; }
  if (k == VK_OEM_4 || k == VK_OEM_6) { if (shf) trimTo(k == VK_OEM_6, ctl); return shf; }
  if (k == VK_F11 && shf) { fitToFill(); return true; }
  if ((k == VK_BACK || k == VK_DELETE) && !ctl && hasRange() && !E->typing) { cutRange(k == VK_DELETE); return true; }
  if ((k == VK_BACK || k == VK_DELETE) && !ctl && deleteSel(k == VK_DELETE)) return true;
  if (ctl && k == 'A') { std::vector<int> s; if (!shf) for (size_t i = 0; i < E->p.parts.size(); i++) if (!E->p.parts[i].gap) s.push_back(int(i)); selectOnly(s); return true; }
  if (k == 'Y' && !ctl) { std::vector<int> s; for (size_t i = 0; i < E->p.parts.size(); i++) if (!E->p.parts[i].gap && E->p.start(int(i)) + E->p.parts[i].len() > T + 1e-3) s.push_back(int(i)); selectOnly(s); return true; }
  if (ctl && k == 'C') { validSel(); if (E->sel.size() > 1) { clipboard.clear(); for (int i : E->sel) if (i < int(E->p.parts.size()) && !E->p.parts[i].gap) clipboard.push_back(E->p.parts[i]); say(L"Copied the clips."); return true; } }
  if (k == VK_ESCAPE && (E->editSel > 0 || E->shut || !E->sel.empty())) { E->editSel = -1; E->shut = 0; E->sel.clear(); return true; }
  return false; }
