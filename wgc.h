// Windows Graphics Capture, part of engine.cpp: takes the game's own window the way Microsoft built for recording apps.
// Measured in Call of Duty capped at 144 fps (PresentMon, 2026-12-31): grabbing the whole screen with Desktop Duplication cut the 1% lows
// from 117 to 70, even when every frame was dropped straight away, because Windows then has to pass each game frame through the desktop.
// Taking the window this way left them at 123, the same as with no Nabbed at all. No hooks, nothing read from the game.
// The interfaces are written out here from the Windows SDK, so the same code builds with Visual Studio and with MinGW.
#pragma once
#include <inspectable.h>
#include <roapi.h>
#include <winstring.h>
namespace wgc {
struct Size { int32_t w, h; };
struct IFrame : IInspectable { virtual HRESULT STDMETHODCALLTYPE Surface(IInspectable**) = 0; virtual HRESULT STDMETHODCALLTYPE Time(int64_t*) = 0; virtual HRESULT STDMETHODCALLTYPE ContentSize(Size*) = 0; };
struct IItem : IInspectable { virtual HRESULT STDMETHODCALLTYPE Name(HSTRING*) = 0; virtual HRESULT STDMETHODCALLTYPE GetSize(Size*) = 0; virtual HRESULT STDMETHODCALLTYPE AddClosed(void*, int64_t*) = 0; virtual HRESULT STDMETHODCALLTYPE RemoveClosed(int64_t) = 0; };
struct ISession : IInspectable { virtual HRESULT STDMETHODCALLTYPE StartCapture() = 0; };
struct ISession2 : IInspectable { virtual HRESULT STDMETHODCALLTYPE GetCursor(boolean*) = 0; virtual HRESULT STDMETHODCALLTYPE SetCursor(boolean) = 0; };
struct ISession3 : IInspectable { virtual HRESULT STDMETHODCALLTYPE GetBorder(boolean*) = 0; virtual HRESULT STDMETHODCALLTYPE SetBorder(boolean) = 0; };
struct ISession5 : IInspectable { virtual HRESULT STDMETHODCALLTYPE GetMinInterval(int64_t*) = 0; virtual HRESULT STDMETHODCALLTYPE SetMinInterval(int64_t) = 0; };
struct IPool : IInspectable { virtual HRESULT STDMETHODCALLTYPE Recreate(IInspectable*, int, int32_t, Size) = 0; virtual HRESULT STDMETHODCALLTYPE TryGetNextFrame(IFrame**) = 0; virtual HRESULT STDMETHODCALLTYPE AddFrameArrived(void*, int64_t*) = 0; virtual HRESULT STDMETHODCALLTYPE RemoveFrameArrived(int64_t) = 0; virtual HRESULT STDMETHODCALLTYPE CreateCaptureSession(IItem*, ISession**) = 0; virtual HRESULT STDMETHODCALLTYPE Queue(IInspectable**) = 0; };
struct IPoolStatics2 : IInspectable { virtual HRESULT STDMETHODCALLTYPE CreateFreeThreaded(IInspectable*, int, int32_t, Size, IPool**) = 0; };
struct IAccessStatics : IInspectable { virtual HRESULT STDMETHODCALLTYPE RequestAccess(int, IInspectable**) = 0; };
struct IAsync : IInspectable { virtual HRESULT STDMETHODCALLTYPE Id(unsigned*) = 0; virtual HRESULT STDMETHODCALLTYPE Status(int*) = 0; };
struct IClose : IInspectable { virtual HRESULT STDMETHODCALLTYPE Close() = 0; };
struct IItemInterop : IUnknown { virtual HRESULT STDMETHODCALLTYPE CreateForWindow(HWND, REFIID, void**) = 0; virtual HRESULT STDMETHODCALLTYPE CreateForMonitor(HMONITOR, REFIID, void**) = 0; };
struct IDxgiAccess : IUnknown { virtual HRESULT STDMETHODCALLTYPE GetInterface(REFIID, void**) = 0; };
static const GUID iidFrame = {0xfa50c623, 0x38da, 0x4b32, {0xac, 0xf3, 0xfa, 0x97, 0x34, 0xad, 0x80, 0x0e}}, iidItem = {0x79c3f95b, 0x31f7, 0x4ec2, {0xa4, 0x64, 0x63, 0x2e, 0xf5, 0xd3, 0x07, 0x60}},
  iidSession2 = {0x2c39ae40, 0x7d2e, 0x5044, {0x80, 0x4e, 0x8b, 0x67, 0x99, 0xd4, 0xcf, 0x9e}}, iidSession3 = {0xf2cdd966, 0x22ae, 0x5ea1, {0x95, 0x96, 0x3a, 0x28, 0x93, 0x44, 0xc3, 0xbe}},
  iidSession5 = {0x67c0ea62, 0x1f85, 0x5061, {0x92, 0x5a, 0x23, 0x9b, 0xe0, 0xac, 0x09, 0xcb}}, iidPoolStatics2 = {0x589b103f, 0x6bbc, 0x5df5, {0xa9, 0x91, 0x02, 0xe2, 0x8b, 0x3b, 0x66, 0xd5}},
  iidAccess = {0x743ed370, 0x06ec, 0x5040, {0xa5, 0x8a, 0x90, 0x1f, 0x0f, 0x75, 0x70, 0x95}}, iidAsync = {0x00000036, 0x0000, 0x0000, {0xc0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}},
  iidClose = {0x30d5a829, 0x7fa4, 0x4026, {0x83, 0xbb, 0xd7, 0x5b, 0xae, 0x4e, 0xa9, 0x9e}}, iidInterop = {0x3628e81b, 0x3cac, 0x4c60, {0xb7, 0xf4, 0x23, 0xce, 0x0e, 0x0c, 0x33, 0x56}},
  iidDxgi = {0xa9b3d012, 0x3df2, 0x4ee3, {0xb8, 0xd1, 0x86, 0x95, 0xf4, 0x57, 0xd3, 0xc1}};
template <class T> static HRESULT factory(const wchar_t* cls, const GUID& iid, T** out) {   // Windows Runtime classes, found at run time so nothing extra is linked
  typedef HRESULT(WINAPI * Get)(HSTRING, REFIID, void**); typedef HRESULT(WINAPI * Make)(PCWSTR, UINT32, HSTRING*); typedef HRESULT(WINAPI * Drop)(HSTRING);
  static HMODULE m = LoadLibraryW(L"combase.dll"); if (!m) return E_NOINTERFACE; static auto get = (Get)(void*)GetProcAddress(m, "RoGetActivationFactory"); static auto make = (Make)(void*)GetProcAddress(m, "WindowsCreateString"); static auto drop = (Drop)(void*)GetProcAddress(m, "WindowsDeleteString");
  if (!get || !make || !drop) return E_NOINTERFACE; HSTRING s = nullptr; HRESULT hr = make(cls, UINT32(wcslen(cls)), &s); if (FAILED(hr)) return hr; hr = get(s, iid, (void**)out); drop(s); return hr; }
template <class T> static void close(T*& p) { if (!p) return; IClose* c = nullptr; if (SUCCEEDED(p->QueryInterface(iidClose, (void**)&c))) { c->Close(); c->Release(); } p->Release(); p = nullptr; }
struct Cap {
  IInspectable* dev = nullptr; IItem* item = nullptr; IPool* pool = nullptr; ISession* ses = nullptr; IFrame* cur = nullptr; Size size = {}; bool hdr = false;
  bool on() const { return ses != nullptr; }
  ~Cap() { stop(); }
  void stop() { done(); close(ses); close(pool); close(item); if (dev) dev->Release(), dev = nullptr; }
  static bool supported() { IInspectable* f = nullptr; if (FAILED(factory(L"Windows.Graphics.Capture.Direct3D11CaptureFramePool", iidPoolStatics2, (IPoolStatics2**)&f))) return false; f->Release(); return true; }
  // the game's window, or a whole screen when there is no window. fps: how often a frame is wanted at most
  HRESULT start(ID3D11Device* d3d, HWND win, HMONITOR mon, bool wantHdr, double fps) {
    stop(); typedef HRESULT(WINAPI * Wrap)(IDXGIDevice*, IInspectable**); static auto wrap = (Wrap)(void*)GetProcAddress(GetModuleHandleW(L"d3d11.dll"), "CreateDirect3D11DeviceFromDXGIDevice"); if (!wrap) return E_NOINTERFACE;
    Com<IDXGIDevice> dx; HRESULT hr = d3d->QueryInterface(__uuidof(IDXGIDevice), (void**)&dx); if (FAILED(hr) || FAILED(hr = wrap(dx, &dev))) return hr;
    IItemInterop* io = nullptr; if (FAILED(hr = factory(L"Windows.Graphics.Capture.GraphicsCaptureItem", iidInterop, &io))) return hr; hr = win ? io->CreateForWindow(win, iidItem, (void**)&item) : io->CreateForMonitor(mon, iidItem, (void**)&item); io->Release(); if (FAILED(hr)) return hr;
    if (FAILED(hr = item->GetSize(&size)) || size.w < 64 || size.h < 64) return FAILED(hr) ? hr : E_FAIL;
    IPoolStatics2* ps = nullptr; if (FAILED(hr = factory(L"Windows.Graphics.Capture.Direct3D11CaptureFramePool", iidPoolStatics2, &ps))) return hr; hdr = wantHdr; hr = ps->CreateFreeThreaded(dev, hdr ? 10 : 87, 3, size, &pool); ps->Release(); if (FAILED(hr)) return hr;   // 10: 16-bit float, 87: 8-bit BGRA
    if (FAILED(hr = pool->CreateCaptureSession(item, &ses))) return hr;
    { IAccessStatics* a = nullptr; if (SUCCEEDED(factory(L"Windows.Graphics.Capture.GraphicsCaptureAccess", iidAccess, &a))) { IInspectable* op = nullptr; if (SUCCEEDED(a->RequestAccess(0, &op)) && op) { IAsync* as = nullptr; if (SUCCEEDED(op->QueryInterface(iidAsync, (void**)&as))) { int st = 0; for (int i = 0; i < 100 && SUCCEEDED(as->Status(&st)) && !st; i++) Sleep(10); as->Release(); } op->Release(); } a->Release(); } }   // so the yellow border can be left off
    { ISession3* s3 = nullptr; if (SUCCEEDED(ses->QueryInterface(iidSession3, (void**)&s3))) { if (FAILED(s3->SetBorder(false))) logf("capture: Windows wants to draw a border"); s3->Release(); } }
    { ISession2* s2 = nullptr; if (SUCCEEDED(ses->QueryInterface(iidSession2, (void**)&s2))) { s2->SetCursor(false); s2->Release(); } }
    { static const char* mi = getenv("NABBED_WGCMIN"); const double f = mi ? atof(mi) : 0; ISession5* s5 = nullptr; if (f > 0 && SUCCEEDED(ses->QueryInterface(iidSession5, (void**)&s5))) { s5->SetMinInterval(int64_t(1e7 / fps * f)); s5->Release(); } }   // every frame by default, so Nabbed sees how fast the game really draws and records at a rate that divides evenly into it
    return ses->StartCapture(); }
  // 1: a frame, 0: nothing new yet, -1: the picture changed size or the capture ended
  // n: how many frames came since the last look; only the newest is kept, the rest go straight back
  int next(Com<IDXGIResource>& r, int64_t& when, int& n) {
    done(); n = 0; for (IFrame* f = nullptr; SUCCEEDED(pool->TryGetNextFrame(&f)) && f; f = nullptr) { close(cur); cur = f; n++; } if (!cur) return 0; Size cs = {}; cur->ContentSize(&cs); if (cs.w != size.w || cs.h != size.h) { done(); return -1; }
    IInspectable* sf = nullptr; IDxgiAccess* ac = nullptr; Com<ID3D11Texture2D> tex; HRESULT hr = cur->Surface(&sf); if (SUCCEEDED(hr)) hr = sf->QueryInterface(iidDxgi, (void**)&ac); if (SUCCEEDED(hr)) hr = ac->GetInterface(__uuidof(ID3D11Texture2D), (void**)&tex); if (ac) ac->Release(); if (sf) sf->Release();
    if (FAILED(hr) || FAILED(tex.as(r))) { done(); return 0; } cur->Time(&when); return 1; }
  void done() { close(cur); }                              // hands the frame back, like ReleaseFrame
};
}
