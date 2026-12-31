// Nabbed Studio: the editor as its own app. It opens on a project manager like Resolve's, reads the clips Nabbed records and saves edits where Nabbed sees them.
#pragma once
#include <shellapi.h>

namespace studio {
struct Proj { std::wstring name, cover, slot; int64_t when = 0; };
static std::vector<Proj> list; static bool loaded = false; static int hover = -1, picked = -1; static std::wstring pendingOpen; static float scroll = 0, maxScroll = 0; static int renaming = -1; static std::wstring nameBuf;
static std::wstring file() { return dataDir() + L"\\studio-projects.txt"; }
static int64_t nowFt() { FILETIME f; GetSystemTimeAsFileTime(&f); return int64_t(f.dwHighDateTime) << 32 | f.dwLowDateTime; }
static void load() { if (loaded) return; loaded = true; list.clear(); const std::wstring s = readText(file()); size_t i = 0; while (i < s.size()) { size_t e = s.find(L'\n', i); if (e == std::wstring::npos) e = s.size(); const std::wstring l = s.substr(i, e - i); i = e + 1; size_t a = l.find(L'\t'), b = a == std::wstring::npos ? a : l.find(L'\t', a + 1), c = b == std::wstring::npos ? b : l.find(L'\t', b + 1); if (c == std::wstring::npos) continue; Proj p; p.name = l.substr(0, a); p.cover = l.substr(a + 1, b - a - 1); p.slot = l.substr(b + 1, c - b - 1); p.when = _wtoi64(l.c_str() + c + 1); if (!p.name.empty() && !p.slot.empty()) list.push_back(p); }
  std::sort(list.begin(), list.end(), [](const Proj& a, const Proj& b) { return a.when > b.when; }); }
static void save() { std::wstring s; for (auto& p : list) s += p.name + L"\t" + p.cover + L"\t" + p.slot + L"\t" + std::to_wstring(p.when) + L"\n"; writeText(file(), s); }
static void touchCover();
static CP clipFor(const std::wstring& path) { for (auto& c : clips) if (c->path == path && playable(c)) return c; return nullptr; }
static CP anyClip() { for (auto& c : clips) if (playable(c)) return c; return nullptr; }
static std::wstring freshName() { for (int n = 1;; n++) { std::wstring s = L"Untitled Project " + std::to_wstring(n); bool used = false; for (auto& p : list) used |= p.name == s; if (!used) return s; } }
static void open(int i) {
  load(); if (i < 0 || i >= int(list.size())) return; auto& p = list[i]; CP c = clipFor(p.cover); if (!c) c = anyClip(); if (!c) { say(L"There are no clips yet. Record one with Nabbed, or drop a video file on this window."); return; }
  p.when = nowFt(); const Proj keep = p; std::sort(list.begin(), list.end(), [](const Proj& a, const Proj& b) { return a.when > b.when; }); save(); clipsShow = 1; openEditor(c, nullptr, keep.slot); if (E) { E->title = keep.name; onCloseEditor = touchCover; } }
static void create() {
  load(); CP c = anyClip(); if (!c) { say(L"There are no clips yet. Record one with Nabbed, or drop a video file on this window."); return; }
  Proj p; p.name = freshName(); p.cover = c->path; p.slot = L"project " + p.name + L" " + std::to_wstring(nowFt()); p.when = nowFt(); writeText(editPath(p.slot), cut::pack(cut::Project{})); list.insert(list.begin(), p); save(); open(0); }
static void remove(int i) { load(); if (i < 0 || i >= int(list.size())) return; DeleteFileW(editPath(list[i].slot).c_str()); list.erase(list.begin() + i); save(); picked = -1; }
static void touchCover() {   // the first clip on the timeline becomes the project's picture
  if (!E || E->slot.rfind(L"project ", 0) != 0) return; load(); for (auto& p : list) if (p.slot == E->slot) { p.when = nowFt(); if (!E->p.parts.empty() && E->p.parts[0].src < int(E->p.files.size())) p.cover = E->p.files[E->p.parts[0].src]; } save(); }
static std::wstring title() { if (!E) return L"Nabbed Studio"; if (E->slot.rfind(L"project ", 0) == 0) { load(); for (auto& p : list) if (p.slot == E->slot) return p.name; } return E->c ? E->c->game : L""; }
static void editClip(const std::wstring& arg) {   // Nabbed's Edit button: open that clip's own edit, the way Nabbed always kept it. "clip|slot" opens a montage Nabbed made
  const size_t bar = arg.find(L'|'); const std::wstring path = arg.substr(0, bar), slot = bar == std::wstring::npos ? L"" : arg.substr(bar + 1);
  for (auto& c : clips) if (!lstrcmpiW(c->path.c_str(), path.c_str())) { if (E) closeEditor(); clipsShow = 0; openEditor(c, nullptr, slot); return; } pendingOpen = arg; }
static std::wstring ago(int64_t t) { const int64_t s = (nowFt() - t) / 10000000; if (s < 60) return L"Just now"; if (s < 3600) return std::to_wstring(s / 60) + L" min ago"; if (s < 86400) return std::to_wstring(s / 3600) + (s / 3600 == 1 ? L" hour ago" : L" hours ago"); FILETIME f{DWORD(t), DWORD(t >> 32)}, l; SYSTEMTIME st; FileTimeToLocalFileTime(&f, &l); FileTimeToSystemTime(&l, &st); wchar_t b[40]; GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &st, L"MMM d, yyyy", b, 40, nullptr); return b; }

static void draw(float W, float H) {   // the project manager
  load(); if (!pendingOpen.empty()) { static int64_t first = 0, last = 0; const int64_t t = now100(); if (!first) first = t; if (t - last > 10000000) { last = t; refresh(); const std::wstring p = pendingOpen; pendingOpen.clear(); editClip(p); if (E) { first = 0; return; } pendingOpen = p; if (t - first > 100000000) { pendingOpen.clear(); first = 0; say(L"That clip isn't in your Nabbed clips folder."); } } poke(); }
  fill(rc(0, 0, W, H), 0x1C1C20); fill(rc(0, 0, W, 44), 0x232328); fill(rc(0, 44, W, 1), 0x000000, .6f);
  { Raw keep; text(L"Projects", rc(0, 0, W, 44), 14, 0xE6E6EA, 600, 1); text(L"Nabbed Studio", rc(16, 0, 200, 44), 12, 0x8A8A94, 600); }
  const float top = 60, pad = 24, tw = 210, th = tw * 9 / 16, gap = 18, cellH = th + 54; const int cols = std::max(1, int((W - pad * 2 + gap) / (tw + gap))); const float x0 = (W - (cols * (tw + gap) - gap)) / 2, foot = 56;
  int n = int(list.size()) + 1; maxScroll = std::max(0.f, ((n + cols - 1) / cols) * cellH + top + 20 - (H - foot)); scroll = std::clamp(scroll, 0.f, maxScroll);
  rt->PushAxisAlignedClip(D2D1::RectF(0, 45, W, H - foot), D2D1_ANTIALIAS_MODE_ALIASED);
  for (int i = 0; i < n; i++) { const float x = x0 + (i % cols) * (tw + gap), y = top + (i / cols) * cellH - scroll; if (y > H || y + cellH < 45) continue; RF t = rc(x, y, tw, th); const bool o = in(t) && mouse.y < H - foot;
    if (i == 0) { fill(t, o ? 0x2E2E36 : 0x26262C, 1, 6); edge(t, 0xFFFFFF, o ? .35f : .14f, 6, 1); icon(IPlus, x + tw / 2 - 14, y + th / 2 - 22, 28, o ? 0xFFFFFF : 0xB4B4BC); { Raw keep; text(L"New Project", rc(x, y + th / 2 + 10, tw, 20), 12, 0xE6E6EA, 600, 1); } hit(t, []{ create(); }); hint(t, L"Start an empty timeline"); continue; }
    const int k = i - 1; const Proj& p = list[k]; fill(t, 0x111114, 1, 6); if (CP c = clipFor(p.cover)) if (auto* m = bitmap(c)) picture(m, t, 6); const bool sel = picked == k; edge(t, sel ? Accent : 0xFFFFFF, sel ? 1 : o ? .5f : .1f, 6, sel ? 2 : 1);
    { Raw keep; text(p.name, rc(x + 2, y + th + 6, tw - 4, 20), 12, 0xE6E6EA, 600); text(ago(p.when), rc(x + 2, y + th + 26, tw - 4, 18), 10, 0x8A8A94, 500); }
    hit(rc(x, y, tw, cellH - 8), [k]{ static int64_t last = 0; static int lastK = -1; const int64_t t = now100(); if (lastK == k && t - last < 4500000) { open(k); lastK = -1; return; } picked = k; last = t; lastK = k; });
    rhit(rc(x, y, tw, cellH - 8), [k]{ picked = k; item(IFull, L"Open", L"", [k]{ open(k); }); item(IPencil, L"Rename", L"", [k]{ renaming = k; nameBuf = list[k].name; }); sep(); item(ITrash, L"Delete", L"", [k]{ remove(k); }, true); }); }
  rt->PopAxisAlignedClip(); if (list.empty()) { Raw keep; text(L"Make a project, then drag clips from the media pool onto its timeline.", rc(0, top + cellH + 10, W, 20), 12, 0x8A8A94, 500, 1); }
  fill(rc(0, H - foot, W, foot), 0x232328); fill(rc(0, H - foot, W, 1), 0x000000, .6f);
  { float bx = W - 16; auto btn = [&](const wchar_t* s, bool prime, bool can, std::function<void()> f) { const float bw = std::max(110.f, width(s, 12, 600) + 32); bx -= bw; RF r = rc(bx, H - foot + 12, bw, 32); fill(r, prime ? (in(r) && can ? 0xF0684E : Accent) : (in(r) && can ? 0x3A3A42 : 0x2E2E34), can ? 1 : .4f, 5); { Raw keep; text(s, r, 12, 0xFFFFFF, 600, 1); } if (can) hit(r, f); bx -= 10; };
    btn(L"Open", true, picked >= 0, []{ open(picked); }); btn(L"New Project", false, true, []{ create(); }); }
  { Raw keep; std::wstring s = std::to_wstring(list.size()) + (list.size() == 1 ? L" project" : L" projects"); int clipsN = 0; for (auto& c : clips) clipsN += playable(c); s += L"  \x00B7  " + std::to_wstring(clipsN) + L" clips from Nabbed"; text(s, rc(16, H - foot, 400, foot), 11, 0x8A8A94, 500); }
  if (renaming >= 0 && renaming < int(list.size())) { RF d = rc(W / 2 - 200, H / 2 - 70, 400, 140); fill(rc(0, 0, W, H), 0x000000, .5f); hit(rc(0, 0, W, H), []{}); fill(d, 0x2A2A30, 1, 8); edge(d, 0xFFFFFF, .12f, 8, 1); { Raw keep; text(L"Rename project", rc(d.left + 20, d.top + 14, 360, 22), 13, 0xFFFFFF, 600); } RF f = rc(d.left + 20, d.top + 46, 360, 32); fill(f, 0x18181C, 1, 4); edge(f, Accent, 1, 4, 1);
    { Raw keep; text(nameBuf + ((tick / 30) % 2 ? L"|" : L""), rc(f.left + 10, f.top, 340, 32), 12, 0xFFFFFF, 500); text(L"Enter to save, Esc to cancel", rc(d.left + 20, d.top + 96, 360, 20), 10, 0x8A8A94, 500); } }
}
static bool key(UINT k) { if (renaming < 0) { if (k == VK_RETURN && picked >= 0) { open(picked); return true; } if (k == VK_DELETE && picked >= 0) { remove(picked); return true; } return false; }
  if (k == VK_ESCAPE) renaming = -1; else if (k == VK_RETURN) { std::wstring s = nameBuf; while (!s.empty() && s.back() == L' ') s.pop_back(); if (!s.empty() && renaming < int(list.size())) { list[renaming].name = s; save(); } renaming = -1; } else if (k == VK_BACK && !nameBuf.empty()) nameBuf.pop_back(); return true; }
static bool chr(wchar_t c) { if (renaming < 0) return false; if (c >= 32 && c != 127 && nameBuf.size() < 60 && c != L'\t') nameBuf.push_back(c); return true; }
}
