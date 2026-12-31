// AI editing, opt-in: reads this PC's graphics card, gets the model that fits it once (checking every byte), and runs it on the card.
// Clips never leave the computer. It never runs while a game is on: starting a game shuts it down at once.
#include "nabbed.h"
#include <dxgi1_4.h>
#include <winhttp.h>
#include <bcrypt.h>
namespace ai {
struct File { const char* name; const char* url; const char* sha; int64_t size; };
struct Tier { double vram; const wchar_t* label; File model, eye; int moe; };   // vram: GB of the card's own memory it needs. moe: expert layers kept in normal RAM so a big model fits
#define HF(repo, rev, f) "https://huggingface.co/" repo "/resolve/" rev "/" f
static const Tier kTiers[] = {   // biggest first; the first that fits is picked
  {22, L"Best (Gemma 4 26B)", {"gemma-4-26B-A4B-it-UD-Q4_K_M.gguf", HF("unsloth/gemma-4-26B-A4B-it-GGUF", "c099eb48e663fd284577b04978a94ffccb261841", "gemma-4-26B-A4B-it-UD-Q4_K_M.gguf"), "f2c28b3dc4776931ac6f879e11f203dec637ea0f14267a86ec8f6165f63f293f", 16947541728}, {"gemma-4-26B-eye.gguf", HF("unsloth/gemma-4-26B-A4B-it-GGUF", "c099eb48e663fd284577b04978a94ffccb261841", "mmproj-F16.gguf"), "418a6d8723067cd712235facbbc5cba6c8fbbd413fc1292d2aace5a027d5a42f", 1193058784}, 0},
  {14, L"Great (Gemma 4 26B, smaller)", {"gemma-4-26B-A4B-it-UD-Q3_K_M.gguf", HF("unsloth/gemma-4-26B-A4B-it-GGUF", "c099eb48e663fd284577b04978a94ffccb261841", "gemma-4-26B-A4B-it-UD-Q3_K_M.gguf"), "811882f6df81c8ea204a5d382f196d6bd601245091786912d4c70df41cdfa052", 12728497888}, {"gemma-4-26B-eye.gguf", HF("unsloth/gemma-4-26B-A4B-it-GGUF", "c099eb48e663fd284577b04978a94ffccb261841", "mmproj-F16.gguf"), "418a6d8723067cd712235facbbc5cba6c8fbbd413fc1292d2aace5a027d5a42f", 1193058784}, 0},
  {9.5, L"Good (Gemma 4 12B)", {"gemma-4-12b-it-Q4_K_M.gguf", HF("unsloth/gemma-4-12b-it-GGUF", "fc034cfff751157913579611efad8462ac1be606", "gemma-4-12b-it-Q4_K_M.gguf"), "0a270ec9fe6b34f4a0d33992b6135117b484ebc4766ab76b51d4ae8c457e4c42", 7121861440}, {"gemma-4-12b-eye.gguf", HF("unsloth/gemma-4-12b-it-GGUF", "fc034cfff751157913579611efad8462ac1be606", "mmproj-F16.gguf"), "91f086971e56d7a7d8d39e271873fccdb49541bd259d6e02c401a4f1cb7a219e", 175115840}, 0},
  {7.2, L"Basic (Qwen3-VL 8B)", {"Qwen3VL-8B-Instruct-Q4_K_M.gguf", HF("Qwen/Qwen3-VL-8B-Instruct-GGUF", "f982a07559d4a2f6c8744d840bf6fccab30eea96", "Qwen3VL-8B-Instruct-Q4_K_M.gguf"), "67d1659bfe71b89d50b45a4ad1a9e5b997e5bb16ce5da66a6a6167abd569e9e2", 5027784800}, {"Qwen3VL-8B-eye.gguf", HF("Qwen/Qwen3-VL-8B-Instruct-GGUF", "f982a07559d4a2f6c8744d840bf6fccab30eea96", "mmproj-Qwen3VL-8B-Instruct-Q8_0.gguf"), "c6ba85508d82f42590e6eb77d5340369ab6fecf107a7561d809523d8aa5f3bfd", 752289728}, 0}};
#define GH "https://github.com/ggml-org/llama.cpp/releases/download/b13852/"
static const File kCuda[] = {{"llama-b13852-bin-win-cuda-13.5-x64.zip", GH "llama-b13852-bin-win-cuda-13.5-x64.zip", "6d480b942e5b326b58960eb18b8b880f2f370f317048ae5976d59e621ee94f7f", 230857171}, {"cudart-llama-bin-win-cuda-13.5-x64.zip", GH "cudart-llama-bin-win-cuda-13.5-x64.zip", "c2bf4cc202bfbaaa7a0b75f5082457c3811326947bb216059b72839d844e9cba", 426314199}};
static const File kVulkan[] = {{"llama-b13852-bin-win-vulkan-x64.zip", GH "llama-b13852-bin-win-vulkan-x64.zip", "be9ab01bd55391629e8632b16af314a043e6b228c8ede02118f3bea07b31cdf9", 31258848}};

Specs specs() {
  Specs s; Com<IDXGIFactory1> f; if (SUCCEEDED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void**)&f))) { Com<IDXGIAdapter1> a; for (UINT i = 0; f->EnumAdapters1(i, &a) == S_OK; i++) { DXGI_ADAPTER_DESC1 d; if (SUCCEEDED(a->GetDesc1(&d)) && !(d.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) && d.DedicatedVideoMemory / 1073741824. > s.vram) { s.vram = d.DedicatedVideoMemory / 1073741824.; s.gpu = d.Description; s.vendor = int(d.VendorId); } a.reset(); } }   // the card with the most memory of its own; built-in graphics borrow normal RAM and lose
  MEMORYSTATUSEX m = {sizeof m}; if (GlobalMemoryStatusEx(&m)) s.ram = m.ullTotalPhys / 1073741824.; ULARGE_INTEGER fr; if (GetDiskFreeSpaceExW(dataDir().c_str(), &fr, nullptr, nullptr)) s.disk = fr.QuadPart / 1073741824.; return s; }
static const Tier* tierFor(const Specs& s) { for (auto& t : kTiers) if (s.vram + .3 >= t.vram) return &t; return nullptr; }
static std::vector<const File*> filesFor(const Specs& s, const Tier& t) { std::vector<const File*> v; if (s.vendor == 0x10DE) for (auto& f : kCuda) v.push_back(&f); else for (auto& f : kVulkan) v.push_back(&f); v.push_back(&t.model); v.push_back(&t.eye); return v; }   // NVIDIA gets the CUDA engine; AMD and Intel get Vulkan
Pick pick(const Specs& s) { Pick p; const Tier* t = tierFor(s); if (!t) return p; p.ok = true; p.label = t->label; for (auto* f : filesFor(s, *t)) p.bytes += f->size; return p; }

static std::wstring dir() { std::wstring d = dataDir() + L"\\ai"; CreateDirectoryW(d.c_str(), nullptr); return d + L"\\"; }
static std::wstring wide(const char* s) { return std::wstring(s, s + strlen(s)); }
static int64_t sizeOf(const std::wstring& f) { WIN32_FILE_ATTRIBUTE_DATA a = {}; return GetFileAttributesExW(f.c_str(), GetFileExInfoStandard, &a) ? int64_t(a.nFileSizeHigh) << 32 | a.nFileSizeLow : -1; }
static std::wstring doneMark(const File& f) { return dir() + wide(f.name) + L".ok"; }   // written after the bytes check out, so a big file isn't hashed again every start

struct Hash { BCRYPT_ALG_HANDLE a = nullptr; BCRYPT_HASH_HANDLE h = nullptr; Hash() { if (!BCryptOpenAlgorithmProvider(&a, BCRYPT_SHA256_ALGORITHM, nullptr, 0)) BCryptCreateHash(a, &h, nullptr, 0, nullptr, 0, 0); } ~Hash() { if (h) BCryptDestroyHash(h); if (a) BCryptCloseAlgorithmProvider(a, 0); } void add(const void* p, size_t n) { if (h) BCryptHashData(h, (PUCHAR)p, ULONG(n), 0); } std::string hex() { UCHAR o[32] = {}; std::string s; if (h && !BCryptFinishHash(h, o, 32, 0)) for (auto b : o) { char t[3]; snprintf(t, 3, "%02x", b); s += t; } return s; } };

// Streams one file to disk, picking up where an earlier try stopped, and checks every byte at the end.
static bool fetch(const File& f, int64_t& done, int64_t all, std::atomic<int>& pc, std::atomic<bool>& stop) {
  const std::wstring path = dir() + wide(f.name), part = path + L".part"; if (sizeOf(path) == f.size && sizeOf(doneMark(f)) >= 0) { done += f.size; return true; }
  int64_t have = std::max<int64_t>(0, sizeOf(part)); if (have > f.size) { DeleteFileW(part.c_str()); have = 0; }
  Hash h; { FILE* i = have ? _wfopen(part.c_str(), L"rb") : nullptr; std::vector<char> b(1 << 20); int64_t n = 0; size_t r; while (i && n < have && (r = fread(b.data(), 1, size_t(std::min<int64_t>(b.size(), have - n)), i)) > 0) { h.add(b.data(), r); n += r; if (stop) { fclose(i); return false; } } if (i) fclose(i); if (n != have) have = 0; }
  int tries = 0; while (have < f.size) { if (stop) return false; std::wstring w = wide(f.url); wchar_t host[256] = L"", p[4096] = L""; URL_COMPONENTS u = {sizeof u}; u.lpszHostName = host; u.dwHostNameLength = 256; u.lpszUrlPath = p; u.dwUrlPathLength = 4096; if (!WinHttpCrackUrl(w.c_str(), 0, 0, &u) || u.nScheme != INTERNET_SCHEME_HTTPS) return false;
    HINTERNET s = WinHttpOpen(L"Nabbed", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, nullptr, nullptr, 0), c = s ? WinHttpConnect(s, host, u.nPort, 0) : nullptr, r = c ? WinHttpOpenRequest(c, L"GET", p, nullptr, nullptr, nullptr, WINHTTP_FLAG_SECURE) : nullptr; DWORD st = 0, n = sizeof st; bool moved = false;
    const std::wstring range = have ? L"Range: bytes=" + std::to_wstring(have) + L"-\r\n" : L"";
    if (r && WinHttpSendRequest(r, range.empty() ? WINHTTP_NO_ADDITIONAL_HEADERS : range.c_str(), DWORD(-1), nullptr, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr) && WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &st, &n, nullptr) && (st == 200 || st == 206)) {
      if (st == 200 && have) { have = 0; h = Hash(); }   // the server ignored the range: start over
      FILE* o = _wfopen(part.c_str(), have ? L"ab" : L"wb"); std::vector<char> b(1 << 20); DWORD got = 0;
      while (o && !stop) { while (engine::inGame() && !stop) Sleep(500); if (!WinHttpReadData(r, b.data(), DWORD(b.size()), &got) || !got) break; if (fwrite(b.data(), 1, got, o) != got) break; h.add(b.data(), got); have += got; moved = true; pc = int((done + have) * 1000 / std::max<int64_t>(1, all)); if (have > f.size) break; }
      if (o) fclose(o); }
    if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c); if (s) WinHttpCloseHandle(s);
    if (stop) return false; if (have < f.size) { if (moved) tries = 0; if (++tries > 6) { logf("ai: %s stopped downloading (status %lu)", f.name, st); return false; } Sleep(2000 * tries); } }
  if (have != f.size || h.hex() != f.sha) { DeleteFileW(part.c_str()); logf("ai: %s failed its check, it will start over", f.name); return false; }
  if (!MoveFileExW(part.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) return false; if (FILE* m = _wfopen(doneMark(f).c_str(), L"wb")) fclose(m); done += f.size; return true; }

static bool unzip(const File& f) {                         // Windows' own tar unpacks zips; the engine lands in ai\engine
  const std::wstring to = dir() + L"engine"; CreateDirectoryW(to.c_str(), nullptr); wchar_t sys[MAX_PATH]; GetSystemDirectoryW(sys, MAX_PATH); std::wstring exe = std::wstring(sys) + L"\\tar.exe", cmd = L"\"" + exe + L"\" -xf \"" + dir() + wide(f.name) + L"\" -C \"" + to + L"\"";
  STARTUPINFOW su = {sizeof su}; PROCESS_INFORMATION pi = {}; if (!CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &su, &pi)) return false; WaitForSingleObject(pi.hProcess, 300000); DWORD code = 1; GetExitCodeProcess(pi.hProcess, &code); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return code == 0; }

static std::mutex m;
struct Paths { std::wstring engine, model, eye; };
static Paths pathsOf(const Tier& t) {
  const std::wstring d = dir(); Paths p{d + L"engine\\llama-server.exe", d + wide(t.model.name), d + wide(t.eye.name)};
#ifdef NABBED_DEVBUILD
  if (const wchar_t* o = _wgetenv(L"NABBED_AI_DIR")) { const std::wstring r = o; p = {r + L"\\engine\\llama-server.exe", r + L"\\dl\\" + wide(t.model.name), r + L"\\dl\\" + wide(t.eye.name)}; if (sizeOf(p.eye) < 0) p.eye = r + L"\\dl\\mmproj-F16.gguf"; }   // test builds only: files that are already on this PC
#endif
  return p; }
bool ready() { const Specs s = specs(); const Tier* t = tierFor(s); if (!t) return false;
#ifdef NABBED_DEVBUILD
  if (_wgetenv(L"NABBED_AI_DIR")) { const Paths p = pathsOf(*t); return sizeOf(p.engine) > 0 && sizeOf(p.model) > 0 && sizeOf(p.eye) > 0; }
#endif
  for (auto* f : filesFor(s, *t)) if (sizeOf(dir() + wide(f->name)) != f->size || sizeOf(doneMark(*f)) < 0) return false; return sizeOf(dir() + L"engine\\llama-server.exe") > 0; }
bool install(std::atomic<int>& pc, std::atomic<bool>& stop) {
  const Specs s = specs(); const Tier* t = tierFor(s); if (!t) return false; auto v = filesFor(s, *t); int64_t all = 0, done = 0; for (auto* f : v) all += f->size;
  logf("ai: %ls, %.1f GB, picked %ls, %.1f GB to get", s.gpu.c_str(), s.vram, t->label, all / 1073741824.);
  for (auto* f : v) { if (!fetch(*f, done, all, pc, stop)) return false; if (strstr(f->name, ".zip") && !unzip(*f)) { logf("ai: couldn't unpack %s", f->name); return false; } }
  pc = 1000; logf("ai: ready"); return true; }
void remove() { stopServer(); WIN32_FIND_DATAW d; const std::wstring base = dir(); std::function<void(const std::wstring&)> wipe = [&](const std::wstring& p) { HANDLE h = FindFirstFileW((p + L"*").c_str(), &d); if (h == INVALID_HANDLE_VALUE) return; do { const std::wstring n = d.cFileName; if (n == L"." || n == L"..") continue; if (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { wipe(p + n + L"\\"); RemoveDirectoryW((p + n).c_str()); } else DeleteFileW((p + n).c_str()); } while (FindNextFileW(h, &d)); FindClose(h); }; wipe(base); }

// ---------- the running model ----------
static HANDLE proc = nullptr, job = nullptr; static int port = 0; static std::atomic<bool> up{false};
static bool call(const wchar_t* verb, const std::wstring& path, const std::string& body, std::string& out, DWORD wait) {
  if (!port) return false; HINTERNET s = WinHttpOpen(L"Nabbed", WINHTTP_ACCESS_TYPE_NO_PROXY, nullptr, nullptr, 0), c = s ? WinHttpConnect(s, L"127.0.0.1", INTERNET_PORT(port), 0) : nullptr, r = c ? WinHttpOpenRequest(c, verb, path.c_str(), nullptr, nullptr, nullptr, 0) : nullptr; bool ok = false; DWORD st = 0, n = sizeof st;
  if (r) WinHttpSetTimeouts(r, 2000, 2000, int(wait), int(wait));
  if (r && WinHttpSendRequest(r, L"Content-Type: application/json\r\n", DWORD(-1), (void*)body.data(), DWORD(body.size()), DWORD(body.size()), 0) && WinHttpReceiveResponse(r, nullptr) && WinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, nullptr, &st, &n, nullptr)) { char b[16384]; DWORD got; ok = st == 200; while (WinHttpReadData(r, b, sizeof b, &got) && got) out.append(b, got); }
  if (r) WinHttpCloseHandle(r); if (c) WinHttpCloseHandle(c); if (s) WinHttpCloseHandle(s); return ok; }
bool running() { return up; }
bool died() { return proc && WaitForSingleObject(proc, 0) == WAIT_OBJECT_0; }
void stopServer() { std::lock_guard<std::mutex> l(m); up = false; if (proc) { TerminateProcess(proc, 0); WaitForSingleObject(proc, 5000); CloseHandle(proc); proc = nullptr; } if (job) { CloseHandle(job); job = nullptr; } port = 0; }
bool startServer() {                                       // loads the model on the card. Refuses while a game is on
  if (engine::inGame()) return false; std::lock_guard<std::mutex> l(m); if (up && !died()) return true; up = false; if (proc) { CloseHandle(proc); proc = nullptr; } if (job) { CloseHandle(job); job = nullptr; } const Specs s = specs(); const Tier* t = tierFor(s); if (!t || !ready()) return false;
  { static const bool wsa = []{ WSADATA w; return WSAStartup(MAKEWORD(2, 2), &w) == 0; }(); (void)wsa; SOCKADDR_IN a = {}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); SOCKET k = socket(AF_INET, SOCK_STREAM, 0); int len = sizeof a; if (k != INVALID_SOCKET && !bind(k, (sockaddr*)&a, sizeof a) && !getsockname(k, (sockaddr*)&a, &len)) port = ntohs(a.sin_port); if (k != INVALID_SOCKET) closesocket(k); } if (!port) return false;   // a free port, only reachable from this PC
  const Paths at = pathsOf(*t); const std::wstring exe = at.engine, d = exe.substr(0, exe.rfind(L'\\')); std::wstring cmd = L"\"" + exe + L"\" -m \"" + at.model + L"\" --mmproj \"" + at.eye + L"\" -ngl 999 -c 32768 -fa on --jinja --no-webui --parallel 1 --host 127.0.0.1 --port " + std::to_wstring(port);
  if (t->moe) cmd += L" --n-cpu-moe " + std::to_wstring(t->moe);
  job = CreateJobObjectW(nullptr, nullptr); JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {}; li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; if (job) SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);   // closing Nabbed closes it too
  STARTUPINFOW su = {sizeof su}; PROCESS_INFORMATION pi = {}; if (!CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS, nullptr, d.c_str(), &su, &pi)) { logf("ai: couldn't start the engine (%lu)", GetLastError()); return false; }
  if (job) AssignProcessToJobObject(job, pi.hProcess); ResumeThread(pi.hThread); CloseHandle(pi.hThread); proc = pi.hProcess;
  const int64_t t0 = now100(); while (now100() - t0 < 1800000000LL) { if (WaitForSingleObject(proc, 0) == WAIT_OBJECT_0) { DWORD code = 0; GetExitCodeProcess(proc, &code); logf("ai: the engine closed while loading (code %lu)", code); CloseHandle(proc); proc = nullptr; return false; } std::string o; if (call(L"GET", L"/health", "", o, 2000)) { up = true; logf("ai: model loaded in %.1f s", (now100() - t0) / 1e7); return true; } if (engine::inGame()) break; Sleep(400); }
  TerminateProcess(proc, 0); CloseHandle(proc); proc = nullptr; return false; }
bool chat(const std::string& body, std::string& out, DWORD wait) { if (engine::inGame()) { stopServer(); return false; } if (!up && !startServer()) return false; return call(L"POST", L"/v1/chat/completions", body, out, wait); }
void watch() { std::thread([]{ for (;;) { Sleep(1000); if (up && engine::inGame()) { logf("ai: a game started, freeing the card"); stopServer(); } } }).detach(); }   // never shares the card with a game
}
