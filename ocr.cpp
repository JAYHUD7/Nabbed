// Windows' own offline text reader. Nothing leaves the PC.
#include "nabbed.h"
#include <inspectable.h>
#include <winstring.h>
namespace {
using V = void*; template <class F> F slot(V o, int i) { return (F)(*(V**)o)[i]; }
using Get = HRESULT(STDMETHODCALLTYPE*)(V, V*);
const GUID kOcrStatics = {0x5bffa85a, 0x3384, 0x3540, {0x99, 0x40, 0x69, 0x91, 0x20, 0xd4, 0x28, 0xa8}}, kBmpStatics = {0xdf0385db, 0x672f, 0x4a9d, {0x80, 0x6e, 0xc2, 0x44, 0x2f, 0x34, 0x3e, 0x86}}, kBufFactory = {0x71af914d, 0xc10f, 0x484b, {0xbc, 0x50, 0x14, 0xbc, 0x62, 0x3b, 0x3a, 0x27}}, kBytes = {0x905a0fef, 0xbc53, 0x11df, {0x8c, 0x49, 0x00, 0x1e, 0x4f, 0xc6, 0x86, 0xda}}, kInfo = {0x00000036, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};
struct Api { HRESULT(WINAPI* init)(int); HRESULT(WINAPI* fac)(HSTRING, REFIID, V*); HRESULT(WINAPI* mk)(const wchar_t*, UINT32, HSTRING*); HRESULT(WINAPI* del)(HSTRING); const wchar_t*(WINAPI* raw)(HSTRING, UINT32*); bool ok = false;
  Api() { HMODULE m = LoadLibraryW(L"combase.dll"); if (!m) return; auto g = [&](const char* n) { return (V)GetProcAddress(m, n); }; init = (decltype(init))g("RoInitialize"); fac = (decltype(fac))g("RoGetActivationFactory"); mk = (decltype(mk))g("WindowsCreateString"); del = (decltype(del))g("WindowsDeleteString"); raw = (decltype(raw))g("WindowsGetStringRawBuffer"); ok = init && fac && mk && del && raw; } };
Api& api() { static Api a; return a; }
bool factory(const wchar_t* name, REFIID id, Com<IUnknown>& o) { HSTRING h; if (FAILED(api().mk(name, UINT32(wcslen(name)), &h))) return false; HRESULT r = api().fac(h, id, (V*)&o); api().del(h); return SUCCEEDED(r) && o; }
Com<IUnknown> engine_, bitmaps, buffers; bool tried = false;
}
namespace ocr {
bool ready() {                                            // call from the reading thread only
  if (tried) return engine_; tried = true; if (!api().ok) return false; api().init(1); Com<IUnknown> st; if (!factory(L"Windows.Media.Ocr.OcrEngine", kOcrStatics, st) || !factory(L"Windows.Graphics.Imaging.SoftwareBitmap", kBmpStatics, bitmaps) || !factory(L"Windows.Storage.Streams.Buffer", kBufFactory, buffers)) { logf("text reader not available"); return false; }
  HRESULT r = slot<Get>(st.p, 10)(st.p, (V*)&engine_); logf("text reader %s", engine_ ? "ready" : "has no language installed"); return SUCCEEDED(r) && engine_;
}
static bool look(const std::vector<uint8_t>& g, int w, int h, Com<IUnknown>& res) {
  const bool out = false; if (!ready() || w < 40 || h < 40) return out; Com<IUnknown> buf, ba, bmp, op, info; const UINT32 n = UINT32(w) * h;
  if (FAILED(slot<HRESULT(STDMETHODCALLTYPE*)(V, UINT32, V*)>(buffers.p, 6)(buffers.p, n, (V*)&buf)) || !buf || FAILED(slot<HRESULT(STDMETHODCALLTYPE*)(V, UINT32)>(buf.p, 8)(buf.p, n)) || FAILED(buf->QueryInterface(kBytes, (V*)&ba))) return out;
  BYTE* p = nullptr; if (FAILED(slot<HRESULT(STDMETHODCALLTYPE*)(V, BYTE**)>(ba.p, 3)(ba.p, &p)) || !p) return out; memcpy(p, g.data(), n);
  if (FAILED(slot<HRESULT(STDMETHODCALLTYPE*)(V, V, int, int, int, V*)>(bitmaps.p, 9)(bitmaps.p, buf.p, 62, w, h, (V*)&bmp)) || !bmp) return out;
  if (FAILED(slot<HRESULT(STDMETHODCALLTYPE*)(V, V, V*)>(engine_.p, 6)(engine_.p, bmp.p, (V*)&op)) || !op || FAILED(op->QueryInterface(kInfo, (V*)&info))) return out;
  int st = 0; for (int i = 0; i < 400 && SUCCEEDED(slot<HRESULT(STDMETHODCALLTYPE*)(V, int*)>(info.p, 7)(info.p, &st)) && st == 0; i++) Sleep(5); if (st != 1) return out;
  return SUCCEEDED(slot<Get>(op.p, 8)(op.p, (V*)&res)) && res;
}
static std::wstring take(HSTRING t) { std::wstring o; if (t) { UINT32 l; const wchar_t* s = api().raw(t, &l); o.assign(s, l); api().del(t); } return o; }
std::wstring read(const std::vector<uint8_t>& g, int w, int h) { Com<IUnknown> res; HSTRING t = nullptr; if (!look(g, w, h, res) || FAILED(slot<HRESULT(STDMETHODCALLTYPE*)(V, HSTRING*)>(res.p, 8)(res.p, &t))) return L""; return take(t); }
std::vector<feed::Word> words(const std::vector<uint8_t>& g, int w, int h) {   // each word and where it is
  struct Box { float x, y, w, h; }; using At = HRESULT(STDMETHODCALLTYPE*)(V, UINT32, V*); using Num = HRESULT(STDMETHODCALLTYPE*)(V, UINT32*); std::vector<feed::Word> o; Com<IUnknown> res, lines; if (!look(g, w, h, res) || FAILED(slot<Get>(res.p, 6)(res.p, (V*)&lines)) || !lines) return o; UINT32 n = 0; slot<Num>(lines.p, 7)(lines.p, &n);
  for (UINT32 i = 0; i < n; i++) { Com<IUnknown> line, ws; if (FAILED(slot<At>(lines.p, 6)(lines.p, i, (V*)&line)) || !line || FAILED(slot<Get>(line.p, 6)(line.p, (V*)&ws)) || !ws) continue; UINT32 m = 0; slot<Num>(ws.p, 7)(ws.p, &m); for (UINT32 k = 0; k < m; k++) { Com<IUnknown> q; Box b = {}; HSTRING t = nullptr; if (FAILED(slot<At>(ws.p, 6)(ws.p, k, (V*)&q)) || !q) continue; slot<HRESULT(STDMETHODCALLTYPE*)(V, Box*)>(q.p, 6)(q.p, &b); slot<HRESULT(STDMETHODCALLTYPE*)(V, HSTRING*)>(q.p, 7)(q.p, &t); o.push_back({take(t), b.x, b.y, b.w, b.h}); } } return o;
}
}
