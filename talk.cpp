// The optional caption add-on: gets it once, checks every byte, and runs it on this PC. Your sound never leaves the computer.
#include "nabbed.h"
#include "talk.h"
namespace talk {
struct File { const wchar_t* name; const char* sha; int64_t size; };
static const File kFiles[] = {
  {L"nabbed-captions.exe", "8e2872304a992ba154c036bb71cb8198d0440bd8db0f1469d71e65461d9455ab", 2114048},
  {L"speech.bin", "422f1ae452ade6f30a004d7e5c6a43195e4433bc370bf23fac9cc591f01a8898", 59707625},
  {L"voice.bin", "29940d98d42b91fbd05ce489f3ecf7c72f0a42f027e4875919a28fb4c04ea2cf", 885098}};
static const char* const kFrom = "https://github.com/JAYHUD7/Nabbed/releases/download/captions-1/";
static std::wstring dir() { std::wstring d = dataDir() + L"\\captions"; CreateDirectoryW(d.c_str(), nullptr); return d + L"\\"; }
static int64_t sizeOf(const std::wstring& f) { WIN32_FILE_ATTRIBUTE_DATA a = {}; return GetFileAttributesExW(f.c_str(), GetFileExInfoStandard, &a) ? int64_t(a.nFileSizeHigh) << 32 | a.nFileSizeLow : -1; }
bool able() { return IsProcessorFeaturePresent(40) != 0; }   // AVX2, in nearly everything since 2013
bool ready() { const std::wstring d = dir(); for (auto& f : kFiles) if (sizeOf(d + f.name) != f.size) return false; return true; }
bool install(std::atomic<int>& pc, std::atomic<bool>& stop) {
  int64_t all = 0, done = 0; for (auto& f : kFiles) all += f.size; const std::wstring d = dir(); for (auto& f : kFiles) { if (stop) return false; if (sizeOf(d + f.name) != f.size) { std::string s, url = kFrom;
#ifdef NABBED_DEVBUILD
      if (auto* t = getenv("NABBED_CAPTIONS")) url = t;
#endif
      for (const wchar_t* p = f.name; *p; p++) url += char(*p); const std::wstring tmp = d + f.name + L".part"; const bool got = setup::get(url, s, f.size + 1, [&](int64_t n) { pc = int((done + n) * 100 / all); return !stop; }); if (!got || int64_t(s.size()) != f.size || setup::sha256(s) != f.sha) { if (!stop) logf("captions: %ls %s", f.name, got ? "failed its check" : "didn't download"); return false; }
      FILE* o = _wfopen(tmp.c_str(), L"wb"); bool ok = o && fwrite(s.data(), 1, s.size(), o) == s.size(); if (o) ok &= !fclose(o); if (!ok || !MoveFileExW(tmp.c_str(), (d + f.name).c_str(), MOVEFILE_REPLACE_EXISTING)) { DeleteFileW(tmp.c_str()); logf("captions: couldn't save %ls", f.name); return false; } } done += f.size; pc = int(done * 100 / all); } logf("captions: add-on ready"); return true; }
bool hear(const std::vector<int16_t>& pcm, std::vector<Word>& out, std::atomic<bool>& stop) {
  out.clear(); if (pcm.size() < 8000) return true; static std::mutex one; std::lock_guard<std::mutex> l(one); const std::wstring d = dir(), in = d + L"sound.pcm", words = d + L"words.txt"; { std::string s; FILE* f = _wfopen((d + kFiles[0].name).c_str(), L"rb"); if (!f) return false; char b[65536]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) s.append(b, n); fclose(f); if (setup::sha256(s) != kFiles[0].sha) { DeleteFileW((d + kFiles[0].name).c_str()); logf("captions: the program changed on disk, it will be downloaded again"); return false; } }
  FILE* f = _wfopen(in.c_str(), L"wb"); if (!f) return false; bool ok = fwrite(pcm.data(), 2, pcm.size(), f) == pcm.size(); ok &= !fclose(f); DeleteFileW(words.c_str()); SYSTEM_INFO si; GetSystemInfo(&si); const int threads = std::clamp(int(si.dwNumberOfProcessors) / 2, 2, 8); std::wstring cmd = L"\"" + d + kFiles[0].name + L"\" sound.pcm words.txt auto " + std::to_wstring(threads); STARTUPINFOW su = {sizeof su}; PROCESS_INFORMATION pi = {}; DWORD code = 1;
  HANDLE job = CreateJobObjectW(nullptr, nullptr); JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {}; li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE; if (job) SetInformationJobObject(job, JobObjectExtendedLimitInformation, &li, sizeof li);   // closing Nabbed closes it too
  const int64_t t0 = now100(); if (ok && CreateProcessW((d + kFiles[0].name).c_str(), &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW | CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS, nullptr, d.c_str(), &su, &pi)) { if (job) AssignProcessToJobObject(job, pi.hProcess); ResumeThread(pi.hThread); const int64_t most = 600000000 + int64_t(pcm.size() / 16000. * 4e7); while (WaitForSingleObject(pi.hProcess, 80) == WAIT_TIMEOUT) if (stop || now100() - t0 > most) { TerminateProcess(pi.hProcess, 99); WaitForSingleObject(pi.hProcess, 3000); break; } GetExitCodeProcess(pi.hProcess, &code); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); } else if (ok) logf("captions: couldn't start, error %lu", GetLastError());
  if (job) CloseHandle(job); std::string s; if (code == 0) if (FILE* i = _wfopen(words.c_str(), L"rb")) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, i)) && s.size() < 4000000) s.append(b, n); fclose(i); } DeleteFileW(in.c_str()); DeleteFileW(words.c_str()); if (stop) return false; if (code == 4 || code == 5) for (auto& k : kFiles) { std::string all; if (FILE* i = _wfopen((d + k.name).c_str(), L"rb")) { std::vector<char> b(1 << 20); size_t n; while ((n = fread(b.data(), 1, b.size(), i)) > 0) all.append(b.data(), n); fclose(i); } if (setup::sha256(all) != k.sha) { logf("captions: %ls is damaged, it will be downloaded again", k.name); DeleteFileW((d + k.name).c_str()); } }
  if (code || s.empty()) { logf("captions: ended with code %lu", code); return false; }
  std::wstring w(s.size() + 1, 0); w.resize(MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), &w[0], int(w.size()))); const auto v = parse(w); out = real(v); logf("captions: %.1f s of sound in %.1f s, kept %d of %d words", pcm.size() / 16000., (now100() - t0) / 1e7, int(out.size()), int(v.size())); return true; }
}
