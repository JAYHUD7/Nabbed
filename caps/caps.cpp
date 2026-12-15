// Nabbed's caption maker: a small program around whisper.cpp. Nabbed starts it, it writes what it heard, and it closes. It never goes online.
// Run it in the folder with the two models: nabbed-captions sound.pcm words.txt [language] [threads]. The sound is 16 kHz, one channel, 16 bit.
#include <whisper.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include <windows.h>
static const char* const kModel = "speech.bin", * const kVoice = "voice.bin";
int wmain(int n, wchar_t** a) {
  if (n < 3) return 2; std::vector<int16_t> raw; if (FILE* f = _wfopen(a[1], L"rb")) { fseek(f, 0, SEEK_END); const long z = ftell(f); fseek(f, 0, SEEK_SET); raw.resize(z > 0 ? z / 2 : 0); raw.resize(fread(raw.data(), 2, raw.size(), f)); fclose(f); } if (raw.size() < 1600) return 3;
  std::vector<float> pcm(raw.size()); for (size_t i = 0; i < raw.size(); i++) pcm[i] = raw[i] / 32768.f; std::string lang = "auto"; if (n > 3) { lang.clear(); for (const wchar_t* p = a[3]; *p; p++) lang += char(*p); } const int threads = n > 4 ? _wtoi(a[4]) : 4;
  SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS); whisper_log_set([](ggml_log_level, const char*, void*) {}, nullptr); auto cp = whisper_context_default_params(); cp.use_gpu = false; whisper_context* c = whisper_init_from_file_with_params(kModel, cp); if (!c) return 4;
  auto p = whisper_full_default_params(WHISPER_SAMPLING_BEAM_SEARCH); p.beam_search.beam_size = 5; p.language = lang.c_str(); p.n_threads = threads > 0 ? threads : 4; p.print_progress = p.print_realtime = p.print_timestamps = p.print_special = false; p.token_timestamps = true; p.max_len = 1; p.split_on_word = true; p.suppress_nst = true; p.no_context = true; p.vad = true; p.vad_model_path = kVoice; p.vad_params.speech_pad_ms = 120; p.vad_params.min_silence_duration_ms = 250;
  if (whisper_full(c, p, pcm.data(), int(pcm.size()))) { whisper_free(c); return 5; } FILE* o = _wfopen(a[2], L"wb"); if (!o) { whisper_free(c); return 6; } fprintf(o, "captions 1 %s\n", whisper_lang_str(whisper_full_lang_id(c)));
  for (int s = 0; s < whisper_full_n_segments(c); s++) { float sum = 0; int m = 0; const int end = whisper_token_eot(c); for (int t = 0; t < whisper_full_n_tokens(c, s); t++) if (whisper_full_get_token_id(c, s, t) < end) sum += whisper_full_get_token_p(c, s, t), m++; if (!m) continue; std::string w = whisper_full_get_segment_text(c, s); for (auto& x : w) if (x == '\n' || x == '\r' || x == '\t') x = ' '; fprintf(o, "%.2f %.2f %.3f %.3f\t%s\n", whisper_full_get_segment_t0(c, s) / 100., whisper_full_get_segment_t1(c, s) / 100., sum / m, whisper_full_get_segment_no_speech_prob(c, s), w.c_str()); }   // from, to, how sure it is, chance that nobody spoke
  fclose(o); whisper_free(c); return 0; }
