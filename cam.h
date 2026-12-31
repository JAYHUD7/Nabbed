// Webcam, part of engine.cpp. Off unless you pick a camera. It is only opened while Nabbed is recording a game, encoded on the
// graphics card's video chip like the game, kept in memory next to it on the same clock, and saved as its own video beside each
// clip (in the data folder, under camera), so where it sits in an edit can still change afterwards.
#pragma once
namespace cam {
struct Device { std::wstring name, link; };
struct Mode { int w = 0, h = 0, fps = 0; GUID sub = {}; };
static std::vector<Device> devices() {                     // the cameras Windows knows about, without opening any of them
  std::vector<Device> o; Com<IMFAttributes> a; if (FAILED(MFCreateAttributes(&a, 1))) return o; a->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID); IMFActivate** v = nullptr; UINT32 n = 0; if (FAILED(MFEnumDeviceSources(a, &v, &n))) return o;
  for (UINT32 i = 0; i < n; i++) { wchar_t* nm = nullptr; wchar_t* ln = nullptr; UINT32 l; if (SUCCEEDED(v[i]->GetAllocatedString(MF_DEVSOURCE_ATTRIBUTE_FRIENDLY_NAME, &nm, &l)) && SUCCEEDED(v[i]->GetAllocatedString(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_SYMBOLIC_LINK, &ln, &l))) o.push_back({nm, ln}); CoTaskMemFree(nm); CoTaskMemFree(ln); v[i]->Release(); }
  CoTaskMemFree(v); std::stable_sort(o.begin(), o.end(), [](const Device& a, const Device& b) { return !StrStrIW(a.name.c_str(), L"virtual") && StrStrIW(b.name.c_str(), L"virtual"); }); return o; }   // real cameras before virtual ones
static HRESULT source(const std::wstring& link, Com<IMFMediaSource>& s) { Com<IMFAttributes> a; HRESULT hr = MFCreateAttributes(&a, 2); if (FAILED(hr)) return hr; a->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE, MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID); a->SetString(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_SYMBOLIC_LINK, link.c_str()); return MFCreateDeviceSource(a, &s); }
static bool busy(HRESULT hr) { return hr == HRESULT(0xC00D3704) || hr == HRESULT(0xC00D3E85) || hr == HRESULT_FROM_WIN32(ERROR_SHARING_VIOLATION) || hr == HRESULT_FROM_WIN32(ERROR_BUSY); }   // another app has the camera (MF_E_HW_MFT_FAILED_START_STREAMING, MF_E_VIDEO_RECORDING_DEVICE_LOCKED)
static int rank(const GUID& g) { return g == MFVideoFormat_NV12 ? 4 : g == MFVideoFormat_YUY2 ? 3 : g == MFVideoFormat_MJPG ? 2 : 1; }   // formats that need the least work first
static std::vector<Mode> modes(IMFMediaSource* s) {       // what the camera can send, best format for each size and speed
  std::vector<Mode> o; Com<IMFPresentationDescriptor> pd; Com<IMFStreamDescriptor> sd; Com<IMFMediaTypeHandler> th; BOOL sel; DWORD nt = 0; if (FAILED(s->CreatePresentationDescriptor(&pd)) || FAILED(pd->GetStreamDescriptorByIndex(0, &sel, &sd)) || FAILED(sd->GetMediaTypeHandler(&th)) || FAILED(th->GetMediaTypeCount(&nt))) return o;
  for (DWORD i = 0; i < nt; i++) { Com<IMFMediaType> t; if (FAILED(th->GetMediaTypeByIndex(i, &t))) continue; Mode m; UINT32 w, h, a, b; if (FAILED(t->GetGUID(MF_MT_SUBTYPE, &m.sub)) || FAILED(MFGetAttributeSize(t, MF_MT_FRAME_SIZE, &w, &h)) || FAILED(MFGetAttributeRatio(t, MF_MT_FRAME_RATE, &a, &b)) || !b) continue;
    m.w = int(w); m.h = int(h); m.fps = int(a / double(b) + .5); bool dup = false; for (auto& x : o) if (x.w == m.w && x.h == m.h && x.fps == m.fps) { dup = true; if (rank(m.sub) > rank(x.sub)) x.sub = m.sub; } if (!dup) o.push_back(m); }
  std::sort(o.begin(), o.end(), [](const Mode& a, const Mode& b) { return a.w * a.h != b.w * b.h ? a.w * a.h > b.w * b.h : a.fps > b.fps; }); return o; }
inline Mode pick(const std::vector<Mode>& v, int w, int h, int fps) {   // the chosen size and speed, or the closest the camera has that isn't bigger
  const Mode* best = nullptr; auto score = [&](const Mode& m) { return std::abs(m.w * m.h - w * h) / double(w * h) * 4 + std::abs(m.fps - fps) / double(fps) + (m.w * m.h > w * h ? 10 : 0); };
  for (auto& m : v) if (m.w >= 320 && m.fps >= 15 && !(m.w & 1) && !(m.h & 1) && (!best || score(m) < score(*best))) best = &m; return best ? *best : Mode{}; }

// what was recorded, same idea as the game's ring: whole seconds from a key frame on
static std::mutex rm; static std::deque<Pkt> ring; static Bytes hdr; static int rw = 0, rh = 0; static std::atomic<int> state{0};   // 0 off, 1 on, 2 in use by another app, 3 not found, 4 failed
static void push(Pkt p) { std::lock_guard<std::mutex> l(rm); if (!ring.empty()) { int64_t d = p.t - ring.back().t; if (d <= 0) d = 1; p.a = ring.back().a + (d < 50000000 ? d : 1000000); } ring.push_back(std::move(p)); const int64_t lim = ring.back().a - keepSecs() * 10000000ll;
  while (ring.size() > 1) { size_t k = 1; while (k < ring.size() && !ring[k].key) k++; if (k >= ring.size() || ring[k].a > lim) break; ring.erase(ring.begin(), ring.begin() + k); } }
static void clear() { std::lock_guard<std::mutex> l(rm); ring.clear(); ring.shrink_to_fit(); hdr.clear(); }

// The camera's own little recorder: one thread that reads, copies onto the card and encodes
struct Rec {
  std::thread th; std::atomic<bool> stop{false}; std::wstring link; int W, H, F;
  Rec(const std::wstring& l, int w, int h, int f) : link(l), W(w), H(h), F(f) { th = std::thread([this] { run(); }); }
  ~Rec() { stop = true; if (th.joinable()) th.join(); }
  void run() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); MFStartup(MF_VERSION, MFSTARTUP_LITE); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    while (!stop) { const int r = once(); if (stop) break; state = r; for (int i = 0; i < 30 && !stop; i++) Sleep(100); }   // unplugged or busy: try again every 3 s, quietly
    clear(); state = 0; MFShutdown(); CoUninitialize(); }
  int once() {                                             // runs until stopped or the camera goes away; returns why it stopped
    Com<IMFMediaSource> src; HRESULT hr = source(link, src); if (FAILED(hr)) { logf("camera: not found %08lx", (unsigned long)hr); return 3; }
    Com<ID3D11Device> dev; Com<ID3D11DeviceContext> ctx; if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_VIDEO_SUPPORT | D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, &dev, nullptr, &ctx))) { src->Shutdown(); return 4; }
    { Com<ID3D11Multithread> mt; if (SUCCEEDED(ctx.as(mt))) mt->SetMultithreadProtected(TRUE); } UINT tok; Com<IMFDXGIDeviceManager> mgr; if (FAILED(MFCreateDXGIDeviceManager(&tok, &mgr)) || FAILED(mgr->ResetDevice(dev, tok))) { src->Shutdown(); return 4; }
    const auto all = modes(src); const Mode m = pick(all, W, H, F); if (!m.w) { src->Shutdown(); logf("camera: no usable picture size"); return 4; }
    Com<IMFAttributes> ra; MFCreateAttributes(&ra, 3); ra->SetUnknown(MF_SOURCE_READER_D3D_MANAGER, mgr); ra->SetUINT32(MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING, TRUE); ra->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE);   // Windows turns any camera format into the encoder's on the card: measured cheaper than handing frames over as they come
    Com<IMFSourceReader> rd; if (FAILED(hr = MFCreateSourceReaderFromMediaSource(src, ra, &rd))) { src->Shutdown(); logf("camera: can't read it %08lx", (unsigned long)hr); return 4; }
        for (DWORD i = 0;; i++) { Com<IMFMediaType> t; if (FAILED(rd->GetNativeMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, i, &t))) break; GUID g; UINT32 w, h, a, b; t->GetGUID(MF_MT_SUBTYPE, &g); MFGetAttributeSize(t, MF_MT_FRAME_SIZE, &w, &h); MFGetAttributeRatio(t, MF_MT_FRAME_RATE, &a, &b);
      if (g == m.sub && int(w) == m.w && int(h) == m.h && b && int(a / double(b) + .5) == m.fps) { rd->SetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, t); break; } }
    { Com<IMFMediaType> t; MFCreateMediaType(&t); t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video); t->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12); MFSetAttributeSize(t, MF_MT_FRAME_SIZE, m.w, m.h); MFSetAttributeRatio(t, MF_MT_FRAME_RATE, m.fps, 1);
      if (FAILED(hr = rd->SetCurrentMediaType(MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, t))) { src->Shutdown(); logf("camera: can't turn %dx%d into the encoder's format %08lx", m.w, m.h, (unsigned long)hr); return 4; } }
    Encoder enc; enc.sink = cam::push; Settings z = cfg; z.av1 = false; const int br = std::min(bitrateOf(z, m.w, m.h, m.fps), m.w * m.h >= 3840 * 2160 ? 40000000 : 16000000);
    if (!enc.open(mgr, m.w, m.h, m.fps, br, 0, true)) { src->Shutdown(); logf("camera: no H.264 encoder for %dx%d %d fps", m.w, m.h, m.fps); return 4; }
    { std::lock_guard<std::mutex> l(rm); ring.clear(); hdr = enc.seq; rw = m.w; rh = m.h; }
    enum { N = 8 }; Com<ID3D11Texture2D> pool[N]; D3D11_TEXTURE2D_DESC td = {UINT(m.w), UINT(m.h), 1, 1, DXGI_FORMAT_NV12, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0, 0};
    for (auto& p : pool) if (FAILED(dev->CreateTexture2D(&td, nullptr, &p))) { td.BindFlags = D3D11_BIND_RENDER_TARGET; if (FAILED(dev->CreateTexture2D(&td, nullptr, &p))) { src->Shutdown(); return 4; } }
    logf("camera on: %dx%d %d fps, %s", m.w, m.h, m.fps, m.sub == MFVideoFormat_MJPG ? "MJPEG" : m.sub == MFVideoFormat_NV12 ? "NV12" : m.sub == MFVideoFormat_YUY2 ? "YUY2" : "other"); state = 1;
    int made = 0, why = 0; int64_t last = 0; bool haveHdr = !enc.seq.empty();
    while (!stop) {
      DWORD si = 0, fl = 0; LONGLONG ts = 0; Com<IMFSample> s; hr = rd->ReadSample(MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &si, &fl, &ts, &s);
      if (FAILED(hr) || (fl & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_ENDOFSTREAM))) { logf("camera: stopped sending %08lx", (unsigned long)hr); why = busy(hr) ? 2 : 3; break; }
      if (!enc.pump()) { why = 4; break; } if (!haveHdr && !enc.seq.empty()) { std::lock_guard<std::mutex> l(rm); hdr = enc.seq; haveHdr = true; } if (!s) continue; const int64_t t = now100(); if (last && t - last < int64_t(1e7 / m.fps * .5)) continue; last = t;
      if (!enc.ready() || made - enc.outs >= N - 2) continue;   // never write over a picture the encoder still needs
      Com<IMFMediaBuffer> b; if (FAILED(s->GetBufferByIndex(0, &b))) continue; Com<IMFDXGIBuffer> db; Com<ID3D11Texture2D> x; UINT sub = 0;
      ID3D11Texture2D* dst = pool[made % N];
      if (SUCCEEDED(b.as(db)) && SUCCEEDED(db->GetResource(__uuidof(ID3D11Texture2D), (void**)&x))) { db->GetSubresourceIndex(&sub); ctx->CopySubresourceRegion(dst, 0, 0, 0, 0, x, sub, nullptr); }
      else { BYTE* d; DWORD n; if (FAILED(b->Lock(&d, nullptr, &n))) continue; if (n >= DWORD(m.w * m.h * 3 / 2)) ctx->UpdateSubresource(dst, 0, nullptr, d, m.w, 0); b->Unlock(); }   // a camera that hands over plain memory
      Com<IMFSample> o; Com<IMFMediaBuffer> ob; MFCreateSample(&o); if (FAILED(MFCreateDXGISurfaceBuffer(__uuidof(ID3D11Texture2D), dst, 0, FALSE, &ob))) continue; { Com<IMF2DBuffer> b2; DWORD n = 0; if (SUCCEEDED(ob.as(b2))) b2->GetContiguousLength(&n); ob->SetCurrentLength(n); }
      o->AddBuffer(ob); o->SetSampleTime(t); o->SetSampleDuration(int64_t(1e7 / m.fps)); enc.tags.push_back({t, float(m.fps)}); if (!enc.feed(o)) { why = 4; break; } made++; if (!enc.pump()) { why = 4; break; } }
    src->Shutdown(); { std::lock_guard<std::mutex> l(rm); ring.clear(); } return why; }
};
static std::unique_ptr<Rec> rec; static std::mutex cm; static std::wstring wLink; static int wW = 1920, wH = 1080, wF = 30;   // what was picked, set by the settings page under cm
static void want(bool on) {
#ifndef NABBED_DEVBUILD
  on = false;                                              // not in releases until it can be placed in an edit
#endif
                                 // called by the recorder whenever a game starts or stops being recorded
  std::wstring l; int w, h, f; { std::lock_guard<std::mutex> g(cm); l = wLink; w = wW; h = wH; f = wF; } const bool ok = on && !l.empty(); if (ok && rec && rec->link == l && rec->W == w && rec->H == h && rec->F == f) return; if (!ok && !rec) return;
  if (rec) std::thread([r = rec.release()] { delete r; }).detach();   // closing a camera can take a moment: never on the recorder's own thread
  if (ok) rec.reset(new Rec(l, w, h, f)); }
static std::wstring fileFor(const std::wstring& clip) { return dataDir() + L"\\camera\\" + PathFindFileNameW(clip.c_str()); }
// The camera's part of a clip, taken from memory at the same moment as the game's frames, and laid on the clip's own timeline:
// where the clip skips a long break (alt-tab), the camera skips it too, so the two stay together all the way through.
struct Part { std::vector<Pkt> v; Bytes hdr; int w = 0, h = 0; };
static std::shared_ptr<Part> take(const std::vector<int64_t>& clock) {
  if (clock.size() < 2) return nullptr; auto o = std::make_shared<Part>(); std::vector<Pkt> raw; { std::lock_guard<std::mutex> l(rm); if (ring.size() < 2 || hdr.empty()) return nullptr; size_t e = ring.size(); while (e > 1 && ring[e-1].t > clock.back()) e--; size_t k = e - 1; while (k > 0 && !(ring[k].key && ring[k].t <= clock.front())) k--; while (k < e && !ring[k].key) k++; if (k + 1 >= e) return nullptr; raw.assign(ring.begin() + k, ring.begin() + e); o->hdr = hdr; o->w = rw; o->h = rh; }
  std::vector<std::pair<int64_t, int64_t>> gaps; for (size_t i = 0; i + 1 < clock.size(); i++) if (clock[i+1] - clock[i] >= 50000000) gaps.push_back({clock[i], clock[i+1]});   // the same breaks the clip leaves out
  bool waitKey = false; for (auto& q : raw) { int64_t cut = 0; bool inGap = false; for (auto& g : gaps) { if (q.t > g.first && q.t < g.second) inGap = true; if (q.t >= g.second) cut += g.second - g.first - 1000000; }
    if (inGap) { waitKey = true; continue; } if (waitKey && !q.key) continue; waitKey = false; Pkt c = q; c.t = q.t - clock.front() - cut; o->v.push_back(std::move(c)); }
  if (o->v.size() < 2) return nullptr; return o; }
static void save(const std::wstring& clip, const std::shared_ptr<Part>& p) {   // beside the clip; its first frame's time on the clip's timeline goes in a small note
  if (!p || p->v.size() < 2) return; const Bytes m = mux::write(p->v, p->hdr, p->w, p->h, 0, {}); if (m.empty()) return; const std::wstring f = fileFor(clip); CreateDirectoryW((dataDir() + L"\\camera").c_str(), nullptr);
  FILE* o = _wfopen(f.c_str(), L"wb"); if (!o) return; const bool ok = fwrite(m.data(), 1, m.size(), o) == m.size(); fclose(o); if (!ok) { DeleteFileW(f.c_str()); return; }
  if (FILE* n = _wfopen((f + L".txt").c_str(), L"w")) { fprintf(n, "starts %.3f\n", p->v[0].t / 1e7); fclose(n); } logf("camera saved: %.1f s, %zu frames", (p->v.back().t - p->v[0].t) / 1e7, p->v.size()); }
static void drop(const std::wstring& clip) { const std::wstring f = fileFor(clip); DeleteFileW(f.c_str()); DeleteFileW((f + L".txt").c_str()); }   // the clip is gone
static void moved(const std::wstring& from, const std::wstring& to) { const std::wstring a = fileFor(from), b = fileFor(to); if (a != b && MoveFileExW(a.c_str(), b.c_str(), MOVEFILE_REPLACE_EXISTING)) MoveFileExW((a + L".txt").c_str(), (b + L".txt").c_str(), MOVEFILE_REPLACE_EXISTING); }
static void sweep() {                                      // camera videos whose clip no longer exists anywhere, after the storage limit or a delete outside Nabbed
  std::set<std::wstring> have; WIN32_FIND_DATAW d, f; const std::wstring root = clipsDir(); HANDLE h = FindFirstFileW((root + L"\\*").c_str(), &d); if (h != INVALID_HANDLE_VALUE) { do { if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || d.cFileName[0] == L'.') continue; HANDLE g = FindFirstFileW((root + L"\\" + d.cFileName + L"\\*.mp4").c_str(), &f); if (g == INVALID_HANDLE_VALUE) continue; do have.insert(f.cFileName); while (FindNextFileW(g, &f)); FindClose(g); } while (FindNextFileW(h, &d)); FindClose(h); }
  const std::wstring dir = dataDir() + L"\\camera\\"; HANDLE g = FindFirstFileW((dir + L"*.mp4").c_str(), &f); if (g == INVALID_HANDLE_VALUE) return; std::vector<std::wstring> gone; do if (!have.count(f.cFileName)) gone.push_back(f.cFileName); while (FindNextFileW(g, &f)); FindClose(g);
  for (auto& n : gone) { DeleteFileW((dir + n).c_str()); DeleteFileW((dir + n + L".txt").c_str()); } if (!gone.empty()) logf("camera: removed %zu videos whose clips are gone", gone.size()); }

}
