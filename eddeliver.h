// The Deliver page, like Resolve's: render settings on the left, the render queue on the right, the timeline below.
#pragma once
#include <shobjidl.h>

struct RJob { std::wstring name, out, what; cut::Project p; std::atomic<int> pct{0}, state{0}; std::atomic<float> lufs{-99}; double secs = 0; };   // state: 0 waiting, 1 rendering, 2 done, 3 failed, 4 stopped
static std::vector<std::shared_ptr<RJob>> rq; static std::atomic<bool> rqRun{false}, rqStop{false};

struct RPreset { const wchar_t* name; int ic; int shape, w, h, codec; float fps; };
static const RPreset kRPresets[] = {{L"Custom", ISliders, -1, 0, 0, 0, 0}, {L"YouTube", IVideo, cut::Original, 1920, 1080, 0, 60}, {L"YouTube 4K", IVideo, cut::Original, 3840, 2160, 1, 60}, {L"TikTok", IPhone, cut::Vertical, 1080, 1920, 0, 60}, {L"Square", ICrop, cut::Square, 1080, 1080, 0, 60}, {L"H.265 Master", IFilm, cut::Original, 0, 0, 1, 0}};
struct RSize { const wchar_t* name; int w, h; };
static const RSize kRSizes[] = {{L"Timeline (automatic)", 0, 0}, {L"3840 x 2160 Ultra HD", 3840, 2160}, {L"2560 x 1440 QHD", 2560, 1440}, {L"1920 x 1080 HD", 1920, 1080}, {L"1280 x 720 HD", 1280, 720}, {L"1080 x 1920 Vertical", 1080, 1920}, {L"1080 x 1080 Square", 1080, 1080}, {L"720 x 1280 Vertical", 720, 1280}};
static const float kRFps[] = {0, 23.976f, 24, 25, 29.97f, 30, 50, 59.94f, 60, 120};
static const wchar_t* kRCodecs[] = {L"H.264", L"H.265", L"AV1"};
static const int kRAudio[] = {96, 128, 160, 192};

static std::wstring outDir() { if (!E->outDir.empty()) return E->outDir; std::wstring d = E->c->path; const size_t s = d.find_last_of(L"\\/"); return s == std::wstring::npos ? clipsDir() : d.substr(0, s); }
static std::wstring outName() { if (!E->outName.empty()) return E->outName; std::wstring n = !E->title.empty() ? E->title : E->c->game + (E->p.shape == cut::Vertical ? L" short" : L" edit"); for (auto& ch : n) if (wcschr(L"\\/:*?\"<>|", ch)) ch = L'_'; return n; }
static std::wstring freePath(const std::wstring& dir, const std::wstring& name) { for (int n = 1; n < 1000; n++) { const std::wstring f = dir + L"\\" + name + (n > 1 ? L" " + std::to_wstring(n) : L"") + L".mp4"; bool queued = false; for (auto& j : rq) queued |= !lstrcmpiW(j->out.c_str(), f.c_str()) && j->state < 2; if (!queued && !PathFileExistsW(f.c_str())) return f; } return dir + L"\\" + name + L".mp4"; }
static void pickFolder() { Com<IFileOpenDialog> d; if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, __uuidof(IFileOpenDialog), (void**)&d))) return; DWORD o = 0; d->GetOptions(&o); d->SetOptions(o | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM); d->SetTitle(L"Render to"); if (FAILED(d->Show(wnd))) return; Com<IShellItem> it; if (FAILED(d->GetResult(&it))) return; PWSTR p = nullptr; if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &p))) { E->outDir = p; CoTaskMemFree(p); } }
static std::wstring sizeName(const cut::Project& p) { for (auto& s : kRSizes) if (s.w == p.rW && s.h == p.rH) return s.name; return std::to_wstring(p.rW) + L" x " + std::to_wstring(p.rH); }
static std::wstring fpsName(float f) { if (f <= 0) return L"Timeline (automatic)"; wchar_t b[16]; swprintf(b, 16, std::fabs(f - std::round(f)) < .001f ? L"%.0f" : L"%.3f", f); return b; }
static std::wstring summary(const cut::Project& p) { std::wstring s = kRCodecs[std::clamp(p.rCodec, 0, 2)]; s += L"  \x00B7  " + (p.rW ? std::to_wstring(p.rW) + L"x" + std::to_wstring(p.rH) : std::wstring(L"auto size")) + L"  \x00B7  " + (p.rFps > 0 ? fpsName(p.rFps) + L" fps" : std::wstring(L"auto fps")); return s; }

static void runQueue() {
  if (rqRun) return; bool any = false; for (auto& j : rq) any |= j->state == 0; if (!any) { say(L"Add a job to the render queue first."); return; } rqRun = true; rqStop = false; E->reel->play(false);
  std::thread([]{ CoInitializeEx(nullptr, COINIT_MULTITHREADED); MFStartup(MF_VERSION, MFSTARTUP_LITE); std::wstring last; std::atomic<bool> stop{false};
    for (;;) { std::shared_ptr<RJob> j; for (auto& x : rq) if (x->state == 0) { j = x; break; } if (!j || rqStop) break; j->state = 1; j->pct = 0; wchar_t t[MAX_PATH]; GetTempPathW(MAX_PATH, t); std::wstring tmp = std::wstring(t) + L"Nabbed"; CreateDirectoryW(tmp.c_str(), nullptr); tmp += L"\\render.mp4";
      std::thread watch([&]{ while (j->state == 1) { if (rqStop) stop = true; Sleep(50); } }); bool ok = media::build(j->p, tmp, &j->pct, &stop); if (ok && j->p.norm) j->lufs = media::loudOut.load(); ok = ok && !stop && MoveFileExW(tmp.c_str(), j->out.c_str(), MOVEFILE_COPY_ALLOWED | MOVEFILE_REPLACE_EXISTING); if (!ok) DeleteFileW(tmp.c_str()); j->state = ok ? 2 : stop ? 4 : 3; watch.join(); stop = false; if (ok) last = j->out; if (wnd) InvalidateRect(wnd, nullptr, FALSE); }
    rqRun = false; auto* f = new std::wstring(last); if (last.empty() || !wnd || !PostMessageW(wnd, WM_APP_THUMB, 3, (LPARAM)f)) delete f; MFShutdown(); CoUninitialize(); if (wnd) InvalidateRect(wnd, nullptr, FALSE); }).detach(); }

static void addJob() {
  if (E->p.parts.empty()) { say(L"The timeline is empty. Add a clip first."); return; } cut::Project p = E->p; if (p.rRange) { const double a = E->tin >= 0 ? E->tin : 0, b = E->tout >= 0 ? E->tout : p.total(); if (b - a < .1) { say(L"Mark an in and an out point first (I and O)."); return; } p = p.trimmed(a, b); }
  auto j = std::make_shared<RJob>(); j->p = p; j->secs = p.total(); j->out = freePath(outDir(), outName()); j->name = PathFindFileNameW(j->out.c_str()); j->what = summary(E->p) + (E->p.rRange ? L"  \x00B7  in/out" : L""); rq.push_back(j); writeText(editPath(E->slot), cut::pack(E->p)); say(L"Added to the render queue"); }

static void ddRow(const wchar_t* label, const std::wstring& value, float x, float& y, float w, std::function<void()> open) {   // a label and a dropdown, Resolve style
  { Raw keep; text(label, rc(x, y, w * .36f, 26), 11, Soft, 500); } RF r = rc(x + w * .36f, y, w * .64f, 26); fill(r, in(r) ? 0x2C2C32 : 0x18181C, 1, 3); edge(r, 0xFFFFFF, .06f, 3, 1); { Raw keep; text(value, rc(r.left + 8, y, r.right - r.left - 30, 26), 11, 0xFFFFFF, 600); } icon(IDown, r.right - 20, y + 6, 14, Soft); hit(r, [open]{ menu.clear(); open(); menuAt = {mouse.x, mouse.y + 6}; }); y += 32; }

static void renderRangeBar(float x, float y, float w);
static float renderSettings(float x, float y, float w) {
  auto& p = E->p; if (!E->typing) E->typeTarget = nullptr;
  { Raw keep; text(L"Render Settings", rc(x, y, w, 22), 13, 0xE8E8EE, 700); } y += 30;
  { const float bw = (w - 10) / 3; for (int i = 0; i < 6; i++) { const auto& q = kRPresets[i]; RF r = rc(x + (i % 3) * (bw + 5), y + (i / 3) * 62, bw, 56); const bool on = i == 0 ? E->rPreset <= 0 : E->rPreset == i; fill(r, on ? 0x3A2A26 : in(r) ? 0x2C2C32 : 0x1D1D22, 1, 5); edge(r, on ? Accent : 0xFFFFFF, on ? 1 : .06f, 5, 1); icon(q.ic, r.left + bw / 2 - 9, r.top + 9, 18, on ? 0xFFFFFF : Soft); { Raw keep; text(q.name, rc(r.left, r.top + 32, bw, 18), 10, on ? 0xFFFFFF : 0xB4B4BC, 600, 1); }
      hit(r, [i]{ E->rPreset = i; if (i == 0) return; const auto& q = kRPresets[i]; mark(); if (q.shape >= 0) E->p.shape = q.shape; E->p.rW = q.w; E->p.rH = q.h; E->p.rCodec = q.codec; E->p.rFps = q.fps; const std::wstring nm = q.name; for (int s = 0; s + 1 < cut::kNormCount; s++) if (nm.rfind(cut::kNorms[s].name, 0) == 0) { E->p.norm = true; E->p.normStd = s; E->p.normLufs = cut::kNorms[s].lufs; E->p.normPeak = cut::kNorms[s].peak; } touch(); }); } } y += 132;
  renderRangeBar(x, y, w); y += 40;
  insHead(L"File", x, y, w, false, []{});
  { Raw keep; text(L"Filename", rc(x, y, w * .36f, 26), 11, Soft, 500); RF f = rc(x + w * .36f, y, w * .64f, 26); const bool editing = E->typing && E->typeTarget == &E->outName; fill(f, 0x18181C, 1, 3); edge(f, editing ? Accent : 0xFFFFFF, editing ? 1 : .06f, 3, 1); text(outName() + (editing && (tick / 30) % 2 ? L"|" : L""), rc(f.left + 8, y, f.right - f.left - 14, 26), 11, 0xFFFFFF, 500);
    hit(f, []{ if (E->outName.empty()) E->outName = outName(); E->typeTarget = &E->outName; E->typing = true; }); } y += 32;
  { Raw keep; text(L"Location", rc(x, y, w * .36f, 26), 11, Soft, 500); RF f = rc(x + w * .36f, y, w * .64f - 74, 26); fill(f, 0x18181C, 1, 3); edge(f, 0xFFFFFF, .06f, 3, 1); text(outDir(), rc(f.left + 8, y, f.right - f.left - 14, 26), 10, 0xC8C8D0, 500); RF b = rc(f.right + 6, y, 68, 26); fill(b, in(b) ? 0x3A3A42 : 0x2C2C32, 1, 3); text(L"Browse", b, 11, 0xFFFFFF, 600, 1); hit(b, []{ pickFolder(); }); hint(f, outDir()); } y += 40;
  insHead(L"Video", x, y, w, false, []{});
  ddRow(L"Format", L"MP4", x, y, w, []{ item(ICheck, L"MP4", L"", []{}); });
  ddRow(L"Codec", kRCodecs[std::clamp(p.rCodec, 0, 2)], x, y, w, []{ for (int i = 0; i < 3; i++) item(E->p.rCodec == i ? ICheck : IFilm, kRCodecs[i], i == 0 ? L"plays everywhere" : i == 1 ? L"smaller files" : L"smallest, newer devices", [i]{ mark(); E->p.rCodec = i; E->rPreset = 0; touch(); }); });
  ddRow(L"Resolution", sizeName(p), x, y, w, []{ for (auto& s : kRSizes) { const int sw = s.w, sh = s.h; item(E->p.rW == sw && E->p.rH == sh ? ICheck : ICrop, s.name, L"", [sw, sh]{ mark(); E->p.rW = sw; E->p.rH = sh; E->rPreset = 0; touch(); }); } });
  ddRow(L"Frame Rate", fpsName(p.rFps), x, y, w, []{ for (float f : kRFps) item(std::fabs(E->p.rFps - f) < .001f ? ICheck : IVideo, fpsName(f), L"", [f]{ mark(); E->p.rFps = f; E->rPreset = 0; touch(); }); });
  { Raw keep; text(L"Quality", rc(x, y, w * .36f, 26), 11, Soft, 500); } seg(x + w * .36f, y, w * .64f, {L"Automatic", L"Restrict"}, p.rKbps > 0 ? 1 : 0, 5100, [](int i) { mark(); E->p.rKbps = i ? 40000 : 0; touch(); }); y += 38;
  if (p.rKbps > 0) { insRow(L"Kb/s", x, y, w, []{ return float(E->p.rKbps); }, [](float v) { E->p.rKbps = int(std::lround(v / 500) * 500); }, 2000, 200000, 150, fmt(L"%.0f"), 40000); y += 34; }
  insHead(L"Audio", x, y, w, false, []{});
  ddRow(L"Codec", L"AAC", x, y, w, []{ item(ICheck, L"AAC", L"", []{}); });
  ddRow(L"Bit Rate", std::to_wstring(p.rAudio) + L" Kb/s", x, y, w, []{ for (int k : kRAudio) item(E->p.rAudio == k ? ICheck : ISound, std::to_wstring(k) + L" Kb/s", L"", [k]{ mark(); E->p.rAudio = k; touch(); }); });
  toggle(L"Normalize Audio Levels", x, y, w, p.norm, 5140, []{ mark(); E->p.norm = !E->p.norm; touch(); }); y += 36;   // like Resolve: measured over the whole render, then set to the target with peaks held under the ceiling
  if (p.norm) { const int sd = std::clamp(p.normStd, 0, cut::kNormCount - 1); ddRow(L"Standard", cut::kNorms[sd].name, x, y, w, []{ for (int i = 0; i < cut::kNormCount; i++) { wchar_t d[40]; swprintf(d, 40, L"%.0f LUFS, %.0f dB peak", cut::kNorms[i].lufs, cut::kNorms[i].peak); item(E->p.normStd == i ? ICheck : ISound, cut::kNorms[i].name, i + 1 < cut::kNormCount ? d : L"your own numbers", [i]{ mark(); E->p.normStd = i; if (i + 1 < cut::kNormCount) { E->p.normLufs = cut::kNorms[i].lufs; E->p.normPeak = cut::kNorms[i].peak; } touch(); }); } });
    insRow(L"Target Level", x, y, w, []{ return E->p.normLufs; }, [](float v) { E->p.normLufs = std::round(v * 2) / 2; E->p.normStd = cut::kNormCount - 1; }, -40, -5, .05f, fmt(L"%.1f LUFS"), cut::kNorms[std::clamp(p.normStd, 0, cut::kNormCount - 1)].lufs); y += 34;
    insRow(L"Peak Ceiling", x, y, w, []{ return E->p.normPeak; }, [](float v) { E->p.normPeak = std::round(v * 10) / 10; E->p.normStd = cut::kNormCount - 1; }, -9, 0, .02f, fmt(L"%.1f dB"), cut::kNorms[std::clamp(p.normStd, 0, cut::kNormCount - 1)].peak); y += 34;
    { Raw keep; wrap(L"The whole mix is measured as the sites do (BS.1770), then raised or lowered to the target. A limiter keeps peaks under the ceiling.", rc(x, y, w, 30), 10, 0x8A8A94, 500); } y += 36; }
  y += 8; { RF b = rc(x, y, w, 36); fill(b, in(b) ? 0xF0684E : Accent, 1, 5); { Raw keep; text(L"Add to Render Queue", b, 12, 0xFFFFFF, 700, 1); } hit(b, []{ addJob(); }); } y += 48;
  return y; }

static float renderQueue(float x, float y, float w) {
  { Raw keep; text(L"Render Queue", rc(x, y, w, 22), 13, 0xE8E8EE, 700); } y += 32;
  if (rq.empty()) { Raw keep; wrap(L"No jobs yet. Pick your settings on the left, then Add to Render Queue.", rc(x, y, w, 40), 11, 0x8A8A94, 500); y += 50; }
  for (size_t i = 0; i < rq.size(); i++) { auto j = rq[i]; RF r = rc(x, y, w, 70); fill(r, 0x1D1D22, 1, 5); edge(r, 0xFFFFFF, .06f, 5, 1); { Raw keep; text(L"Job " + std::to_wstring(i + 1), rc(x + 10, y + 6, 60, 18), 10, 0x8A8A94, 600); text(j->name, rc(x + 10, y + 22, w - 50, 18), 12, 0xFFFFFF, 600); { std::wstring wt = j->what; if (j->state == 2 && j->lufs > -98) { wchar_t d[48]; swprintf(d, 48, L"  \x00B7  audio %.1f LUFS", double(j->lufs)); wt += d; } text(wt, rc(x + 10, y + 40, w - 20, 16), 10, 0x9A9AA2, 500); } }
    const int st = j->state; if (st == 1) { fill(rc(x + 10, y + 59, w - 20, 4), 0xFFFFFF, .1f, 2); fill(rc(x + 10, y + 59, (w - 20) * j->pct / 100.f, 4), Accent, 1, 2); poke(); }
    { Raw keep; const wchar_t* s = st == 0 ? L"Waiting" : st == 1 ? L"Rendering" : st == 2 ? L"Done" : st == 3 ? L"Failed" : L"Stopped"; text(st == 1 ? std::to_wstring(int(j->pct)) + L"%" : std::wstring(s), rc(x + w - 90, y + 6, 80, 18), 10, st == 2 ? 0x6BD68F : st == 3 ? 0xFF7B7F : 0xB4B4BC, 600, 2); }
    if (st != 1) { RF t = rc(x + w - 28, y + 24, 20, 20); if (in(t)) fill(t, 0x3A3A42, 1, 3); icon(ITrash, x + w - 25, y + 27, 14, Soft); hit(t, [i]{ if (i < rq.size() && rq[i]->state != 1) rq.erase(rq.begin() + i); }); hint(t, L"Remove this job"); }
    if (st == 2) { const std::wstring f = j->out; hit(rc(x, y, w - 32, 70), [f]{ std::wstring a = L"/select,\"" + f + L"\""; ShellExecuteW(nullptr, L"open", L"explorer.exe", a.c_str(), nullptr, SW_SHOWNORMAL); }); hint(rc(x, y, w - 32, 70), L"Show in folder"); }
    y += 78; }
  y += 4; { const float bw = (w - 8) / 2; RF a = rc(x, y, bw, 34), b = rc(x + bw + 8, y, bw, 34); fill(a, rqRun ? 0x2C2C32 : in(a) ? 0xF0684E : Accent, 1, 5); { Raw keep; text(rqRun ? L"Rendering..." : L"Render All", a, 12, 0xFFFFFF, 700, 1); } if (!rqRun) hit(a, []{ runQueue(); });
    fill(b, in(b) ? 0x3A3A42 : 0x2C2C32, 1, 5); { Raw keep; text(rqRun ? L"Stop" : L"Clear Done", b, 12, 0xFFFFFF, 600, 1); } hit(b, []{ if (rqRun) rqStop = true; else rq.erase(std::remove_if(rq.begin(), rq.end(), [](const std::shared_ptr<RJob>& j) { return j->state >= 2; }), rq.end()); }); } y += 46;
  return y; }

static void renderRangeBar(float x, float y, float w) {   // over the timeline: what gets rendered
  { Raw keep; text(L"Render", rc(x, y, 60, 24), 11, Soft, 600); } seg(x + 56, y, std::min(300.f, w - 60), {L"Entire Timeline", L"In/Out Range"}, E->p.rRange ? 1 : 0, 5200, [](int i) { mark(); E->p.rRange = i == 1; touch(); }); }
