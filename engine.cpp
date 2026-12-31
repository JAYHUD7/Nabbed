#include "loud.h"
#include <set>
#include "nabbed.h"
#include <initguid.h>
#include <d3d11_4.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <mftransform.h>
#include <codecapi.h>
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <avrt.h>
#include <tlhelp32.h>
#include <wincodec.h>
#include "react.h"
#include "audio.h"
#include "words.h"
#include "games.h"
#include "pace.h"
#include <functiondiscoverykeys_devpkey.h>

int64_t now100() { static LARGE_INTEGER f = []{ LARGE_INTEGER x; QueryPerformanceFrequency(&x); return x; }(); LARGE_INTEGER c; QueryPerformanceCounter(&c); return c.QuadPart / f.QuadPart * 10000000 + c.QuadPart % f.QuadPart * 10000000 / f.QuadPart; }

#ifdef _MSC_VER
#include <icodecapi.h>
struct __declspec(uuid("C02216F6-8C67-4B5B-9D00-D008E73E0064")) IMeter;
#endif
struct IMeter : IUnknown { virtual HRESULT STDMETHODCALLTYPE GetPeakValue(float*) = 0; };   // IAudioMeterInformation
__CRT_UUID_DECL(IMeter, 0xC02216F6, 0x8C67, 0x4B5B, 0x9D, 0x00, 0xD0, 0x08, 0xE7, 0x3E, 0x00, 0x64)
#include "wgc.h"
namespace engine {
std::atomic<bool> paused{false}, active{false}, software{false}, guarded{false}, adminGame{false}; std::atomic<int> saved{0}; static std::atomic<int64_t> lastSave{0}; std::atomic<int> screenHz{0}; static std::atomic<int> profile{-1}; int playing() { return active ? int(profile) : -1; } static std::map<std::string, int> trg; static std::wstring tini() { return dataDir() + L"\\triggers.ini"; }
int triggers(const std::string& g);
static std::mutex gm; static std::map<std::wstring, bool> gl; static std::wstring gini() { return dataDir() + L"\\games.ini"; }
std::map<std::wstring, bool> games() { std::lock_guard<std::mutex> l(gm); return gl; }
void setGame(const std::wstring& g, bool on) { { std::lock_guard<std::mutex> l(gm); gl[g] = on; } WritePrivateProfileStringW(L"games", g.c_str(), on ? L"1" : L"0", gini().c_str()); }
void loadGames() { std::vector<wchar_t> b(32768); DWORD n = GetPrivateProfileSectionW(L"games", b.data(), 32768, gini().c_str()); std::lock_guard<std::mutex> l(gm); for (size_t i = 0; i < n;) { std::wstring s = &b[i]; i += s.size() + 1; size_t q = s.rfind(L'='); if (q != std::wstring::npos) gl[s.substr(0, q)] = s.substr(q + 1) != L"0"; } }
static int stored(const std::string& g) { std::lock_guard<std::mutex> l(gm); auto i = trg.find(g); if (i != trg.end()) return i->second; return trg[g] = int(GetPrivateProfileIntW(L"triggers", std::wstring(g.begin(), g.end()).c_str(), -1, tini().c_str())); }   // -1: never set
int triggers(const std::string& g) { return std::max(0, stored(g)); }
static bool allowed(const std::wstring& g) { { std::lock_guard<std::mutex> l(gm); auto i = gl.find(g); if (i != gl.end()) return i->second; } setGame(g, true); return true; } static std::atomic<bool> quit{false};
static std::mutex mx; static std::deque<Pkt> ring; static Bytes hdr; static int vw, vh, vf; static std::atomic<bool> isAway{false}; static int isCodec; static std::wstring gameName;
static double kept();
static std::thread vth, ath, mth, fth;
std::wstring game() { std::lock_guard<std::mutex> l(mx); return gameName; }
bool anyAuto(); static int keepSecs() { return std::max(cfg.seconds, 15) + 2 + (anyAuto() ? 50 : 0); } double memory() { return (bitrateOf(cfg) / 8. + 192000) * keepSecs(); } static std::atomic<int> feedGen{0}; static std::atomic<bool> desk{false}; static void keepPacket(const Pkt&);   // feedGen: changes whenever the stream of pictures is no longer the same one   // auto clips need room to look back
static Settings picOf() { Settings z; z.quality = cfg.quality; z.res = cfg.res; z.fps = cfg.fps; z.av1 = cfg.av1; return z; }   // just the picture settings, without copying strings another thread may be changing
static void push(Pkt p) {
  std::lock_guard<std::mutex> l(mx); if (!ring.empty()) { int64_t d = p.t - ring.back().t; if (d <= 0) d = 1; p.a = ring.back().a + (d < 50000000 ? d : 1000000); } keepPacket(p); ring.push_back(std::move(p)); int64_t lim = ring.back().a - keepSecs() * 10000000ll;
  while (ring.size() > 1) { size_t k = 1; while (k < ring.size() && !ring[k].key) k++; if (k >= ring.size() || ring[k].a > lim) break; ring.erase(ring.begin(), ring.begin() + k); }
}
static void clearRing() { std::lock_guard<std::mutex> l(mx); ring.clear(); ring.shrink_to_fit(); }

// ---------- audio: a fixed-size ring placed on the same clock as the video ----------
static Audio sys, micr;

static const WAVEFORMATEX kFmt = {WAVE_FORMAT_PCM, 2, 48000, 192000, 4, 16, 0};
struct Activated : IActivateAudioInterfaceCompletionHandler, IAgileObject {     // asks Windows for "everything except Nabbed"
  LONG r = 1; HANDLE ev = CreateEventW(0, 1, 0, 0); virtual ~Activated() { CloseHandle(ev); }
  STDMETHODIMP QueryInterface(REFIID i, void** o) override {
    if (i == __uuidof(IUnknown) || i == __uuidof(IActivateAudioInterfaceCompletionHandler)) *o = static_cast<IActivateAudioInterfaceCompletionHandler*>(this);
    else if (i == __uuidof(IAgileObject)) *o = static_cast<IAgileObject*>(this); else { *o = nullptr; return E_NOINTERFACE; } AddRef(); return S_OK; }
  STDMETHODIMP_(ULONG) AddRef() override { return InterlockedIncrement(&r); }
  STDMETHODIMP_(ULONG) Release() override { LONG n = InterlockedDecrement(&r); if (!n) delete this; return n; }
  STDMETHODIMP ActivateCompleted(IActivateAudioInterfaceAsyncOperation*) override { SetEvent(ev); return S_OK; }
};
static bool openProcess(Com<IAudioClient>& ac, DWORD pid, int mode) {
  struct P { int type; DWORD pid; int mode; } prm = {1, pid, mode};           // mode 0: only this app, 1: everything except it
  PROPVARIANT pv; PropVariantInit(&pv); pv.vt = VT_BLOB; pv.blob.cbSize = sizeof prm; pv.blob.pBlobData = (BYTE*)&prm;
  typedef HRESULT(WINAPI * Fn)(LPCWSTR, REFIID, PROPVARIANT*, IActivateAudioInterfaceCompletionHandler*, IActivateAudioInterfaceAsyncOperation**);
  auto fn = (Fn)(void*)GetProcAddress(LoadLibraryW(L"mmdevapi.dll"), "ActivateAudioInterfaceAsync"); if (!fn) return false;
  auto* h = new Activated; Com<IActivateAudioInterfaceAsyncOperation> op; bool ok = false;
  if (SUCCEEDED(fn(L"VAD\\Process_Loopback", __uuidof(IAudioClient), &pv, h, &op)) && WaitForSingleObject(h->ev, 3000) == WAIT_OBJECT_0) {
    HRESULT hr = E_FAIL; Com<IUnknown> u; if (SUCCEEDED(op->GetActivateResult(&hr, &u)) && SUCCEEDED(hr) && u) ok = SUCCEEDED(u.as(ac)); }
  h->Release();
  if (ok && FAILED(ac->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, 5000000, 0, &kFmt, nullptr))) { ac.reset(); ok = false; }
  return ok;
}
static DWORD voiceApp() {                                 // the voice chat app's main process, found by name
  HANDLE s = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0); if (s == INVALID_HANDLE_VALUE) return 0; PROCESSENTRY32W e = {sizeof e}; std::map<DWORD, DWORD> v;
  static const wchar_t* n[] = {L"Discord.exe", L"DiscordPTB.exe", L"DiscordCanary.exe", L"Ember.exe", L"ts3client_win64.exe", L"TeamSpeak.exe"}; for (BOOL k = Process32FirstW(s, &e); k; k = Process32NextW(s, &e)) for (auto x : n) if (!lstrcmpiW(x, e.szExeFile)) v[e.th32ProcessID] = e.th32ParentProcessID;
  CloseHandle(s); for (auto& x : v) if (!v.count(x.second)) return x.first; return 0;
}
// ---------- moments: each one claims its own stretch of time. Close ones share a clip, far ones never push each other out ----------
static std::mutex wm;   // guards the word rules and the per-game settings in cfg
using Marks = std::vector<std::pair<int64_t, std::wstring>>; static std::atomic<int64_t> session{0};   // which run of the game a clip came from
struct Span { int64_t from, to; std::wstring name; int rank; Marks marks; int64_t latest = 0; }; static std::mutex sm; static std::deque<Span> spans;
static Loudness loud;   // how busy the game sounds. When the action was already going, a moment's clip starts where it began; while it goes on, the clip keeps rolling
void moment(const std::wstring& name, double wait, double back) {
  if (!active || isAway || desk) return; const int64_t t = now100(); int tail = cfg.tail; { const int g = profile; if (g >= 0) { std::lock_guard<std::mutex> l(wm); auto i = cfg.tails.find(kGames[g].id); if (i != cfg.tails.end()) tail = i->second; } } const double after = wait ? wait : tail, before = std::max({back, std::min(cfg.seconds, 60) - after, 5.}); const int64_t room = int64_t(std::min(kept(), double(std::clamp(cfg.seconds, 15, 60) + 40)) * 1e7); int64_t from = t - int64_t(before * 1e7), to = t + int64_t(after * 1e7); from = loud.startOf(t, from, room); const int rank = int(before * 10) + (wait ? 1000 : 0); const int64_t most = (std::clamp(cfg.seconds, 15, 60) + 40) * 10000000ll;
  logf("moment: %ls", name.c_str()); std::lock_guard<std::mutex> l(sm); if (!spans.empty()) { Span& s = spans.back(); int64_t f = std::min(s.from, from), e = std::max(s.to, to); if (t <= s.to + 60000000 && e - f <= most) { s.from = f; s.to = e; s.latest = std::max(s.latest, e + 150000000); s.marks.push_back({t, name}); if (rank >= s.rank) s.name = name, s.rank = rank; return; } from = std::max(from, std::min(s.to, t - 50000000)); } spans.push_back({from, to, name, rank, {{t, name}}, to + 150000000});
}
static void reacted(const wchar_t* why) { static std::atomic<int64_t> last{0}; int64_t t = now100(); if (t - last < 200000000) return; last = t; moment(why); }
static bool enqueue(std::shared_ptr<Snap> given, int64_t from, int64_t to, const std::wstring& why, bool automatic, const Marks& marks = {});
static void dueMoments() { for (;;) { Span s; { std::lock_guard<std::mutex> l(sm); if (spans.empty() || now100() < spans.front().to + 3000000) return; Span& f = spans.front(); const bool last = spans.size() == 1; const int64_t most = (std::clamp(cfg.seconds, 15, 60) + 40) * 10000000ll; if (loud.keepRolling(f.from, f.to, f.latest, most)) { f.to += 20000000; return; } if (last && now100() < f.to + 60000000) return; s = f; spans.pop_front(); } enqueue(nullptr, s.from, s.to, s.name, true, s.marks); } }
// ---------- words on screen: a small grey copy of the picture about once a second, read by Windows' offline text reader ----------
static std::vector<Rule> rules; static std::atomic<bool> reading{false}; std::atomic<bool> noReader{false}; static std::vector<uint8_t> grey; static int gw_, gh_; static std::atomic<bool> greyNew{false}; static std::atomic<int> every{700}; static HANDLE greyEv; static std::thread wth;
static std::atomic<bool> middle{false};                   // known games only need the middle of the screen, which is quicker to read
bool chosen(const std::string& id) { return stored(id) >= 0; }   // has the player set this game up, or turned it off? until then the general words apply
static std::wstring nameOf(int g) { if (g >= 0 && g < kGameCount) { auto i = cfg.names.find(kGames[g].id); if (i != cfg.names.end() && !i->second.empty()) return i->second; } return cfg.me; }   // call with wm held
static void reRule() { int g = profile; std::vector<Rule> r; bool full = false; std::lock_guard<std::mutex> l(wm); if (g >= 0 && chosen(kGames[g].id)) { const std::wstring me = nameOf(g); r = makeRules(0, cfg.words, me); full = !r.empty(); int on = kGames[g].feed ? 0 : triggers(kGames[g].id); for (int i = 0; i < trigCount(kGames[g]); i++) if (on >> i & 1) { const Trig& t = kGames[g].t[i]; full |= t.mine; for (auto& w : splitBy(t.words, L'|')) { std::wstring nm = w.substr(0, w.find(L'+')); r.push_back({t.mine && !me.empty() ? w + L"+" + me : w, nm, t.wait}); } } } else { r = makeRules(cfg.packs, cfg.words, nameOf(g)); full = true; } if (g >= 0) { auto o = cfg.own.find(kGames[g].id); if (o != cfg.own.end() && !o->second.empty()) { auto extra = makeRules(0, o->second, nameOf(g)); r.insert(r.end(), extra.begin(), extra.end()); full |= !extra.empty(); } }
  rules = r; middle = !full; reading = !r.empty(); }
void setTriggers(const std::string& g, int mask) { { std::lock_guard<std::mutex> l(gm); trg[g] = mask; } WritePrivateProfileStringW(L"triggers", std::wstring(g.begin(), g.end()).c_str(), std::to_wstring(mask).c_str(), tini().c_str()); reRule(); }
std::wstring nameIn(int g) { std::lock_guard<std::mutex> l(wm); return nameOf(g); }
void setTail(const std::string& game, int secs) { std::lock_guard<std::mutex> l(wm); if (secs <= 0) cfg.tails.erase(game); else cfg.tails[game] = secs; }
void setOwn(const std::string& game, const std::wstring& words) { { std::lock_guard<std::mutex> l(wm); if (words.empty()) cfg.own.erase(game); else cfg.own[game] = words; } reRule(); }
void setName(const std::string& game, const std::wstring& name) { { std::lock_guard<std::mutex> l(wm); if (name.empty()) cfg.names.erase(game); else cfg.names[game] = name; } reRule(); }
void setWords(const std::wstring& w, const std::wstring& me) { { std::lock_guard<std::mutex> l(wm); cfg.words = w; cfg.me = me; } reRule(); }
bool anyAuto() { int g = profile; return cfg.autoMe || cfg.autoFriends || cfg.autoGame || reading || (g >= 0 && triggers(kGames[g].id)); }
static void screenSays(const std::wstring& s) { static Watch w; if (replay::showing()) return; std::wstring n; double wait = 0; { std::lock_guard<std::mutex> l(wm); if (const Rule* r = w.see(rules, s)) n = r->name, wait = r->wait; } if (!n.empty()) moment(n, wait); }
static void offer(const BYTE* y, int pitch, int w, int h) { if (greyNew) return; if (middle) { int x0 = w / 6, y0 = h / 12; y += size_t(y0) * pitch + x0; w -= x0 * 2; h -= y0 * 3; } int f = (w + 1919) / 1920; { std::lock_guard<std::mutex> l(wm); gw_ = w / f; gh_ = h / f; grey.resize(size_t(gw_) * gh_); if (f == 1) for (int j = 0; j < gh_; j++) memcpy(&grey[size_t(j) * gw_], y + size_t(j) * pitch, gw_); else for (int j = 0; j < gh_; j++) for (int i = 0; i < gw_; i++) grey[size_t(j) * gw_ + i] = (y[size_t(j) * f * pitch + i * f] + y[(size_t(j) * f + 1) * pitch + i * f + 1]) / 2; } greyNew = true; SetEvent(greyEv); }
static void wordThread() { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST); std::vector<uint8_t> g; int n = 0; while (!quit) { if (WaitForSingleObject(greyEv, 500) != WAIT_OBJECT_0 || !greyNew) continue; int w, h; { std::lock_guard<std::mutex> l(wm); g = grey; w = gw_; h = gh_; } if (!ocr::ready()) { noReader = true; Sleep(2000); greyNew = false; continue; } int64_t t = now100(); std::wstring s = ocr::read(g, w, h); int ms = int((now100() - t) / 10000); every = std::clamp(ms * 5, middle ? 350 : 600, 2000); if (n++ < 1) logf("reading the screen takes %d ms, checking every %d ms", ms, int(every)); screenSays(s); greyNew = false; } }
static void friendsThread() {                            // listens to voice chat for loudness only, keeps none of it
  CoInitializeEx(nullptr, COINIT_MULTITHREADED); std::vector<int16_t> z;
  while (!quit) { if (!active || !cfg.autoFriends) { Sleep(500); continue; } Com<IAudioClient> ac; Com<IAudioCaptureClient> cc; DWORD pid = voiceApp(); if (!pid || !openProcess(ac, pid, 0) || FAILED(ac->GetService(__uuidof(IAudioCaptureClient), (void**)&cc)) || FAILED(ac->Start())) { for (int i = 0; i < 20 && !quit; i++) Sleep(500); continue; }
    React re; HANDLE p = OpenProcess(SYNCHRONIZE, FALSE, pid); HRESULT hr = S_OK; while (!quit && active && cfg.autoFriends && SUCCEEDED(hr) && !(p && WaitForSingleObject(p, 0) == WAIT_OBJECT_0)) { Sleep(60); UINT32 n = 0; while (SUCCEEDED(hr = cc->GetNextPacketSize(&n)) && n) { BYTE* d; DWORD fl; if (FAILED(hr = cc->GetBuffer(&d, &n, &fl, nullptr, nullptr))) break; if (re.feed((fl & AUDCLNT_BUFFERFLAGS_SILENT) ? nullptr : (int16_t*)d, n, cfg.picky)) reacted(L"Friends got loud"); cc->ReleaseBuffer(n); } }
    ac->Stop(); if (p) CloseHandle(p); } CoUninitialize();
}
// ---------- which sound to record: what you hear, taken once, from the device your headset is on ----------
struct Out { std::wstring id, name; bool mixer = false; float peak = 0; };
static bool isMixer(const std::wstring& n) { for (auto x : {L"Sonar", L"VoiceMeeter", L"Voicemeeter", L"VB-Audio", L"CABLE", L"Wave Link", L"Elgato Virtual", L"Virtual", L"GoXLR", L"NVIDIA Broadcast", L"Nahimic", L"Steam Streaming"}) if (StrStrIW(n.c_str(), x)) return true; return false; }
static std::vector<Out> outs(std::wstring* def, EDataFlow way = eRender) {
  std::vector<Out> v; Com<IMMDeviceEnumerator> en; Com<IMMDeviceCollection> c; if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&en))) return v; Com<IMMDevice> d; wchar_t* s; if (def && SUCCEEDED(en->GetDefaultAudioEndpoint(eRender, eConsole, &d)) && SUCCEEDED(d->GetId(&s))) { *def = s; CoTaskMemFree(s); }
  UINT n = 0; if (FAILED(en->EnumAudioEndpoints(way, DEVICE_STATE_ACTIVE, &c))) return v; c->GetCount(&n);
  for (UINT i = 0; i < n; i++) { if (FAILED(c->Item(i, &d)) || FAILED(d->GetId(&s))) continue; Out o; o.id = s; CoTaskMemFree(s); Com<IPropertyStore> p; PROPVARIANT pv; PropVariantInit(&pv); if (SUCCEEDED(d->OpenPropertyStore(STGM_READ, &p)) && SUCCEEDED(p->GetValue(PKEY_Device_FriendlyName, &pv)) && pv.vt == VT_LPWSTR) o.name = pv.pwszVal; PropVariantClear(&pv); o.mixer = isMixer(o.name); Com<IMeter> m; if (SUCCEEDED(d->Activate(__uuidof(IMeter), CLSCTX_ALL, nullptr, (void**)&m))) m->GetPeakValue(&o.peak); v.push_back(o); }
  return v;
}
static std::mutex nm; static std::wstring srcName; void setSound(const std::wstring& s) { std::lock_guard<std::mutex> l(nm); cfg.sound = s; } static std::wstring picked() { std::lock_guard<std::mutex> l(nm); return cfg.sound; } std::wstring soundName() { std::lock_guard<std::mutex> l(nm); return srcName; }
std::vector<std::pair<std::wstring, std::wstring>> soundOutputs() { std::vector<std::pair<std::wstring, std::wstring>> r; for (auto& o : outs(nullptr)) r.push_back({o.id, o.name}); return r; }
static std::wstring chooseOut(const std::wstring& current) {     // with a mixer in between, the real headset carries the finished mix exactly once
  std::wstring def; auto v = outs(&def); auto find = [&](const std::wstring& id) -> Out* { for (auto& o : v) if (o.id == id) return &o; return nullptr; }; const std::wstring pick = picked(); Out* p = pick.empty() ? nullptr : find(pick);
  if (!p) { p = find(def); if (p && p->mixer) { Out* best = nullptr; for (auto& o : v) if (!o.mixer && (!best || o.peak > best->peak)) best = &o; Out* cur = find(current); if (cur && !cur->mixer && (!best || best->peak < .001f || cur->peak > .0001f)) best = cur; if (best) p = best; } }
  if (!p) return def; std::lock_guard<std::mutex> l(nm); srcName = p->name; return p->id;
}
std::vector<std::pair<std::wstring, std::wstring>> micInputs() { std::vector<std::pair<std::wstring, std::wstring>> r; for (auto& o : outs(nullptr, eCapture)) r.push_back({o.id, o.name}); return r; } void setMic(const std::wstring& s) { std::lock_guard<std::mutex> l(nm); cfg.micId = s; } static std::wstring pickedMic() { std::lock_guard<std::mutex> l(nm); return cfg.micId; }
static bool micWanted() { return cfg.mic || cfg.autoMe; }
static std::atomic<bool> recBusy{false}; static bool listening() { return active || recBusy; }   // recBusy: a recording still has its last moments to write, so the sound has to stay
static void audioThread(Audio* a, bool mic) {
  CoInitializeEx(nullptr, COINIT_MULTITHREADED); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL); std::wstring id; std::vector<int16_t> got; const bool testIn = !mic && getenv("NABBED_PCM");
  while (!quit) {
    if (!listening() || (mic && !micWanted())) { if (a->cap && !recBusy) a->reset(0); Sleep(200); continue; } const int room = keepSecs() + 30;
    Com<IAudioClient> ac; Com<IMMDeviceEnumerator> en; Com<IMMDevice> d; bool ok = false; HRESULT why = E_FAIL; DWORD leftOut = 0, seenVoice = 0;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void**)&en))) { const std::wstring want = mic ? pickedMic() : L""; if (mic) { if (want.empty() || FAILED(en->GetDevice(want.c_str(), &d)) || !d) en->GetDefaultAudioEndpoint(eCapture, eConsole, &d); } else { id = chooseOut(id); if (testIn) en->GetDefaultAudioEndpoint(eCapture, eConsole, &d); else if (!id.empty()) en->GetDevice(id.c_str(), &d); }
      if (!mic && !testIn && !cfg.voiceClips && (leftOut = seenVoice = voiceApp()) && openProcess(ac, leftOut, 1)) ok = true;   // everything you hear except the voice chat app
      else if (leftOut = 0, d && SUCCEEDED(why = d->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void**)&ac))) ok = SUCCEEDED(why = ac->Initialize(AUDCLNT_SHAREMODE_SHARED, (mic || testIn ? 0 : AUDCLNT_STREAMFLAGS_LOOPBACK) | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, 10000000, 0, &kFmt, nullptr)); }
    Com<IAudioCaptureClient> cc; if (!ok || FAILED(ac->GetService(__uuidof(IAudioCaptureClient), (void**)&cc)) || FAILED(ac->Start())) { logf("%s unavailable: %08lx, device found: %d", mic ? "microphone" : "sound", why, d.p != nullptr); Sleep(3000); continue; }
    if (a->cap < room * 48000ll) a->reset(room); HRESULT hr = S_OK; const std::wstring mine = mic ? pickedMic() : L""; React re; int lost = 0; int64_t look = now100(); std::wstring chosen = picked(); logf("%s: %ls%s", mic ? "microphone on" : "recording sound from", mic ? L"" : soundName().c_str(), leftOut ? " without voice chat" : "");
    while (!quit && listening() && SUCCEEDED(hr) && (!mic || micWanted())) {
      Sleep(40); UINT32 n = 0; got.clear();
      while (SUCCEEDED(hr = cc->GetNextPacketSize(&n)) && n) { BYTE* p; DWORD fl; if (FAILED(hr = cc->GetBuffer(&p, &n, &fl, nullptr, nullptr))) break; if (fl & AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY) lost++; size_t at = got.size(); got.resize(at + n * 2); if (!(fl & AUDCLNT_BUFFERFLAGS_SILENT)) memcpy(&got[at], p, n * 4); cc->ReleaseBuffer(n); }
      if (!got.empty()) { int k = int(got.size() / 2); a->put(now100(), got.data(), k); if (mic && cfg.autoMe && re.feed(got.data(), k, cfg.picky)) reacted(L"You got loud"); if (!mic && cfg.autoGame && re.feed(got.data(), k, cfg.picky)) reacted(L"Loud moment"); if (!mic) loud.hear(got.data(), k, now100()); }
      if (a->cap < (keepSecs() + 20) * 48000ll || (mic && mine != pickedMic())) break;   // longer clips were asked for, or another microphone
      if (!mic && now100() - look > 20000000) { look = now100(); std::wstring want = chooseOut(id); if (want != id || chosen != picked()) break; if (cfg.voiceClips ? leftOut != 0 : voiceApp() != seenVoice) break; }          // headset switched, or a different source picked
    }
    ac->Stop(); logf("%s stopped, %d gaps, %d dropouts", mic ? "microphone" : "sound", a->gaps, lost);
  }
  CoUninitialize();
}

// ---------- which window is a game? Only the public window title bar/path is looked at, never game memory ----------
static std::wstring lower(std::wstring s) { for (auto& c : s) c = towlower(c); return s; }
static bool findGame(HWND& w, HMONITOR& mon, std::wstring& name) {
  w = GetForegroundWindow(); if (!w || IsIconic(w) || !IsWindowVisible(w)) return false;
  DWORD pid = 0; GetWindowThreadProcessId(w, &pid); if (pid == GetCurrentProcessId()) return false;
  HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); wchar_t buf[1024] = L""; DWORD n = 1024; if (p) { QueryFullProcessImageNameW(p, 0, buf, &n); CloseHandle(p); } if (!buf[0]) return false;
  std::wstring path = buf, exe = PathFindFileNameW(buf), le = lower(exe), lp = lower(path);
  static const wchar_t* no[] = {L"explorer.exe", L"searchhost.exe", L"shellexperiencehost.exe", L"startmenuexperiencehost.exe", L"lockapp.exe", L"applicationframehost.exe", L"chrome.exe", L"msedge.exe", L"firefox.exe", L"brave.exe", L"opera.exe", L"opera_gx.exe", L"vivaldi.exe", L"arc.exe", L"zen.exe", L"vlc.exe", L"mpv.exe", L"mpc-hc64.exe", L"mpc-be64.exe", L"potplayermini64.exe", L"microsoft.media.player.exe", L"video.ui.exe", L"netflix.exe", L"powerpnt.exe", L"mstsc.exe", L"vmconnect.exe", L"obs64.exe", L"discord.exe", L"steam.exe", L"steamwebhelper.exe", L"epicgameslauncher.exe", L"wallpaper64.exe", L"wallpaper32.exe", L"photos.exe", L"teams.exe", L"ms-teams.exe", L"zoom.exe", L"spotify.exe", L"code.exe", L"windowsterminal.exe", L"parsecd.exe", L"moonlight.exe"};
  for (auto x : no) if (le == x) return false;
  if (!cfg.ignore.empty() && (L"," + lower(cfg.ignore) + L",").find(L"," + le + L",") != std::wstring::npos) return false;
  mon = MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST); MONITORINFO mi = {sizeof mi}; GetMonitorInfoW(mon, &mi); RECT r; GetWindowRect(w, &r);
  if (r.left > mi.rcMonitor.left || r.top > mi.rcMonitor.top || r.right < mi.rcMonitor.right || r.bottom < mi.rcMonitor.bottom) return false;   // full screen or borderless only
  if ((GetWindowLongW(w, GWL_STYLE) & WS_CAPTION) == WS_CAPTION && IsZoomed(w)) return false;
  name = exe.substr(0, exe.rfind(L'.')); size_t a = lp.find(L"\\steamapps\\common\\");
  if (a != std::wstring::npos) { a += 18; name = path.substr(a, path.find(L'\\', a) - a); }
  else { DWORD z, sz = GetFileVersionInfoSizeW(buf, &z); if (sz) { std::vector<BYTE> v(sz); struct LC { WORD l, c; }* t; UINT u; wchar_t* s;
      if (GetFileVersionInfoW(buf, 0, sz, v.data()) && VerQueryValueW(v.data(), L"\\VarFileInfo\\Translation", (void**)&t, &u) && u >= 4) { wchar_t q[80]; swprintf(q, 80, L"\\StringFileInfo\\%04x%04x\\ProductName", t->l, t->c); if (VerQueryValueW(v.data(), q, (void**)&s, &u) && u > 2 && u < 60) name = s; } } }
  for (auto& c : name) if (wcschr(L"<>:\"/\\|?*", c) || c < 32) c = L' ';
  while (!name.empty() && (name.back() == L' ' || name.back() == L'.')) name.pop_back(); if (name.empty()) name = L"Game"; return true;
}

// Anti-cheat check. Reads the game's folder names and the state of known services; it never opens or inspects the game itself.
static bool hasAntiCheat(HWND w) {
  DWORD pid = 0; GetWindowThreadProcessId(w, &pid); wchar_t buf[1024] = L""; DWORD n = 1024; HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (p) { QueryFullProcessImageNameW(p, 0, buf, &n); CloseHandle(p); } if (!buf[0]) return true;
  static const wchar_t* names[] = {L"valorant", L"cs2", L"csgo", L"cod", L"fortnite", L"r5apex", L"rainbowsix", L"league of legends", L"overwatch", L"pubg", L"tslgame", L"rustclient", L"escapefromtarkov", L"marvel-win64", L"bf6", L"bf2042", L"eafc", L"fc2", L"gta5", L"robloxplayer", L"deltaforce", L"destiny2", L"genshinimpact", L"faceit", L"dayz", L"deadbydaylight", L"rocketleague", L"thefinals", L"discovery", L"arcraiders", L"pioneergame", L"dota2", L"deadlock", L"halo"};
  std::wstring e = lower(PathFindFileNameW(buf)); for (auto x : names) if (e.rfind(x, 0) == 0) return true;
  static const wchar_t* marks[] = {L"EasyAntiCheat", L"BattlEye", L"EAAntiCheat.GameServiceLauncher.exe", L"EAAntiCheat.Installer.exe", L"start_protected_game.exe", L"AntiCheatExpert", L"GameGuard", L"XignCode", L"equ8_conf.json", L"PunkBuster", L"nProtect"};
  std::wstring d = buf; for (int up = 0; up < 5; up++) { size_t k = d.rfind(L'\\'); if (k == std::wstring::npos || k < 4) break; d.resize(k); std::wstring leaf = lower(PathFindFileNameW(d.c_str())); if (leaf == L"common" || leaf == L"program files" || leaf == L"program files (x86)" || leaf == L"games" || leaf == L"epic games") break; for (auto m : marks) if (PathFileExistsW((d + L"\\" + m).c_str())) return true; }
  static const wchar_t* sv[] = {L"EasyAntiCheat", L"EasyAntiCheat_EOS", L"BEService", L"vgc", L"FACEITService", L"EAAntiCheatService", L"AntiCheatExpert Service"}; bool on = false; SC_HANDLE m = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
  if (m) { for (auto x : sv) { SC_HANDLE h = OpenServiceW(m, x, SERVICE_QUERY_STATUS); if (h) { SERVICE_STATUS st = {}; if (QueryServiceStatus(h, &st) && st.dwCurrentState != SERVICE_STOPPED) on = true; CloseServiceHandle(h); } } CloseServiceHandle(m); } return on;
}

// Windows hides key presses in an administrator's window from normal apps, so Nabbed has to know.
static bool runsAsAdmin(HWND w) {
  auto up = [](HANDLE p) { HANDLE t; if (!OpenProcessToken(p, TOKEN_QUERY, &t)) return GetLastError() == ERROR_ACCESS_DENIED; TOKEN_ELEVATION e = {}; DWORD n; GetTokenInformation(t, TokenElevation, &e, sizeof e, &n); CloseHandle(t); return e.TokenIsElevated != 0; };
  if (up(GetCurrentProcess())) return false; DWORD pid = 0; GetWindowThreadProcessId(w, &pid); HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid); if (!p) return false; bool r = up(p); CloseHandle(p); return r;
}

#include "record.h"
// ---------- encoder: the graphics card's own video block, with Windows' software one as a last resort ----------
struct Encoder {
  void (*sink)(Pkt) = nullptr;             // where finished pictures go; nothing set means the game's ring
  LUID luid = {}; bool onCard = false;   // the graphics card that shows the screen: with two (say a built-in Radeon and an NVIDIA card), use the encoder on this one
  Com<IMFTransform> t; Com<IMFMediaEventGenerator> ev; Com<ICodecAPI> api; bool async = false, hw = false; int codec = 0; DWORD in = 0, out = 0; int w, h, fps, need = 0; int64_t lastKey = 0, asked = 0; std::atomic<int> outs{0}; std::deque<std::pair<int64_t, float>> tags; Bytes seq; Com<IMFMediaType> ot;
  static void setU(ICodecAPI* a, const GUID& g, ULONG v) { if (!a) return; VARIANT x; VariantInit(&x); x.vt = VT_UI4; x.ulVal = v; a->SetValue(&g, &x); }
  bool setup(IMFDXGIDeviceManager* mgr, int br) {
    Com<IMFAttributes> at; t->GetAttributes(&at); UINT32 as = 0; if (at) { at->GetUINT32(MF_TRANSFORM_ASYNC, &as); if (as) at->SetUINT32(MF_TRANSFORM_ASYNC_UNLOCK, 1); if (hw) at->SetUINT32(MF_LOW_LATENCY, 1); } async = as;
    if (hw && FAILED(t->ProcessMessage(MFT_MESSAGE_SET_D3D_MANAGER, (ULONG_PTR)mgr))) return false;
    if (FAILED(t->GetStreamIDs(1, &in, 1, &out))) in = out = 0;
    { static const GUID g = {0x901db4c7, 0x31ce, 0x41a2, {0x85, 0xdc, 0x8f, 0xa0, 0xbf, 0x41, 0xb8, 0xda}}; t->QueryInterface(g, (void**)&api); } setU(api, CODECAPI_AVEncCommonRateControlMode, eAVEncCommonRateControlMode_PeakConstrainedVBR); setU(api, CODECAPI_AVEncCommonMeanBitRate, br); setU(api, CODECAPI_AVEncCommonMaxBitRate, br * 3 / 2);
    setU(api, CODECAPI_AVEncMPVGOPSize, fps); setU(api, CODECAPI_AVEncMPVDefaultBPictureCount, 0);
    MFCreateMediaType(&ot); ot->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video); ot->SetGUID(MF_MT_SUBTYPE, codec ? MFVideoFormat_AV1 : MFVideoFormat_H264); ot->SetUINT32(MF_MT_AVG_BITRATE, br);
    ot->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive); ot->SetUINT32(MF_MT_MAX_KEYFRAME_SPACING, fps); if (!codec) ot->SetUINT32(MF_MT_MPEG2_PROFILE, 100);
    Com<IMFMediaType> it; MFCreateMediaType(&it); it->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video); it->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12); it->SetUINT32(MF_MT_INTERLACE_MODE, MFVideoInterlace_Progressive);
    for (IMFMediaType* m : {ot.p, it.p}) { MFSetAttributeSize(m, MF_MT_FRAME_SIZE, w, h); MFSetAttributeRatio(m, MF_MT_FRAME_RATE, fps, 1); MFSetAttributeRatio(m, MF_MT_PIXEL_ASPECT_RATIO, 1, 1); m->SetUINT32(MF_MT_VIDEO_PRIMARIES, 2); m->SetUINT32(MF_MT_TRANSFER_FUNCTION, 5); m->SetUINT32(MF_MT_YUV_MATRIX, 1); m->SetUINT32(MF_MT_VIDEO_NOMINAL_RANGE, 2); }
    if (FAILED(t->SetOutputType(out, ot, 0))) { if (codec) return false; ot->SetUINT32(MF_MT_MPEG2_PROFILE, 77); if (FAILED(t->SetOutputType(out, ot, 0))) return false; }
    if (FAILED(t->SetInputType(in, it, 0))) return false;
    setU(api, CODECAPI_AVEncMPVGOPSize, fps); header(); if (async && FAILED(t.as(ev))) return false;
    t->ProcessMessage(MFT_MESSAGE_COMMAND_FLUSH, 0); t->ProcessMessage(MFT_MESSAGE_NOTIFY_BEGIN_STREAMING, 0); t->ProcessMessage(MFT_MESSAGE_NOTIFY_START_OF_STREAM, 0); return true;
  }
  void header() { Com<IMFMediaType> c; UINT32 n = 0; if (SUCCEEDED(t->GetOutputCurrentType(out, &c)) && SUCCEEDED(c->GetBlobSize(MF_MT_MPEG_SEQUENCE_HEADER, &n)) && n) { seq.resize(n); c->GetBlob(MF_MT_MPEG_SEQUENCE_HEADER, seq.data(), n, nullptr); } }
  bool open(IMFDXGIDeviceManager* mgr, int W, int H, int F, int br, int cd, bool wantHw) {
    w = W; h = H; fps = F; codec = cd; hw = wantHw; MFT_REGISTER_TYPE_INFO o = {MFMediaType_Video, cd ? MFVideoFormat_AV1 : MFVideoFormat_H264}; IMFActivate** v = nullptr; UINT32 n = 0;
    const UINT32 fl = (wantHw ? MFT_ENUM_FLAG_HARDWARE : MFT_ENUM_FLAG_SYNCMFT) | MFT_ENUM_FLAG_SORTANDFILTER; bool ok = false;
    if (wantHw && onCard) { typedef HRESULT(WINAPI * Enum2)(GUID, UINT32, const MFT_REGISTER_TYPE_INFO*, const MFT_REGISTER_TYPE_INFO*, IMFAttributes*, IMFActivate***, UINT32*); static auto e2 = (Enum2)(void*)GetProcAddress(GetModuleHandleW(L"mfplat.dll"), "MFTEnum2");
      static const GUID adapterLuid = {0x1d39518c, 0xe220, 0x4da8, {0xa0, 0x7f, 0xba, 0x17, 0x25, 0x52, 0xd6, 0xb1}}; Com<IMFAttributes> at;   // MFT_ENUM_ADAPTER_LUID
      if (e2 && SUCCEEDED(MFCreateAttributes(&at, 1)) && SUCCEEDED(at->SetBlob(adapterLuid, (const UINT8*)&luid, sizeof luid))) e2(MFT_CATEGORY_VIDEO_ENCODER, fl, nullptr, &o, at, &v, &n); }
    if (!n) { CoTaskMemFree(v); v = nullptr; MFTEnumEx(MFT_CATEGORY_VIDEO_ENCODER, fl, nullptr, &o, &v, &n); }
    for (UINT32 i = 0; i < n; i++) { if (!ok) { t.reset(); ev.reset(); api.reset(); need = 0; if (SUCCEEDED(v[i]->ActivateObject(__uuidof(IMFTransform), (void**)&t)) && setup(mgr, br)) { ok = true; wchar_t* nm = nullptr; UINT32 l; if (SUCCEEDED(v[i]->GetAllocatedString(MFT_FRIENDLY_NAME_Attribute, &nm, &l))) { logf("encoder: %ls %dx%d %d bps", nm, w, h, br); CoTaskMemFree(nm); } } } v[i]->Release(); }
    CoTaskMemFree(v); return ok;
  }
  bool drainOne(bool& fatal) {
    MFT_OUTPUT_STREAM_INFO si = {}; t->GetOutputStreamInfo(out, &si); MFT_OUTPUT_DATA_BUFFER ob = {out, nullptr, 0, nullptr}; Com<IMFSample> own;
    if (!(si.dwFlags & (MFT_OUTPUT_STREAM_PROVIDES_SAMPLES | MFT_OUTPUT_STREAM_CAN_PROVIDE_SAMPLES))) { Com<IMFMediaBuffer> b; MFCreateSample(&own); MFCreateMemoryBuffer(std::max<DWORD>(si.cbSize, w * h * 2), &b); own->AddBuffer(b); ob.pSample = own; }
    DWORD st = 0; HRESULT hr = t->ProcessOutput(0, 1, &ob, &st); if (ob.pEvents) ob.pEvents->Release();
    if (hr == MF_E_TRANSFORM_STREAM_CHANGE) { Com<IMFMediaType> nt; if (SUCCEEDED(t->GetOutputAvailableType(out, 0, &nt))) t->SetOutputType(out, nt, 0); header(); return true; }
    if (hr == MF_E_TRANSFORM_NEED_MORE_INPUT) return false; if (FAILED(hr)) { fatal = true; logf("encode failed %08lx", hr); return false; }
    Com<IMFSample> s; if (own) s = own; else s.p = ob.pSample; if (!s) return true;
    Com<IMFMediaBuffer> b; BYTE* d; DWORD n; if (FAILED(s->ConvertToContiguousBuffer(&b)) || FAILED(b->Lock(&d, nullptr, &n))) return true;
    Pkt p; p.d = std::make_shared<Bytes>(d, d + n); b->Unlock(); outs++; LONGLONG ts = 0; s->GetSampleTime(&ts); p.t = ts; while (tags.size() > 1 && tags[1].first <= ts) tags.pop_front(); if (!tags.empty()) p.fps = tags[0].second; p.key = mux::isKey(p.d->data(), p.d->size(), codec); if (p.key) lastKey = p.t;
    if (seq.empty()) header(); if (!sink) { std::lock_guard<std::mutex> l(mx); if (hdr.empty() && !seq.empty()) hdr = seq; } if (sink) sink(std::move(p)); else push(std::move(p)); return true;
  }
  bool pump() { bool fatal = false; if (!async) { while (drainOne(fatal)); return !fatal; }
    for (;;) { Com<IMFMediaEvent> e; HRESULT hr = ev->GetEvent(MF_EVENT_FLAG_NO_WAIT, &e); if (hr == MF_E_NO_EVENTS_AVAILABLE) return true; if (FAILED(hr)) return false; MediaEventType ty; e->GetType(&ty); if (ty == METransformNeedInput) need++; else if (ty == METransformHaveOutput) { drainOne(fatal); if (fatal) return false; } else if (ty == MEError) return false; } }
  bool ready() { return !async || need > 0; }
  bool feed(IMFSample* s) { LONGLONG ts = 0; s->GetSampleTime(&ts); if (lastKey && ts - lastKey > 12000000 && ts - asked > 10000000) { asked = ts; key(); } HRESULT hr = t->ProcessInput(in, s, 0); if (async && SUCCEEDED(hr)) need--; return SUCCEEDED(hr) || hr == MF_E_NOTACCEPTING; }
  void key() { setU(api, CODECAPI_AVEncVideoForceKeyFrame, 1); }
  ~Encoder() { if (t) { t->ProcessMessage(MFT_MESSAGE_NOTIFY_END_OF_STREAM, 0); t->ProcessMessage(MFT_MESSAGE_COMMAND_FLUSH, 0); Com<IMFShutdown> sd; if (SUCCEEDED(t.as(sd))) sd->Shutdown(); } }
};

// ---------- capture: screen -> graphics card scaler -> encoder. Pixels never touch the processor on the normal path ----------
#include "cam.h"
int camState() { return cam::state; }
void setCam(const std::wstring& link, int w, int h, int fps) { std::lock_guard<std::mutex> l(cam::cm); cfg.cam = link; cfg.camW = w; cfg.camH = h; cfg.camFps = fps; cam::wLink = link; cam::wW = w; cam::wH = h; cam::wF = fps; }
void camDropped(const std::wstring& clip) { cam::drop(clip); } void camMoved(const std::wstring& from, const std::wstring& to) { cam::moved(from, to); }
std::vector<std::pair<std::wstring, std::wstring>> cameras() { std::vector<std::pair<std::wstring, std::wstring>> o; for (auto& d : cam::devices()) o.push_back({d.name, d.link}); return o; }
struct Session {
  Com<ID3D11Device> dev; Com<ID3D11DeviceContext> ctx; Com<IDXGIOutput1> o1; Com<IDXGIOutputDuplication> dup; Com<IMFDXGIDeviceManager> mgr; Encoder enc; int sw = 0, sh = 0, w = 0, h = 0, fps = 60, made = 0, dropped = 0; bool hw = true, direct = true; std::atomic<bool> dead{false}, stop{false}; std::thread et; std::mutex qm; struct Job { Com<IMFSample> s; int64_t t; float fps; }; std::deque<Job> jobs; HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, nullptr); double hz = 60; enum { N = 20 };
  // HDR desktop: the old capture call hands back the HDR picture clipped to 8 bits, so SDR content shown brighter than 80 nits comes out blown out.
  // Instead take it in 16-bit floats, divide by the SDR brightness Windows uses, bring anything brighter than white back to white (keeping its colour), and continue as usual.
  bool hdrOn = false, toneBad = false; HMONITOR mon_ = nullptr; std::atomic<float> white{2.5f}; Com<ID3D11Texture2D> toned; Com<IDXGIResource> tonedRes; Com<ID3D11RenderTargetView> rtv; Com<ID3D11VertexShader> tvs; Com<ID3D11PixelShader> tps; Com<ID3D11Buffer> tcb;
  static float sdrWhite(const wchar_t* gdi) {             // the SDR content brightness slider, as a multiple of 80 nits
    UINT32 np = 0, nm = 0; if (GetDisplayConfigBufferSizes(QDC_ONLY_ACTIVE_PATHS, &np, &nm)) return 0; std::vector<DISPLAYCONFIG_PATH_INFO> p(np); std::vector<DISPLAYCONFIG_MODE_INFO> m(nm); if (QueryDisplayConfig(QDC_ONLY_ACTIVE_PATHS, &np, p.data(), &nm, m.data(), nullptr)) return 0;
    for (UINT32 i = 0; i < np; i++) { DISPLAYCONFIG_SOURCE_DEVICE_NAME s = {}; s.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SOURCE_NAME; s.header.size = sizeof s; s.header.adapterId = p[i].sourceInfo.adapterId; s.header.id = p[i].sourceInfo.id; if (DisplayConfigGetDeviceInfo(&s.header) || wcscmp(s.viewGdiDeviceName, gdi)) continue;
      DISPLAYCONFIG_SDR_WHITE_LEVEL w = {}; w.header.type = DISPLAYCONFIG_DEVICE_INFO_GET_SDR_WHITE_LEVEL; w.header.size = sizeof w; w.header.adapterId = p[i].targetInfo.adapterId; w.header.id = p[i].targetInfo.id; if (!DisplayConfigGetDeviceInfo(&w.header) && w.SDRWhiteLevel >= 1000) return w.SDRWhiteLevel / 1000.f; } return 0; }
  bool toneReady(UINT W, UINT H) {
    if (!tps) { typedef HRESULT(WINAPI * Compile)(LPCVOID, SIZE_T, LPCSTR, const D3D_SHADER_MACRO*, ID3DInclude*, LPCSTR, LPCSTR, UINT, UINT, ID3DBlob**, ID3DBlob**); static HMODULE lib = LoadLibraryW(L"d3dcompiler_47.dll"); auto cc = lib ? (Compile)(void*)GetProcAddress(lib, "D3DCompile") : nullptr; if (!cc) { logf("HDR: no shader compiler"); return false; }
      static const char src_[] = "cbuffer C : register(b0) { float white; float3 pad; };\nTexture2D<float4> t : register(t0);\nvoid vs(uint i : SV_VertexID, out float4 p : SV_Position) { float2 u = float2((i << 1) & 2, i & 2); p = float4(u * float2(2, -2) + float2(-1, 1), 0, 1); }\nfloat4 ps(float4 p : SV_Position) : SV_Target {\n  float3 c = max(t.Load(int3(p.xy, 0)).rgb / white, 0); float m = max(c.r, max(c.g, c.b));\n  if (m > 1) c /= m;\n  c = saturate(c); c = lerp(c * 12.92, 1.055 * pow(c, 1 / 2.4) - 0.055, step(0.0031308, c)); return float4(c, 1); }"; Com<ID3DBlob> v, q, err; if (FAILED(cc(src_, sizeof src_ - 1, "tone", nullptr, nullptr, "vs", "vs_4_0", 0, 0, &v, &err)) || FAILED(cc(src_, sizeof src_ - 1, "tone", nullptr, nullptr, "ps", "ps_4_0", 0, 0, &q, &err))) { logf("HDR: shader failed %s", err ? (const char*)err->GetBufferPointer() : ""); return false; }
      if (FAILED(dev->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &tvs)) || FAILED(dev->CreatePixelShader(q->GetBufferPointer(), q->GetBufferSize(), nullptr, &tps))) return false; D3D11_BUFFER_DESC b = {16, D3D11_USAGE_DEFAULT, D3D11_BIND_CONSTANT_BUFFER, 0, 0, 0}; if (FAILED(dev->CreateBuffer(&b, nullptr, &tcb))) return false; }
    D3D11_TEXTURE2D_DESC t = {W, H, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0, 0};
    if (toned) { D3D11_TEXTURE2D_DESC o; toned->GetDesc(&o); if (o.Width == t.Width && o.Height == t.Height) return true; } toned.reset(); rtv.reset(); tonedRes.reset(); return SUCCEEDED(dev->CreateTexture2D(&t, nullptr, &toned)) && SUCCEEDED(dev->CreateRenderTargetView(toned, nullptr, &rtv)) && SUCCEEDED(toned.as(tonedRes)); }
  std::thread wt; bool rejoining = false;   // wt: rereads the SDR brightness slider now and then, off the capture thread
  wgc::Cap cap; HWND win_ = nullptr; bool useWgc = true; static inline HWND noWgc = nullptr;   // noWgc: a window that only gave black pictures this way
  // Old games in true exclusive fullscreen can come through the new way as black. For the first minute, look at a small patch once a second:
  // pure black every time, for 30 looks while the game is in front, means the old way it is, for this window. Loading screens are rarely that long and that black.
  Com<ID3D11Texture2D> patch; int patchAge = 0, blacks = 0, looks = 0; int64_t patchAt = 0, capStart = 0; bool patchDone = false;
  bool oldWaySees() {                                      // one look at the screen the old way: is there a picture where the window shows black? A loading screen is black both ways
    Com<IDXGIOutputDuplication> d; if (FAILED(o1->DuplicateOutput(dev, &d))) return false; bool seen = false;
    for (int i = 0; i < 6; i++) { Com<IDXGIResource> r; DXGI_OUTDUPL_FRAME_INFO fi; if (FAILED(d->AcquireNextFrame(100, &fi, &r))) continue; Com<ID3D11Texture2D> x; D3D11_TEXTURE2D_DESC td; if (SUCCEEDED(r.as(x))) { x->GetDesc(&td);
        D3D11_TEXTURE2D_DESC s = td; s.Width = s.Height = 64; s.MipLevels = s.ArraySize = 1; s.BindFlags = 0; s.MiscFlags = 0; s.Usage = D3D11_USAGE_STAGING; s.CPUAccessFlags = D3D11_CPU_ACCESS_READ; Com<ID3D11Texture2D> st;
        if (SUCCEEDED(dev->CreateTexture2D(&s, nullptr, &st))) { D3D11_BOX b = {td.Width / 2 - 32, td.Height / 2 - 32, 0, td.Width / 2 + 32, td.Height / 2 + 32, 1}; ctx->CopySubresourceRegion(st, 0, 0, 0, 0, x, 0, &b); D3D11_MAPPED_SUBRESOURCE m;
          if (SUCCEEDED(ctx->Map(st, 0, D3D11_MAP_READ, 0, &m))) { for (int y = 0; y < 64 && !seen; y++) { const uint8_t* row = (const uint8_t*)m.pData + y * m.RowPitch; for (int q = 0; q < 64 * 4 && !seen; q++) if ((q & 3) != 3 && row[q] > 8) seen = true; } ctx->Unmap(st, 0); } } }
      d->ReleaseFrame(); if (seen) break; }
    return seen; }
  bool blackCheck(IDXGIResource* r, int64_t t) {          // true: give up on the new way
    if (patchDone || !cap.on()) return false; if (!capStart) capStart = t; if (t - capStart > 600000000) { patchDone = true; return false; }
    if (patchAge) { if (++patchAge < 4) return false; D3D11_MAPPED_SUBRESOURCE m; HRESULT hr = ctx->Map(patch, 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &m); if (hr == DXGI_ERROR_WAS_STILL_DRAWING && patchAge < 30) return false; patchAge = 0; if (FAILED(hr)) return false;
      bool dark = true; const bool half = cap.hdr; for (int y = 0; y < 16 && dark; y++) { const uint8_t* row = (const uint8_t*)m.pData + y * m.RowPitch; for (int x = 0; x < 16 && dark; x++) { if (half) { const uint16_t* q = (const uint16_t*)row + x * 4; dark = !(q[0] & 0x7FFF) && !(q[1] & 0x7FFF) && !(q[2] & 0x7FFF); } else { const uint8_t* q = row + x * 4; dark = !q[0] && !q[1] && !q[2]; } } }
      ctx->Unmap(patch, 0); looks++; if (!dark) { patchDone = true; return false; } if (GetForegroundWindow() == win_) blacks++; if (blacks >= 30) { blacks = 0; if (!oldWaySees()) return false; patchDone = true; logf("capture: the game window stays black but the screen doesn't, using the whole screen instead"); noWgc = win_; return true; } return false; }
    if (t - patchAt < 10000000) return false; patchAt = t; Com<ID3D11Texture2D> x; if (FAILED(r->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&x))) return false; D3D11_TEXTURE2D_DESC d; x->GetDesc(&d);
    if (!patch) { D3D11_TEXTURE2D_DESC p = d; p.Width = p.Height = 16; p.MipLevels = p.ArraySize = 1; p.BindFlags = 0; p.MiscFlags = 0; p.Usage = D3D11_USAGE_STAGING; p.CPUAccessFlags = D3D11_CPU_ACCESS_READ; if (FAILED(dev->CreateTexture2D(&p, nullptr, &patch))) { patchDone = true; return false; } }
    D3D11_BOX b = {d.Width / 2 - 8, d.Height / 2 - 8, 0, d.Width / 2 + 8, d.Height / 2 + 8, 1}; ctx->CopySubresourceRegion(patch, 0, 0, 0, 0, x, 0, &b); patchAge = 1; return false; }   // the game's own window, taken the new way (wgc.h); the whole screen the old way only when that isn't possible
  void keepWhite(const wchar_t* gdi) { if (wt.joinable()) return; std::wstring nm = gdi; wt = std::thread([this, nm] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST); while (!stop) { for (int i = 0; i < 50 && !stop; i++) Sleep(100); const float v = sdrWhite(nm.c_str()); if (v > 0) white = v; } }); }
  void letGo() { if (cap.on()) cap.done(); else dup->ReleaseFrame(); }
  HRESULT duplicate() {                                    // the screen feed, in HDR when Windows shows HDR
    dup.reset(); cap.stop(); hdrOn = false; Com<IDXGIOutput6> o6; DXGI_OUTPUT_DESC1 d1;
    { Com<IDXGIFactory1> f; Com<IDXGIAdapter1> a; Com<IDXGIOutput> o; if (!toneBad && SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void**)&f))) for (UINT i = 0; !o6 && f->EnumAdapters1(i, &a) == S_OK; i++) for (UINT j = 0; a->EnumOutputs(j, &o) == S_OK; j++) { DXGI_OUTPUT_DESC d; o->GetDesc(&d); if (d.Monitor == mon_) { o.as(o6); break; } } }
    const bool hdrScreen = o6 && SUCCEEDED(o6->GetDesc1(&d1)) && d1.ColorSpace == DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
    if (useWgc) { HRESULT r = cap.start(dev, win_, mon_, hdrScreen, double(std::max(cfg.fps, 30)));
      if (SUCCEEDED(r) && hdrScreen && !toneReady(UINT(cap.size.w), UINT(cap.size.h))) r = cap.start(dev, win_, mon_, false, double(std::max(cfg.fps, 30)));
      else if (SUCCEEDED(r) && hdrScreen) { hdrOn = true; const float v = sdrWhite(d1.DeviceName); if (v > 0) white = v; logf("HDR screen: SDR white %.0f nits", white.load() * 80); keepWhite(d1.DeviceName); }
      if (SUCCEEDED(r) || rejoining) return r; cap.stop(); useWgc = false; logf("window capture unavailable %08lx, using the whole screen", (unsigned long)r); }
    if (hdrScreen) { Com<IDXGIOutput6> mine; o1.as(mine); if (mine) o6 = mine;
      const DXGI_FORMAT f[] = {DXGI_FORMAT_R16G16B16A16_FLOAT}; HRESULT r = o6->DuplicateOutput1(dev, 0, 1, f, &dup); DXGI_OUTDUPL_DESC d0 = {}; if (SUCCEEDED(r)) dup->GetDesc(&d0); if (SUCCEEDED(r) && toneReady(d0.ModeDesc.Width, d0.ModeDesc.Height)) { hdrOn = true; const float v = sdrWhite(d1.DeviceName); if (v > 0) white = v; logf("HDR screen: SDR white %.0f nits", white.load() * 80); return r; } dup.reset(); logf("HDR capture unavailable %08lx, using the plain way", (unsigned long)r); }
    return o1->DuplicateOutput(dev, &dup); }
  bool tone(Com<IDXGIResource>& r) {                       // HDR frame in, the same frame as plain 8-bit colour out, on the card
    Com<ID3D11Texture2D> raw; Com<ID3D11ShaderResourceView> sv; if (FAILED(r.as(raw)) || FAILED(dev->CreateShaderResourceView(raw, nullptr, &sv))) return false; 
    const float c[4] = {white.load(), 0, 0, 0}; ctx->UpdateSubresource(tcb, 0, nullptr, c, 0, 0); D3D11_TEXTURE2D_DESC d; toned->GetDesc(&d); D3D11_VIEWPORT vp_ = {0, 0, float(d.Width), float(d.Height), 0, 1}; ID3D11RenderTargetView* rt = rtv; ID3D11ShaderResourceView* s = sv; ID3D11Buffer* b = tcb;
    ctx->OMSetRenderTargets(1, &rt, nullptr); ctx->RSSetViewports(1, &vp_); ctx->IASetInputLayout(nullptr); ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST); ctx->VSSetShader(tvs, nullptr, 0); ctx->PSSetShader(tps, nullptr, 0); ctx->PSSetShaderResources(0, 1, &s); ctx->PSSetConstantBuffers(0, 1, &b); ctx->Draw(3, 0);
    ID3D11ShaderResourceView* none = nullptr; ctx->PSSetShaderResources(0, 1, &none); ID3D11RenderTargetView* nort = nullptr; ctx->OMSetRenderTargets(1, &nort, nullptr); r = tonedRes; return true; }
  Com<ID3D11VideoDevice> vd; Com<ID3D11VideoContext> vc; Com<ID3D11VideoProcessorEnumerator> ve; Com<ID3D11VideoProcessor> vp; Com<ID3D11Texture2D> src, pool[N], stage; Com<ID3D11Texture2D> peek; int peekAge = 0; int64_t peekAt = 0; Com<ID3D11VideoProcessorInputView> iv; Com<ID3D11VideoProcessorOutputView> ov[N];
  bool open(HMONITOR mon, HWND win = nullptr) { mon_ = mon; win_ = win; useWgc = wgc::Cap::supported() && !getenv("NABBED_DUPLICATION") && !(win && win == noWgc);
    Com<IDXGIFactory1> f; if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void**)&f))) return false; Com<IDXGIAdapter1> a; Com<IDXGIOutput> o; bool found = false;
    for (UINT i = 0; !found && f->EnumAdapters1(i, &a) == S_OK; i++) for (UINT j = 0; a->EnumOutputs(j, &o) == S_OK; j++) { DXGI_OUTPUT_DESC d; o->GetDesc(&d); if (d.Monitor == mon) { found = true; break; } } if (!found) return false;
    { DXGI_ADAPTER_DESC1 ad; LARGE_INTEGER umd = {}; if (SUCCEEDED(a->GetDesc1(&ad))) { enc.luid = ad.AdapterLuid; enc.onCard = true; a->CheckInterfaceSupport(__uuidof(IDXGIDevice), &umd);
        logf("graphics card: %ls (%s) driver %u.%u.%u.%u", ad.Description, ad.VendorId == 0x10DE ? "NVIDIA" : ad.VendorId == 0x1002 ? "AMD" : ad.VendorId == 0x8086 ? "Intel" : "other", unsigned(HIWORD(umd.HighPart)), unsigned(LOWORD(umd.HighPart)), unsigned(HIWORD(umd.LowPart)), unsigned(LOWORD(umd.LowPart))); } }
    if (FAILED(D3D11CreateDevice(a, D3D_DRIVER_TYPE_UNKNOWN, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT | D3D11_CREATE_DEVICE_VIDEO_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, &dev, nullptr, &ctx)) &&
        FAILED(D3D11CreateDevice(a, D3D_DRIVER_TYPE_UNKNOWN, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION, &dev, nullptr, &ctx))) return false;
    // Copying one frame is a sliver of work for the card, but it has to happen on time, even when a game keeps the card at 100%.
    // Measured in CoD on a 4090 (PresentMon, 2026-12-16): "high" (4) with a queue boost of 7 cost the game about 18% fps and wrecked its
    // 1% lows, even when Nabbed only took the frame and dropped it. "Above normal" (3) with no boost cost nothing and missed no frames.
    // NABBED_GPUPRIO (0-5) and NABBED_BOOST (0-7) override both for measuring.
    { const char* pe = getenv("NABBED_GPUPRIO"); const char* be = getenv("NABBED_BOOST"); int want = pe ? atoi(pe) : 3, boost = be ? atoi(be) : 0;
      static bool once = false; if (!once) { once = true; typedef LONG(WINAPI * F)(HANDLE, int); auto f = (F)(void*)GetProcAddress(LoadLibraryW(L"gdi32.dll"), "D3DKMTSetProcessSchedulingPriorityClass"); int got = 2; if (f && want != 2) { if (f(GetCurrentProcess(), want) >= 0) got = want; else if (want > 3 && f(GetCurrentProcess(), 3) >= 0) got = 3; } logf("graphics queue priority %d", got); }
      Com<IDXGIDevice> gd; if (boost && SUCCEEDED(dev.as(gd))) { HRESULT p = gd->SetGPUThreadPriority(boost); if (FAILED(p)) logf("queue boost refused %08lx", p); } logf("queue boost %d", boost); }
    Com<ID3D11Multithread> mt; if (SUCCEEDED(ctx.as(mt))) mt->SetMultithreadProtected(TRUE); HRESULT hr = o.as(o1); if (SUCCEEDED(hr)) hr = duplicate(); if (FAILED(hr)) { logf("screen capture unavailable %08lx", hr); return false; }
    if (cap.on()) { sw = cap.size.w; sh = cap.size.h; DXGI_OUTPUT_DESC od; DEVMODEW dm = {}; dm.dmSize = sizeof dm; if (SUCCEEDED(o1->GetDesc(&od)) && EnumDisplaySettingsW(od.DeviceName, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 1) hz = dm.dmDisplayFrequency; logf("capture: %s, %dx%d", win_ ? "the game window" : "the whole screen", sw, sh); }
    else { DXGI_OUTDUPL_DESC dd; dup->GetDesc(&dd); sw = dd.ModeDesc.Width; sh = dd.ModeDesc.Height; if (dd.ModeDesc.RefreshRate.Denominator) hz = dd.ModeDesc.RefreshRate.Numerator / double(dd.ModeDesc.RefreshRate.Denominator); } if (hz < 20) hz = 60; screenHz = int(hz + .5); UINT tok; MFCreateDXGIDeviceManager(&tok, &mgr); mgr->ResetDevice(dev, tok);
    auto size = [&](int mh, int mw) { h = std::min(sh, mh); w = int(int64_t(sw) * h / sh); if (w > mw) { w = mw; h = int(int64_t(sh) * w / sw); } w = (w + 1) & ~1; h &= ~1; };
    struct Try { int res, fps, codec; } tries[] = {{cfg.res, cfg.fps, cfg.av1 ? mux::AV1 : 0}, {cfg.res, cfg.fps, 0}, {cfg.res, std::min(cfg.fps, 60), 0}, {1080, std::min(cfg.fps, 60), 0}}; hw = false;
    for (auto& y : tries) { size(y.res, y.codec ? 8192 : 4096); fps = y.fps; if (!gpuPath()) break; Settings z = picOf(); z.av1 = y.codec; if (enc.open(mgr, w, h, fps, bitrateOf(z, w, h, fps), y.codec, true)) { hw = true; break; } logf("not supported by this graphics card: %dx%d %d fps codec %d", w, h, fps, y.codec); }
    if (!hw) { size(720, 1280); fps = 30; if (!enc.open(nullptr, w, h, fps, 4000000, 0, false)) { logf("no H.264 encoder on this PC"); return false; } }
    software = !hw; D3D11_TEXTURE2D_DESC t = {(UINT)sw, (UINT)sh, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {1, 0}, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ, 0}; if (!hw && FAILED(dev->CreateTexture2D(&t, nullptr, &stage))) return false;
    logf("capture %dx%d -> %dx%d hw=%d codec=%d", sw, sh, w, h, hw, enc.codec); std::lock_guard<std::mutex> l(mx); if (!ring.empty() && (vw != w || vh != h || isCodec != enc.codec || hdr != enc.seq)) ring.clear(), feedGen++; hdr = enc.seq; vw = w; vh = h; vf = fps; isCodec = enc.codec; et = std::thread([this]{ encodeLoop(); }); return true;
  }
  bool rejoin() {                                          // Windows interrupted the screen feed: pick it up again, keep everything recorded so far
    dup.reset(); for (int i = 0; i < 60 && !quit; i++) { rejoining = true; HRESULT hr = duplicate(); rejoining = false; if (SUCCEEDED(hr) && cap.on()) return cap.size.w == sw && cap.size.h == sh; if (SUCCEEDED(hr)) { DXGI_OUTDUPL_DESC d; dup->GetDesc(&d); return int(d.ModeDesc.Width) == sw && int(d.ModeDesc.Height) == sh; } if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) return false; Sleep(i < 10 ? 10 : 50); } return false;
  }
  ~Session() { stop = true; SetEvent(ev); if (et.joinable()) et.join(); if (wt.joinable()) wt.join(); CloseHandle(ev); }
  void encodeLoop() {                                      // on its own thread, so a slow moment in the encoder never delays the next frame
    CoInitializeEx(nullptr, COINIT_MULTITHREADED); DWORD ix = 0; HANDLE mm = AvSetMmThreadCharacteristicsW(L"Capture", &ix); int fed = 0;
    while (!stop && !dead) { bool more; { std::lock_guard<std::mutex> l(qm); more = !jobs.empty(); } if (!more || !enc.ready()) WaitForSingleObject(ev, fed > enc.outs || more ? 2 : 100); if (stop) break; if (!enc.pump()) { dead = true; break; }
      while (enc.ready()) { Job j; { std::lock_guard<std::mutex> l(qm); if (jobs.empty()) break; j = jobs.front(); jobs.pop_front(); } enc.tags.push_back({j.t, j.fps}); if (!enc.feed(j.s)) { dead = true; break; } fed++; if (!enc.pump()) { dead = true; break; } } }
    if (mm) AvRevertMmThreadCharacteristics(mm); CoUninitialize();
  }
  bool gpuPath() {
    if (FAILED(dev.as(vd)) || FAILED(ctx.as(vc))) return false; D3D11_VIDEO_PROCESSOR_CONTENT_DESC c = {D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE, {(UINT)fps, 1}, (UINT)sw, (UINT)sh, {(UINT)fps, 1}, (UINT)w, (UINT)h, D3D11_VIDEO_USAGE_OPTIMAL_SPEED};
    if (FAILED(vd->CreateVideoProcessorEnumerator(&c, &ve)) || FAILED(vd->CreateVideoProcessor(ve, 0, &vp))) return false;
    D3D11_TEXTURE2D_DESC t = {(UINT)sw, (UINT)sh, 1, 1, DXGI_FORMAT_B8G8R8A8_UNORM, {1, 0}, D3D11_USAGE_DEFAULT, D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE, 0, 0}; if (FAILED(dev->CreateTexture2D(&t, nullptr, &src))) return false;
    D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC id = {}; id.ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D; if (FAILED(vd->CreateVideoProcessorInputView(src, ve, &id, &iv))) return false;
    t.Width = w; t.Height = h; t.Format = DXGI_FORMAT_NV12; t.BindFlags = D3D11_BIND_RENDER_TARGET; D3D11_VIDEO_PROCESSOR_OUTPUT_VIEW_DESC od = {}; od.ViewDimension = D3D11_VPOV_DIMENSION_TEXTURE2D;
    for (int i = 0; i < N; i++) if (FAILED(dev->CreateTexture2D(&t, nullptr, &pool[i])) || FAILED(vd->CreateVideoProcessorOutputView(pool[i], ve, &od, &ov[i]))) return false;
    D3D11_VIDEO_PROCESSOR_COLOR_SPACE ci = {}, co = {}; co.YCbCr_Matrix = 1; co.Nominal_Range = 1; vc->VideoProcessorSetStreamColorSpace(vp, 0, &ci); vc->VideoProcessorSetOutputColorSpace(vp, &co); vc->VideoProcessorSetStreamAutoProcessingMode(vp, 0, FALSE); vc->VideoProcessorSetStreamFrameFormat(vp, 0, D3D11_VIDEO_FRAME_FORMAT_PROGRESSIVE); return true;
  }
  void look(ID3D11Texture2D* tex, int64_t t) {            // copied on the card, collected a few frames later, so nothing ever waits for it
    if (!reading || noReader) return; if (!peek) { D3D11_TEXTURE2D_DESC d; tex->GetDesc(&d); d.BindFlags = 0; d.MiscFlags = 0; d.Usage = D3D11_USAGE_STAGING; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ; if (FAILED(dev->CreateTexture2D(&d, nullptr, &peek))) { noReader = true; return; } }
    if (!peekAge) { if (t - peekAt < int64_t(every) * 10000 || greyNew) return; peekAt = t; ctx->CopyResource(peek, tex); peekAge = 1; return; }
    if (++peekAge < 4) return; D3D11_MAPPED_SUBRESOURCE m; HRESULT hr = ctx->Map(peek, 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &m); if (hr == DXGI_ERROR_WAS_STILL_DRAWING && peekAge < 60) return; peekAge = 0; if (FAILED(hr)) return; offer((BYTE*)m.pData, m.RowPitch, w, h); ctx->Unmap(peek, 0);
  }
  Com<ID3D11Texture2D> snap; int snapAge = 0; void grab(ID3D11Texture2D* x) { if (!snap) { D3D11_TEXTURE2D_DESC d; x->GetDesc(&d); if (d.Format != DXGI_FORMAT_B8G8R8A8_UNORM) { logf("screenshot FAILED: picture format %d", int(d.Format)); PostMessageW(hMain, WM_APP_SAVED, 3, 0); return; } d.BindFlags = 0; d.MiscFlags = 0; d.Usage = D3D11_USAGE_STAGING; d.CPUAccessFlags = D3D11_CPU_ACCESS_READ; if (FAILED(dev->CreateTexture2D(&d, nullptr, &snap))) { logf("screenshot FAILED: no room for the copy"); PostMessageW(hMain, WM_APP_SAVED, 3, 0); return; } } ctx->CopyResource(snap, x); snapAge = 1; }
  void collect() { if (!snapAge || ++snapAge < 4) return; D3D11_MAPPED_SUBRESOURCE m; HRESULT hr = ctx->Map(snap, 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &m); if (hr == DXGI_ERROR_WAS_STILL_DRAWING && snapAge < 90) return; snapAge = 0; if (SUCCEEDED(hr)) { keepPicture((const uint8_t*)m.pData, int(m.RowPitch), sw, sh); ctx->Unmap(snap, 0); } else { logf("screenshot FAILED: %08lx", (unsigned long)hr); PostMessageW(hMain, WM_APP_SAVED, 3, 0); } snap.reset(); }
  enum R { Ok, Lost, Dead };
  int count = 0; int64_t shown = 0;                        // how many frames the game has shown since the last look, and when the newest one appeared
  R frame(int64_t t, float rate) {
    if (dead) return Dead; count = 0; collect(); Com<IDXGIResource> r;
    if (cap.on()) { int64_t when = 0; int got = 0; const int g = cap.next(r, when, got); if (g < 0) return Lost; if (!g) return Ok; shown = when; count = std::max(1, got); if (blackCheck(r, t)) { letGo(); useWgc = false; return Lost; } }
    else { DXGI_OUTDUPL_FRAME_INFO fi; HRESULT hr = dup->AcquireNextFrame(0, &fi, &r); if (hr == DXGI_ERROR_WAIT_TIMEOUT) return Ok; if (FAILED(hr)) return Lost;
    if (!fi.LastPresentTime.QuadPart) { letGo(); return Ok; } static LARGE_INTEGER f = []{ LARGE_INTEGER x; QueryPerformanceFrequency(&x); return x; }(); shown = fi.LastPresentTime.QuadPart / f.QuadPart * 10000000 + fi.LastPresentTime.QuadPart % f.QuadPart * 10000000 / f.QuadPart; count = std::max<int>(1, fi.AccumulatedFrames); }
#ifdef NABBED_DEVBUILD
    static const int stage_ = getenv("NABBED_STAGE") ? atoi(getenv("NABBED_STAGE")) : 2;   // measuring only: 0 = take the frame and drop it, 1 = also convert it, 2 = everything
#else
    const int stage_ = 2;
#endif
    if (stage_ == 0) { letGo(); return Ok; }
    if (stage_ == 1 && hw) { Com<ID3D11Texture2D> x; r.as(x); D3D11_VIDEO_PROCESSOR_STREAM st = {}; st.Enable = TRUE; Com<ID3D11VideoProcessorInputView> live; D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC id = {}; id.ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D; if (SUCCEEDED(vd->CreateVideoProcessorInputView(x, ve, &id, &live))) { st.pInputSurface = live; vc->VideoProcessorBlt(vp, ov[made++ % N], 0, 1, &st); } ctx->Flush(); letGo(); return Ok; }
    size_t waiting; { std::lock_guard<std::mutex> l(qm); waiting = jobs.size(); } const bool drop = waiting > N - 4 || (hw && made - enc.outs > N - 3), shot = shotWanted && !snapAge;
    if (hdrOn && (shot || !drop) && !tone(r)) { toneBad = true; logf("HDR: colour pass failed, using the plain way"); letGo(); return Lost; }   // rejoin then takes the plain way
    if (shot) { Com<ID3D11Texture2D> y; if (SUCCEEDED(r.as(y))) { shotWanted = false; grab(y); } } if (drop) { dropped++; letGo(); return Ok; } Com<ID3D11Texture2D> x; r.as(x); Com<IMFSample> s; Com<IMFMediaBuffer> b; MFCreateSample(&s);
    if (hw) { D3D11_VIDEO_PROCESSOR_STREAM st = {}; st.Enable = TRUE; int i = made % N; Com<ID3D11VideoProcessorInputView> live; bool done = false;
      if (direct) { D3D11_VIDEO_PROCESSOR_INPUT_VIEW_DESC id = {}; id.ViewDimension = D3D11_VPIV_DIMENSION_TEXTURE2D; if (SUCCEEDED(vd->CreateVideoProcessorInputView(x, ve, &id, &live))) { st.pInputSurface = live; done = SUCCEEDED(vc->VideoProcessorBlt(vp, ov[i], 0, 1, &st)); } if (!done) { direct = false; logf("using the two-step copy"); } }
      if (!done) { ctx->CopyResource(src, x); st.pInputSurface = iv; if (FAILED(vc->VideoProcessorBlt(vp, ov[i], 0, 1, &st))) { letGo(); return Dead; } }
      ctx->Flush(); letGo(); look(pool[i], t);
      if (FAILED(MFCreateDXGISurfaceBuffer(__uuidof(ID3D11Texture2D), pool[i], 0, FALSE, &b))) return Dead; Com<IMF2DBuffer> b2; DWORD n = 0; if (SUCCEEDED(b.as(b2))) b2->GetContiguousLength(&n); b->SetCurrentLength(n); }
    else { ctx->CopyResource(stage, x); letGo(); D3D11_MAPPED_SUBRESOURCE m; if (FAILED(ctx->Map(stage, 0, D3D11_MAP_READ, 0, &m))) return Dead; MFCreateMemoryBuffer(w * h * 3 / 2, &b); BYTE* d; b->Lock(&d, nullptr, nullptr); BYTE* uv = d + w * h;
      for (int y = 0; y < h; y++) { const BYTE* p = (BYTE*)m.pData + int64_t(y) * sh / h * m.RowPitch; for (int q = 0; q < w; q++) { const BYTE* c = p + int64_t(q) * sw / w * 4; int B = c[0], G = c[1], A = c[2]; d[y*w+q] = BYTE((47*A + 157*G + 16*B + 4224) >> 8); if (!(y & 1) && !(q & 1)) { uv[y/2*w+q] = BYTE((-26*A - 87*G + 112*B + 32896) >> 8); uv[y/2*w+q+1] = BYTE((112*A - 102*G - 10*B + 32896) >> 8); } } }
      ctx->Unmap(stage, 0); if (reading && !noReader && t - peekAt > int64_t(every) * 10000) { peekAt = t; offer(d, w, w, h); } b->Unlock(); b->SetCurrentLength(w * h * 3 / 2); }
    s->AddBuffer(b); s->SetSampleTime(t); s->SetSampleDuration(int64_t(1e7 / rate)); made++; { std::lock_guard<std::mutex> l(qm); jobs.push_back({s, t, rate}); } SetEvent(ev); return Ok;
  }
};

static void testFeed(const char* file) {                 // NABBED_TEST=<file.h264>: plays a prepared stream as if it were a game
  FILE* f = fopen(file, "rb"); if (!f) return; Bytes e; int c; while ((c = fgetc(f)) != EOF) e.push_back(c); fclose(f); std::vector<Pkt> v; auto cur = std::make_shared<Bytes>(); bool vcl = false, key = false;
  for (auto& n : mux::split(e.data(), e.size())) { int t = mux::type(n, false); if (vcl) { v.push_back({cur, 0, key}); cur = std::make_shared<Bytes>(); vcl = key = false; } const uint8_t sc[] = {0,0,0,1}; cur->insert(cur->end(), sc, sc + 4); cur->insert(cur->end(), n.p, n.p + n.n); if (t == 5 || t == 1) vcl = true; if (t == 5) key = true; } if (vcl) v.push_back({cur, 0, key});
  { std::lock_guard<std::mutex> l(mx); vw = 640; vh = 360; vf = 60; isCodec = 0; gameName = L"Test Game"; } setGame(L"Test Game", true); setGame(L"Valheim", true); setGame(L"Elden Ring", true); setGame(L"Minecraft", false); if (const char* g = getenv("NABBED_GAME")) for (int q = 0; q < kGameCount; q++) if (!strcmp(kGames[q].id, g)) profile = q; reRule(); active = true; session = time(nullptr); int64_t t0 = now100();
  for (size_t i = 0; !quit; i++) { int64_t t = t0 + int64_t(i) * 10000000 / 60; while (now100() < t) Sleep(2); Pkt p = v[i % v.size()]; if (getenv("NABBED_GAP") && i % 120 == 119) { Sleep(900); t0 += 9000000; } p.t = t; push(p); if (const char* y = getenv("NABBED_SAY")) if (i == 1200 || i == 1212) screenSays(i == 1200 ? std::wstring(y, y + strlen(y)) : L"");
    if (shotWanted.exchange(false)) { std::vector<uint8_t> z(1280 * 720 * 4); for (int q = 0; q < 1280 * 720; q++) z[q*4] = uint8_t(90 + q / 1280 / 5), z[q*4+1] = uint8_t(60 + q % 1280 / 12), z[q*4+2] = 190; keepPicture(z.data(), 1280 * 4, 1280, 720); }
    dueMoments(); if (const char* y = getenv("NABBED_HITS")) { int n = atoi(y); static const double at[] = {20, 24, 33, 47, 62}; for (int q = 0; q < n && q < 5; q++) if (i == size_t(at[q] * 60)) moment(q == 1 ? L"Triple kill" : L"Double kill"); } if (!getenv("NABBED_PCM") && i % 6 == 0) { if (!sys.cap) sys.reset(keepSecs() + 30); int16_t z[9600]; double q = i / 60.0, amp = .06 + .5 * std::pow(std::fabs(std::sin(q * 1.3) * std::sin(q * .37 + 1)), 2) + .25 * ((i / 6) % 7 == 0); for (int c = 0; c < 4800; c++) z[c*2] = z[c*2+1] = int16_t(amp * 26000 * std::sin(c * .06)); sys.put(t + 1000000, z, 4800); } } active = false;
}

static void videoThread() {
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST); DWORD ix = 0; AvSetMmThreadCharacteristicsW(L"Capture", &ix);   // Windows keeps a slice of the processor free for this, even under a heavy game
  CoInitializeEx(nullptr, COINIT_MULTITHREADED); MFStartup(MF_VERSION, MFSTARTUP_LITE); if (auto* tf = getenv("NABBED_TEST")) testFeed(tf);
  HWND gw = nullptr; std::unique_ptr<Session> s; HMONITOR mon = nullptr; struct { int quality, res, fps; bool av1; } used = {}; Pacer pace; Rate rate; double now_ = 60; bool fresh = true; int64_t lastGuard = 0, away = 0, lastCheck = 0; HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, 2 /*high resolution*/, TIMER_ALL_ACCESS); if (!timer) timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
  auto end = [&]{ cam::want(false); s.reset(); record(false); shotWanted = false; desk = false; active = false; profile = -1; gw = nullptr; { std::lock_guard<std::mutex> l(sm); spans.clear(); } clearRing(); std::lock_guard<std::mutex> l(mx); gameName.clear(); hdr.clear(); }; bool here = false; int fails = 0, blips = 0; DWORD gpid = 0; int64_t blipLog = 0;
  while (!quit) {
    int64_t t = now100(); dueMoments();
    if (t - lastCheck > 5000000) { lastCheck = t; HWND w = nullptr; HMONITOR m = nullptr; std::wstring name; bool g = !paused && findGame(w, m, name) && allowed(name); if (!g && !paused && cfg.desktop && (!s || desk) && (w = GetShellWindow())) { m = MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY); name = L"Desktop"; g = true; }
      DWORD pid = 0; if (g) GetWindowThreadProcessId(w, &pid);
      if (g && s && (w == gw || pid == gpid) && m == mon) { gw = w; if (!here) { s->enc.key(); fresh = true; } here = true; away = 0; if (!guarded && t - lastGuard > 100000000) { lastGuard = t; guarded = hasAntiCheat(w); } }
      else if (g) { if (pid != gpid || !s) { if (pid != gpid) end(); } s.reset(); s.reset(new Session); { std::lock_guard<std::mutex> l(mx); gameName = name; } guarded = true; desk = cfg.desktop && w == GetShellWindow(); if (s->open(m, desk ? nullptr : w)) { gw = w; gpid = pid; guarded = hasAntiCheat(w); adminGame = !guarded && runsAsAdmin(w); if (adminGame) logf("this game runs as administrator"); mon = m; here = true; away = 0; used = {cfg.quality, cfg.res, cfg.fps, cfg.av1}; fresh = true; { DWORD q = 0; wchar_t pb[1024] = L""; DWORD pn = 1024; GetWindowThreadProcessId(w, &q); if (HANDLE ph = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, q)) { QueryFullProcessImageNameW(ph, 0, pb, &pn); CloseHandle(ph); } profile = gameOf(PathFindFileNameW(pb)); reRule(); if (profile >= 0) logf("known game: %s, triggers %d", kGames[profile].id, triggers(kGames[profile].id)); } active = true; static DWORD sp = 0; if (sp != pid || !session) { sp = pid; FILETIME ft; GetSystemTimeAsFileTime(&ft); session = int64_t(uint64_t(ft.dwHighDateTime) << 32 | ft.dwLowDateTime); } fails = 0; logf("buffering %ls", name.c_str()); cam::want(!desk); } else { end(); if (++fails > 3) Sleep(5000); } }
      else { here = false; shotWanted = false; if (s) { if (!away) away = t; if (paused || !IsWindow(gw) || (t - away > 1200000000ll && !recOn) || (desk && !cfg.desktop)) { logf("stopped"); end(); } } else if (active) end(); }      // keep the moment for 2 min after alt-tab
      if (s && (used.quality != cfg.quality || used.av1 != cfg.av1 || used.res != cfg.res || used.fps != cfg.fps)) { logf("recording settings changed"); end(); gpid = 0; } isAway = s && !here; cam::want(active && !desk); }
    if (!s || !here) { Sleep(s ? 100 : 500); continue; }
    if (fresh) { fresh = false; now_ = s->cap.on() ? double(s->fps) : evenRate(s->hz, s->fps); pace.start(now_, t); rate = Rate(); s->dropped = 0; std::lock_guard<std::mutex> l(mx); vf = int(now_ + .5); logf("screen %.2f Hz, recording %.2f fps", s->hz, now_); }
    int64_t wait = pace.due() - now100(); if (wait > 2000) { LARGE_INTEGER due; due.QuadPart = -wait; if (timer && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) WaitForSingleObject(timer, 100); else Sleep(DWORD(wait / 10000)); }
    auto r = s->frame(pace.due(), float(now_)); if (r == Session::Lost && s->rejoin()) { blips++; if (now100() - blipLog > 100000000) { blipLog = now100(); logf("screen feed interrupted %d times so far, recording kept", blips); } s->enc.key(); continue; }
    if (r != Session::Ok) { logf("capture restart %d", r); s.reset(); Sleep(200); lastCheck = 0; continue; }
    // the new way only hands over some of the game's frames, so it can't tell how fast the game draws: it records at a steady rate that fits the screen, always taking the newest frame
    if (s->count) { const bool sees = !s->cap.on(); if (sees) pace.saw(s->shown, s->count); if (rate.saw(s->shown, s->count)) { double src = rate.steady && rate.hz < s->hz * .97 ? rate.hz : s->hz, v = evenRate(src, s->fps); if (sees && (rate.steady || src == s->hz) && std::fabs(v / now_ - 1) > .01) { now_ = v; pace.step = 1e7 / v; pace.gap = 0; std::lock_guard<std::mutex> l(mx); vf = int(v + .5); logf("game draws %.1f fps%s, recording %.2f", rate.hz, rate.steady ? "" : " (varies)", v); } if (s->dropped) { logf("%d frames missed in 2 s", s->dropped); s->dropped = 0; } } }
    pace.next(now100());
  }
  s.reset(); MFShutdown(); CoUninitialize();
}

static bool cut(int64_t from, int64_t to, Snap& o, std::vector<int64_t>& clock) {   // takes the frames right away, cheap: nothing is copied
  std::lock_guard<std::mutex> l(mx); if (ring.size() < 2) return false; size_t e = ring.size(); while (e > 1 && ring[e-1].t > to) e--; size_t k = e - 1; while (k > 0 && !(ring[k].key && ring[k].t <= from)) k--; while (k < e && !ring[k].key) k++; if (k + 1 >= e) return false;
  o.v.assign(ring.begin() + k, ring.begin() + e); o.hdr = hdr; o.w = vw; o.h = vh; o.codec = isCodec; o.game = gameName; clock.clear(); for (auto& p : o.v) clock.push_back(p.t); return true;
}
static void finish(Snap& o, const std::vector<int64_t>& clock) {   // even picture timing, and sound laid underneath it
  std::vector<int64_t> t; std::vector<float> f; for (auto& p : o.v) { t.push_back(p.a); f.push_back(p.fps); } evenTimes(t, f); for (size_t i = 0; i < t.size(); i++) o.v[i].t = t[i]; size_t total = size_t(t.back() / 625 * 3 + 800); o.pcm.assign(total * 2, 0); std::vector<int16_t> part;
  for (size_t i = 0; i < o.v.size();) { size_t j = i; while (j + 1 < o.v.size() && clock[j+1] - clock[j] < 50000000) j++; size_t at = std::min(total, size_t(t[i] / 625 * 3)), to = j + 1 < o.v.size() ? std::min(total, size_t(t[j+1] / 625 * 3)) : total;   // only long breaks (alt-tab) are cut out
    part.assign((to - at) * 2, 0); sys.mix(clock[i], part); if (cfg.mic) { o.own.resize(total * 2); o.voice.resize(total * 2); std::copy(part.begin(), part.end(), o.own.begin() + at * 2); std::vector<int16_t> v(part.size(), 0); micr.mix(clock[i], v); voiceGain(v); std::copy(v.begin(), v.end(), o.voice.begin() + at * 2); for (size_t k = 0; k < v.size(); k++) part[k] = int16_t(std::clamp(part[k] + v[k], -32768, 32767)); } std::copy(part.begin(), part.end(), o.pcm.begin() + at * 2); i = j + 1; }
}
static int64_t back(int secs) { std::lock_guard<std::mutex> l(mx); if (ring.empty()) return 0; int64_t end = ring.back().a; size_t k = ring.size() - 1; while (k > 0 && ring[k].a > end - secs * 10000000ll) k--; return ring[k].t; }
bool snapshot(int secs, Snap& o) { std::vector<int64_t> c; int64_t f = back(secs); if (!f || !cut(f, INT64_MAX, o, c)) return false; Sleep(90); finish(o, c); return true; }
bool away() { return isAway; } bool inGame() { return active && !desk; }
static double kept() { std::lock_guard<std::mutex> l(mx); return ring.empty() ? 0 : (ring.back().a - ring.front().a) / 1e7; }   // all of the video in memory
double held() { return std::min<double>(cfg.seconds, kept()); }
std::wstring format() { std::lock_guard<std::mutex> l(mx); if (!active) return L""; return std::to_wstring(vh) + L"p, " + std::to_wstring(vf) + L" fps" + (isCodec == 2 ? L", AV1" : L""); }
bool levels(float* o, int n, double secs) {
  int64_t end; { std::lock_guard<std::mutex> l(mx); if (ring.empty()) return false; end = ring.back().t; } std::lock_guard<std::mutex> l(sys.m); if (!sys.cap || !sys.next) return false; int64_t e = end / 625 * 3, a = e - int64_t(secs * 48000), step = int64_t(secs * 48000) / n;
  for (int i = 0; i < n; i++) { int pk = 0; for (int64_t q = a + i * step; q < a + (i + 1) * step; q += 37) if (q >= 0 && q < sys.next && q >= sys.next - sys.cap) pk = std::max(pk, std::abs(int(sys.b[q % sys.cap * 2]))); o[i] = pk / 32768.f; } return true;
}
static void aac(const std::vector<int16_t>& pcm, AacTrack& a) { Aac e; if (!e.open()) return; a.asc = e.asc; e.feed(pcm); e.end(); a.frames.swap(e.out); }
Bytes toMp4(const Snap& s, bool audio) { if (const char* f = audio ? getenv("NABBED_PCM") : nullptr) if (FILE* h = fopen(f, "wb")) { fwrite(s.pcm.data(), 2, s.pcm.size(), h); fclose(h); } std::vector<AacTrack> a(1); if (audio) { aac(s.pcm, a[0]); if (!s.voice.empty()) { a.resize(3); aac(s.own, a[1]); aac(s.voice, a[2]); } } return mux::write(s.v, s.hdr, s.w, s.h, s.codec, a); }
static bool straight(const Snap& s, const std::wstring& f) {   // long clips go to disk piece by piece, so saving one doesn't need gigabytes of memory
  std::vector<AacTrack> a(1); aac(s.pcm, a[0]); if (!s.voice.empty()) { a.resize(3); aac(s.own, a[1]); aac(s.voice, a[2]); } while (!a.empty() && a.back().frames.empty()) a.pop_back(); std::vector<Bytes> asc; for (auto& t : a) asc.push_back(t.asc); mux::Stream st; if (!st.open(_wfopen(f.c_str(), L"wb"), s.v[0], s.hdr, s.w, s.h, s.codec, asc)) return false; std::vector<size_t> at(a.size(), 0);
  for (size_t i = 0; i < s.v.size();) { const size_t e = std::min(s.v.size(), i + 120); st.video(std::vector<Pkt>(s.v.begin() + i, s.v.begin() + e)); i = e; for (size_t k = 0; k < a.size(); k++) { auto& q = a[k].frames; size_t to = e == s.v.size() ? q.size() : std::min(q.size(), size_t(std::max<int64_t>(0, s.v[e].t - s.v[0].t) * 48 / 10000 / 1024)); if (to <= at[k]) continue; st.audio(k, std::vector<Bytes>(q.begin() + at[k], q.begin() + to)); at[k] = to; } if (!st.ok) return false; }
  return st.close(); }
// ---------- saving: one quiet worker with a queue, so nothing is ever skipped because another clip was still being written ----------
struct Save { std::shared_ptr<Picture> pic; std::shared_ptr<Snap> s; std::vector<int64_t> clock; std::shared_ptr<cam::Part> camPart; std::wstring why; bool automatic, done; SYSTEMTIME at; Marks marks; int64_t session; }; static std::mutex jm; static std::deque<Save> jobs_; static HANDLE jobEv; static std::thread jth;
static void note(const std::wstring& file, const Save& j) {   // one line per clip: when its moments happen, so an edit can be ready later
  std::wstring l = std::to_wstring(j.session) + L"\t" + file + L"\t"; wchar_t b[40]; const auto& v = j.s->v; swprintf(b, 40, L"%.3f", (v.back().t - v[0].t) / 1e7); l += b; for (auto& m : j.marks) { size_t i = 0; while (i + 1 < j.clock.size() && j.clock[i] < m.first) i++; if (i >= v.size()) continue; swprintf(b, 40, L"\t%.3f|", (v[i].t - v[0].t) / 1e7); l += b + m.second; } l += L"\n"; std::string u(l.size() * 4, 0); u.resize(WideCharToMultiByte(CP_UTF8, 0, l.c_str(), int(l.size()), &u[0], int(u.size()), nullptr, nullptr)); if (FILE* f = _wfopen((dataDir() + L"\\moments.txt").c_str(), L"ab")) { fwrite(u.data(), 1, u.size(), f); fclose(f); } }
static bool enqueue(std::shared_ptr<Snap> given, int64_t from, int64_t to, const std::wstring& why, bool automatic, const Marks& marks) {
  Save j; j.marks = marks; j.session = session; j.why = why; j.automatic = automatic; j.done = given != nullptr; GetLocalTime(&j.at); if (given) j.s = given; else { j.s = std::make_shared<Snap>(); if (!cut(from, to, *j.s, j.clock)) { logf("nothing to save for %ls", why.c_str()); return false; } j.camPart = cam::take(j.clock); } { std::lock_guard<std::mutex> l(jm); jobs_.push_back(std::move(j)); } SetEvent(jobEv); return true;
}
static void keepPicture(const uint8_t* d, int pitch, int w, int h) { Save j; j.automatic = false; j.done = true; GetLocalTime(&j.at); j.session = session; j.pic = std::make_shared<Picture>(); auto& p = *j.pic; p.w = w; p.h = h; p.px.resize(size_t(w) * h * 3); for (int y = 0; y < h; y++) { const uint8_t* s = d + size_t(y) * pitch; uint8_t* o = &p.px[size_t(y) * w * 3]; for (int x = 0; x < w; x++) o[x*3] = s[x*4], o[x*3+1] = s[x*4+1], o[x*3+2] = s[x*4+2]; } p.game = game(); { std::lock_guard<std::mutex> l(jm); jobs_.push_back(std::move(j)); } SetEvent(jobEv); }
static void saveThread() {
  CoInitializeEx(nullptr, COINIT_MULTITHREADED); MFStartup(MF_VERSION, MFSTARTUP_LITE); SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
  for (;;) { Save j; { std::lock_guard<std::mutex> l(jm); if (!jobs_.empty()) { j = std::move(jobs_.front()); jobs_.pop_front(); } } if (j.pic) { const std::wstring f = stamped(j.pic->game.empty() ? L"Game" : j.pic->game, j.at, L".png"); const bool ok = savePng(*j.pic, f); logf("screenshot %s", ok ? "ok" : "FAILED"); if (!ok) DeleteFileW(f.c_str()); PostMessageW(hMain, WM_APP_SAVED, ok ? 4 : 3, 0); continue; } if (!j.s) { if (quit) break; WaitForSingleObject(jobEv, 1000); continue; }
    Snap& s = *j.s; if (!j.done) { Sleep(90); finish(s, j.clock); } uint64_t size = 0; for (auto& p : s.v) size += p.d->size(); const bool big = size > (devHome() && getenv("NABBED_BIG") ? 1000 : 300000000); Bytes m; if (!big) m = toMp4(s, true); bool ok = false; std::wstring why = j.why; for (auto& c : why) if (wcschr(L"<>:\"/\\|?*+", c)) c = L' ';
    std::wstring tail = (j.automatic ? (why.empty() ? L"" : L" - " + why) + L" auto" : L"") + L".mp4"; std::wstring f = stamped(s.game, j.at, tail), tmp = f + L".part";
    if (big) { ok = straight(s, tmp) && MoveFileExW(tmp.c_str(), f.c_str(), MOVEFILE_REPLACE_EXISTING); if (!ok) DeleteFileW(tmp.c_str()); }
    HANDLE h = m.empty() ? INVALID_HANDLE_VALUE : CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, 0, nullptr); if (h != INVALID_HANDLE_VALUE) { DWORD wr = 0; ok = WriteFile(h, m.data(), DWORD(m.size()), &wr, nullptr) && wr == m.size(); CloseHandle(h); if (ok) ok = MoveFileExW(tmp.c_str(), f.c_str(), MOVEFILE_REPLACE_EXISTING); if (!ok) DeleteFileW(tmp.c_str()); }
    int held_ = 0; for (size_t i = 1; i < s.v.size(); i++) held_ += s.v[i].t - s.v[i-1].t > int64_t(1.5e7 / s.v[i].fps); logf("save %s: %ls %.1f s, %zu bytes, %zu frames at %.1f fps, %d held, %dx%d codec %d", ok ? "ok" : "FAILED", j.automatic ? j.why.c_str() : L"by key", (s.v.back().t - s.v[0].t) / 1e7, big ? size_t(size) : m.size(), s.v.size(), s.v.back().fps, held_, s.w, s.h, s.codec); if (ok) { saved++; note(f, j); tidySoon(); cam::save(f, j.camPart); } PostMessageW(hMain, WM_APP_SAVED, ok, 0); }
  MFShutdown(); CoUninitialize();
}
bool saveClip(std::shared_ptr<Snap> given) { int64_t t = now100(); if (t - lastSave < 5000000) return false; lastSave = t; int64_t f = given ? 0 : back(cfg.seconds); return (given || f) && enqueue(given, f, INT64_MAX, L"", false); }
void start() { { std::lock_guard<std::mutex> l(cam::cm); cam::wLink = cfg.cam; cam::wW = cfg.camW; cam::wH = cfg.camH; cam::wF = cfg.camFps; } loadGames(); reRule(); recEv = CreateEventW(nullptr, FALSE, FALSE, nullptr); rth = std::thread(recordThread); jobEv = CreateEventW(nullptr, FALSE, FALSE, nullptr); jth = std::thread(saveThread); greyEv = CreateEventW(nullptr, FALSE, FALSE, nullptr); wth = std::thread(wordThread); fth = std::thread(friendsThread); vth = std::thread(videoThread); ath = std::thread(audioThread, &sys, false); mth = std::thread(audioThread, &micr, true); }
void stop() { cam::want(false); for (int i = 0; i < 50 && cam::closing; i++) Sleep(100); quit = true; recOn = false; SetEvent(recEv); rth.join(); vth.join(); ath.join(); mth.join(); fth.join(); wth.join(); SetEvent(jobEv); jth.join(); }
}
