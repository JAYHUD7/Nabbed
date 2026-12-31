#pragma once
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#undef WINVER
#undef _WIN32_WINNT
#define WINVER 0x0A00
#define _WIN32_WINNT 0x0A00
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <algorithm>
#include <atomic>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include "keep.h"
#include "mux.h"
#include "cut.h"
#include "scan.h"
#include "words.h"
#include "feed.h"
#include "sfx.h"
#include "share.h"
#include "talk.h"

template <class T> struct Com {
  T* p = nullptr; Com() {} Com(const Com& o) : p(o.p) { if (p) p->AddRef(); } Com(Com&& o) noexcept : p(o.p) { o.p = nullptr; } ~Com() { reset(); }
  Com& operator=(const Com& o) { if (o.p) o.p->AddRef(); reset(); p = o.p; return *this; }
  Com& operator=(Com&& o) noexcept { if (this != std::addressof(o)) { reset(); p = o.p; o.p = nullptr; } return *this; }
  void reset() { if (p) { auto q = p; p = nullptr; q->Release(); } }
  T** operator&() { reset(); return &p; } T* operator->() const { return p; } operator T*() const { return p; }
  template <class U> HRESULT as(Com<U>& o) const { return p ? p->QueryInterface(__uuidof(U), (void**)&o) : E_POINTER; }
};

struct Settings {
  int seconds = 15, quality = 1, corner = 1, res = 1080, fps = 60;   // quality 0 small, 1 balanced, 2 best; corner TL TR BL BR
  int theme = 0, volume = 100, style = 1, edSplit = 500, colSplit = 420; bool edOne = false; bool updates = true, ready = true, welcomed = false, portable = false; bool mic = false, dot = true, av1 = false, autostart = false;
  struct Key { UINT mod = MOD_ALT, key = 0; } keys[5] = {{}, {MOD_ALT, 'C'}, {MOD_ALT, 'X'}, {MOD_ALT, 'V'}, {MOD_ALT, 'B'}};   // by kSave, kReplay, kRecord, kShot
  bool desktop = false, chime = false, voiceClips = true; int limit = 0, micVol = 100, sort = 0; std::wstring micId, folder;   // limit: GB, 0 = no limit. folder: empty = Videos\Nabbed
  bool autoMe = false, autoFriends = false, autoGame = false; int picky = 0, packs = 0, tail = 5;   // what may be clipped without a key press: nothing, unless chosen
  std::wstring words, me, discord;                              // your own on-screen triggers ("a|b + c"), and your name in games
  std::map<std::string, std::wstring> names, own;               // by game id: your name in that game (empty: use me), and words just for that game
  std::map<std::string, int> tails;                              // by game id: seconds to keep rolling after a moment, instead of tail
  std::wstring sound;                                  // output to record; empty = choose automatically
  std::wstring ignore;                                 // extra exe names, comma separated
  std::wstring cam; int camW = 1920, camH = 1080, camFps = 30;   // webcam: empty = off. Its picture size and speed
};
extern Settings cfg; enum { kSave = 1, kReplay, kRecord, kShot, kKeys };
void loadSettings(); void saveSettings();
#ifdef NABBED_STUDIO
#define kAppTitle L"Nabbed Studio"
#define kLogName L"\\studio-log.txt"
#define kMainClass L"NabbedStudioMain"
#define kAsset "NabbedStudio.exe"
#define kStudioBuild true
#else
#define kAppTitle L"Nabbed"
#define kLogName L"\\log.txt"
#define kMainClass L"NabbedMain"
#define kAsset "Nabbed.exe"
#define kStudioBuild false
#endif
std::wstring dataDir(), clipsDir(), defaultClips(); void setFolder(const std::wstring&);
#ifdef NABBED_DEVBUILD
const wchar_t* devHome();                                  // local test builds only: a folder to use instead of your real settings and clips
inline bool offscreen() { static const bool h = devHome() && !getenv("NABBED_DEMO"); return h; }   // draws into memory instead of a window, unless someone wants to look around
#else
inline const wchar_t* devHome() { return nullptr; } inline bool offscreen() { return false; }
#endif
int bitrateOf(const Settings&, int w = 0, int h = 0, int fps = 0);
std::wstring logText();
void logf(const char* f, ...);
int64_t now100();

namespace engine {
void setName(const std::string& game, const std::wstring& name);   // your name in one game; empty goes back to the usual one
std::wstring nameIn(int game);                             // by kGames index, -1 for any other game
void setOwn(const std::string& game, const std::wstring& words);   // words to watch for in just this game
void setTail(const std::string& game, int secs);           // 0: the usual Keep rolling after
bool inGame();
int camState();
void setCam(const std::wstring& link, int w, int h, int fps);   // the webcam picked in settings; empty link = off
void camDropped(const std::wstring& clip); void camMoved(const std::wstring& from, const std::wstring& to);   // keep a clip's camera video with it                                            // webcam: 0 off, 1 on, 2 in use by another app, 3 not found, 4 failed
std::vector<std::pair<std::wstring, std::wstring>> cameras();   // name and id of each camera, without opening any                                             // a game is on, not just the desktop
struct Snap { std::vector<Pkt> v; Bytes hdr; int w = 0, h = 0; int codec = 0; std::vector<int16_t> pcm, own, voice; std::wstring game; };
void start(); void stop();
extern std::atomic<bool> paused, active, software, guarded, adminGame;   // guarded: the game has anti-cheat, so nothing is drawn on screen
     // active: buffering a game right now
std::wstring game();
bool snapshot(int seconds, Snap& out);
bool saveClip(std::shared_ptr<Snap> given = nullptr); void record(bool on); bool recording(); double recorded(); void screenshot(); double memory();   // memory: bytes the replay buffer needs at these settings
void moment(const std::wstring& name, double wait = 0, double back = 0);      // something worth keeping just happened
int triggers(const std::string& game); bool chosen(const std::string& id); void setTriggers(const std::string& game, int mask); int playing();   // which of the 20 known games is running, or -1
extern std::atomic<int> screenHz;
std::map<std::wstring, bool> games(); void setGame(const std::wstring&, bool on); void loadGames(); extern std::atomic<int> saved; std::wstring format(); double held(); bool levels(float* out, int n, double secs); bool away(); std::wstring soundName(); void setSound(const std::wstring&); void setMic(const std::wstring&); void setWords(const std::wstring& words, const std::wstring& me); extern std::atomic<bool> noReader; bool anyAuto(); std::vector<std::pair<std::wstring, std::wstring>> soundOutputs(), micInputs();                                       // returns right away; posts WM_APP_SAVED when written
Bytes toMp4(const Snap&, bool audio);
}
namespace store { bool starred(const std::wstring&); void star(const std::wstring&, bool on); void renamed(const std::wstring& from, const std::wstring& to, bool folder); void tidy(); }
namespace feeds { void start(); void stop(); std::wstring prepare(int game, bool on); extern std::atomic<int> heard; }   // official live match data
namespace setup { int begin(const wchar_t* cmd); std::wstring studioExe(); bool studioInstalled(); bool studioCurrent(); bool openInStudio(const std::wstring& clip); void getStudio(const std::wstring& clip); extern std::atomic<int> studioGet, studioPct; bool install(const wchar_t* args); bool installed(); bool canUpdate(); void check(); void checkNow(); void getUpdate(); bool deck(); bool get(const std::string& url, std::string& out, int64_t most, const std::function<bool(int64_t)>& tick); std::string sha256(const std::string&); extern std::atomic<int> update, percent, asked; extern std::atomic<int64_t> askedAt; extern std::wstring latest; }   // update: 1 ready to get, 2 getting it, 3 failed. asked: 1 asking, 2 got an answer, 3 no answer, 4 nothing released yet
namespace phone { std::string start(const std::wstring& file); void stop(); extern std::atomic<int> sent; }
namespace share { std::wstring lock(const std::string& s); std::string unlock(const std::wstring& s); int post(const std::string& to, const std::wstring& file, const std::wstring& name, std::atomic<int>* pc = nullptr); }
namespace talk { bool able(); bool ready(); bool install(std::atomic<int>& pc, std::atomic<bool>& stop); bool hear(const std::vector<int16_t>& pcm, std::vector<Word>& out, std::atomic<bool>& stop); }
namespace ocr { bool ready(); std::wstring read(const std::vector<uint8_t>& gray, int w, int h); std::vector<feed::Word> words(const std::vector<uint8_t>& gray, int w, int h); }
namespace replay { void toggle(); void dot(int how); std::shared_ptr<engine::Snap> showing(); }
namespace library { void open(); void studioEdit(const wchar_t* arg); void refresh(); extern HWND wnd; void hotkeys(); extern bool keyOk[kKeys], armed; bool busy(); void frame(); void moved(const std::wstring& from, const std::wstring& to); extern std::atomic<int> taps; extern std::atomic<bool> relocating; }
#ifdef NABBED_DEVBUILD
namespace library { int script(const wchar_t* file); }
namespace media { void sample(const std::wstring& file, int kind, double secs, int W, int H, int fps); bool rawStream(const std::wstring& in, const std::wstring& out); void first(const std::wstring& file); }
#endif
namespace media {
void restReaders();   // lets go of the graphics device the players share, when the window closes
bool frames(const std::wstring& file, double from, double to, int box, std::atomic<bool>& stop, std::function<bool(double, const std::vector<uint8_t>&, int, int)> got); bool stills(const std::wstring& file, double every, int box, std::atomic<bool>& stop, std::function<void(double, const std::vector<uint8_t>&)> got); bool thumb(const std::wstring& file, const std::wstring& jpg, int W, int H); bool shotThumb(const std::wstring& png, const std::wstring& jpg, int W, int H); bool trim(const std::wstring& in, const std::wstring& out, double from, double to, std::atomic<int>* percent, std::atomic<bool>* stop); bool gif(const std::wstring& in, const std::wstring& out, double from, double to, int W, std::atomic<int>* percent, std::atomic<bool>* stop = nullptr); bool canPlay(int codec); bool canRecordAv1();
struct Player { Player(const std::wstring& file, int boxW, int boxH, bool sound); ~Player(); bool latest(std::vector<uint8_t>& px, int& w, int& h, uint64_t& seq); double pos(); void pause(bool); bool paused(); void seek(double); void range(double from, double to); void pace(double speed, double volume); std::atomic<double> dur{0}; std::atomic<bool> failed{false}, once{false}; bool ended(); struct I; I* i; };   // once: stops at the end instead of starting over
bool shrink(const std::wstring& in, const std::wstring& out, double secs, int64_t maxBytes);
struct Edit { double from = 0, to = 0, speed = 1, volume = 1; bool tall = false; int64_t maxBytes = 0; };   // maxBytes: shrink to fit, 0 = keep the quality
bool render(const std::wstring& in, const std::wstring& out, const Edit&, std::atomic<int>* percent = nullptr, std::atomic<bool>* stop = nullptr);
// the editor
struct Bank { std::mutex m; std::map<std::wstring, cut::Pcm> v; void load(const std::wstring&, double most, std::atomic<bool>* stop); cut::Pcm peek(const std::wstring&); };   // decoded sound, shared by everything that needs it
struct Probe { int w = 0, h = 0; double fps = 60, secs = 0; }; Probe probe(const std::wstring& file); void strip(const std::wstring& file, int want, std::atomic<bool>& stop, std::function<void(double, const std::vector<uint8_t>&, int, int)> got);
struct Frame { std::vector<uint8_t> px; int w = 0, h = 0, part = 0; double at = 0, T = 0; uint64_t id = 0; std::vector<std::shared_ptr<Frame>> lay; };   // at: time in the clip. T: time in the edit
struct Reel { Reel(const cut::Project&, std::shared_ptr<Bank>, int boxW, int boxH); ~Reel(); void set(const cut::Project&); void seek(double); void play(bool); bool playing(); double pos(); bool shot(std::shared_ptr<Frame>& now, std::shared_ptr<Frame>& next); std::atomic<bool> failed{false}; std::atomic<float> meter[26] = {}; std::atomic<float> lufs[3] = {}; std::atomic<int> lufsReset{0}; struct I; I* i; };   // meter: loudest sample per mixer bus, left then right, master last; the screen reads and fades them

bool study(const std::wstring& file, const std::vector<Rule>& rules, scan::Signs& out, std::atomic<int>* percent, std::atomic<bool>* stop, Bank* bank = nullptr, const feed::Area* area = nullptr, const std::wstring& me = L"");   // area: where the kill feed is. Watches and listens to a whole clip
bool build(const cut::Project&, const std::wstring& out, std::atomic<int>* percent, std::atomic<bool>* stop); extern std::atomic<int> builtOn; extern std::atomic<float> loudOut;   // the last edit: 1 made on the graphics card, 2 on the processor
void play(const engine::Snap&, HWND w, std::atomic<bool>& quit, std::function<void(const uint8_t*, int, int)> frame, int fw, int fh);
}
extern HWND hMain;
constexpr UINT WM_APP_SAVED = WM_APP + 1, WM_APP_TRAY = WM_APP + 2, WM_APP_OPEN = WM_APP + 3, WM_APP_THUMB = WM_APP + 4, WM_APP_DECK = WM_APP + 10, WM_APP_STATUS = WM_APP + 11;
