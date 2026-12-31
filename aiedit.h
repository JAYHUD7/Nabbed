// AI editing: a model on this PC watches a clip, then writes a plan for the edit (ask.h carries it out). Part of library.cpp, included after auto.h.
// One job at a time, all of it off the window's thread. Only deliver() touches the edit, and it runs on the window's thread.
namespace aiEdit {
struct Event { double t = 0; std::string kind, note; };
struct Work { CP c; std::wstring slot, request; std::vector<std::wstring> said; cut::Project now; bool have = false, fresh = false; std::vector<std::wstring> taste; };   // now: the edit as it was when asked
struct Ready_ { std::wstring slot, file, say; std::string plan; double secs = 0; bool fresh = false, wantsCaptions = false; cut::Project base; };
static std::mutex m; static State st; static std::atomic<bool> working{false}, stopping{false}, idling{false}; static std::atomic<int64_t> used{0}; static std::map<std::wstring, std::vector<Msg>> log_; static std::map<std::wstring, std::vector<cut::Project>> before; static std::unique_ptr<Ready_> ready_; static CP last;
static constexpr double kLongest = 180;                    // seconds of clip it will watch
static const wchar_t* const kCard = L"Your graphics card hit an error running the AI. If it's overclocked, try lowering the overclock.";

static void set(int what, int percent, const std::wstring& message) { { std::lock_guard<std::mutex> l(m); st.what = what; st.percent = percent; st.message = message; } if (wnd) PostMessageW(wnd, WM_APP_THUMB, 0, 0); }
static void add(const std::wstring& slot, bool me, const std::wstring& s) { std::lock_guard<std::mutex> l(m); auto& v = log_[slot]; v.push_back({me, s}); if (v.size() > 100) v.erase(v.begin()); }
static State state() { std::lock_guard<std::mutex> l(m); return st; }
static std::wstring slotNow() { return E ? E->slot : last ? last->path : std::wstring(); }
static std::vector<Msg> history() { const std::wstring s = slotNow(); std::lock_guard<std::mutex> l(m); auto i = log_.find(s); return i == log_.end() ? std::vector<Msg>() : i->second; }
static bool busy() { return working; }

// ---------- what the user said they always want ----------
static std::wstring tasteFile() { const std::wstring d = dataDir() + L"\\ai"; CreateDirectoryW(d.c_str(), nullptr); return d + L"\\taste.txt"; }
static std::vector<std::wstring> tastes() { std::vector<std::wstring> v; const std::wstring s = readText(tasteFile()); for (size_t i = 0; i < s.size();) { size_t e = s.find(L'\n', i); if (e == std::wstring::npos) e = s.size(); if (e > i) v.push_back(s.substr(i, e - i)); i = e + 1; } return v; }
static void remember(const std::wstring& request) {
  std::wstring low = request; for (auto& c : low) c = c == 0x2019 ? L'\'' : wchar_t(towlower(c)); bool lasting = false; for (auto* w : {L"always", L"never", L"don't ever", L"dont ever", L"from now on"}) lasting |= low.find(w) != std::wstring::npos; if (!lasting) return;
  const std::wstring one = ask::line(request, 160); auto v = tastes(); v.erase(std::remove(v.begin(), v.end(), one), v.end()); v.push_back(one); while (v.size() > 20) v.erase(v.begin()); std::wstring s; for (auto& x : v) s += x + L"\n"; writeText(tasteFile(), s); }

// ---------- talking to the model ----------
static std::string base64(const std::vector<uint8_t>& d) { static const char* k = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; std::string o; o.reserve((d.size() + 2) / 3 * 4); for (size_t i = 0; i < d.size(); i += 3) { const unsigned n = unsigned(d[i]) << 16 | (i + 1 < d.size() ? unsigned(d[i+1]) << 8 : 0) | (i + 2 < d.size() ? d[i+2] : 0); o += k[n >> 18]; o += k[n >> 12 & 63]; o += i + 1 < d.size() ? k[n >> 6 & 63] : '='; o += i + 2 < d.size() ? k[n & 63] : '='; } return o; }
static void waitForGame(int percent) { if (!engine::inGame()) return; const State was = state(); ai::stopServer(); set(Paused, percent, L"Paused: close your game to keep going"); while (engine::inGame() && !stopping) Sleep(1000); if (!stopping) set(was.what, was.percent, was.message); }
// Sends one request and reads the answer's JSON. A game pauses it; anything else wrong ends the job with a message in why.
static bool model(const std::string& messages, const std::string& schema, double temperature, int percent, std::string& content, std::wstring& why) {
  const std::string body = "{\"messages\":" + messages + ",\"temperature\":" + (temperature < .25 ? "0.2" : "0.3") + ",\"max_tokens\":4000,\"response_format\":{\"type\":\"json_schema\",\"json_schema\":{\"name\":\"a\",\"schema\":" + schema + "}},\"chat_template_kwargs\":{\"enable_thinking\":false},\"cache_prompt\":false}";
  for (;;) {
    waitForGame(percent); if (stopping) return false; std::string out; const bool ok = ai::chat(body, out, 600000); used = now100();
    if (ok) { ask::J j; const ask::J* c = nullptr; if (ask::parse(out, j)) if (const ask::J* l = j.get("choices"); l && !l->a.empty()) if (const ask::J* x = l->a[0].get("message")) c = x->get("content"); if (c && c->kind == ask::J::Str) { content = c->s; return true; } why = L"The AI couldn't answer. Settings, Copy log has the details."; return false; }
    if (engine::inGame()) continue; if (stopping) return false; const bool card = ai::died() || !ai::running() || out.find("ompute error") != std::string::npos || out.find("failed to decode") != std::string::npos; logf("ai: no answer%s: %.300s", card ? " (engine error)" : "", out.c_str()); why = card ? kCard : L"The AI couldn't answer. Settings, Copy log has the details."; ai::stopServer(); return false; } }

static const char* const kKinds[] = {"kill", "death", "multikill", "headshot", "clutch", "funny", "dull", "other"};
static std::string eventsJson(const std::vector<Event>& v) { std::string o = "["; char b[40]; for (size_t i = 0; i < v.size(); i++) { snprintf(b, 40, "%.2f", v[i].t); o += std::string(i ? "," : "") + "{\"t\":" + b + ",\"kind\":" + ask::quote(v[i].kind) + ",\"note\":" + ask::quote(v[i].note) + "}"; } return o + "]"; }
static void readEvents(const ask::J* l, std::vector<Event>& v) { if (!l || l->kind != ask::J::List) return; for (auto& x : l->a) { const ask::J *t = x.get("t"), *k = x.get("kind"), *n = x.get("note"); if (t && t->kind == ask::J::Num && k && n && v.size() < 600) v.push_back({t->n, k->s, n->s}); } }
static std::wstring eventsFile(const std::wstring& clip) { WIN32_FILE_ATTRIBUTE_DATA a = {}; GetFileAttributesExW(clip.c_str(), GetFileExInfoStandard, &a); wchar_t n[60]; swprintf(n, 60, L"\\thumbs\\%016llx-%x.ai", (unsigned long long)key(clip), UINT(a.nFileSizeLow)); return dataDir() + n; }

// Looks at the clip a few seconds at a time and lists what happens. Kept beside the clip's other scan, so asking again never watches twice.
static bool see(const Work& w, std::vector<Event>& events, std::wstring& why) {
  const std::wstring cache = eventsFile(w.c->path); int done = 0;
  { ask::J j; if (ask::parse(ask::narrow(readText(cache)), j)) { const ask::J *d = j.get("done"), *all = j.get("all"); if (d && d->kind == ask::J::Num) { done = int(d->n); readEvents(j.get("events"), events); if (all && all->b) return true; } } }
  set(Watching, 0, L"Watching your clip"); std::vector<std::pair<double, std::string>> frames;
  for (;;) { waitForGame(0); if (stopping) return false; frames.clear(); std::atomic<bool> stop{false}; const bool ok = media::stills(w.c->path, .5, 640, stop, [&](double t, const std::vector<uint8_t>& jpg) { frames.push_back({t, base64(jpg)}); if (stopping || engine::inGame()) stop = true; }); if (stopping) return false; if (stop) continue; if (!ok || frames.empty()) { why = L"This clip can't be read."; return false; } break; }
  const std::string game = ask::narrow(w.c->game), look = "You are watching a video game clip (" + game + ") as stills taken every half second, each labelled with its time in seconds. List what happens: every kill by the player (hit marker, kill feed line, enemy dropping, +XP or medal popups), deaths, multi-kills, clutch or funny moments, and dull stretches (walking, menus, looting). One event for each thing that happens, not one for each still. Be exact about times; only report what you can see.";
  std::string kinds; for (int i = 0; i < 8; i++) kinds += std::string(i ? "," : "") + "\"" + kKinds[i] + "\"";
  const std::string schema = "{\"type\":\"object\",\"properties\":{\"events\":{\"type\":\"array\",\"maxItems\":24,\"items\":{\"type\":\"object\",\"properties\":{\"t\":{\"type\":\"number\"},\"kind\":{\"type\":\"string\",\"enum\":[" + kinds + "]},\"note\":{\"type\":\"string\",\"maxLength\":120}},\"required\":[\"t\",\"kind\",\"note\"]}},\"summary\":{\"type\":\"string\",\"maxLength\":300}},\"required\":[\"events\",\"summary\"]}";
  const int chunks = int((frames.size() + 11) / 12); const int64_t t0 = now100();
  for (int k = done; k < chunks; k++) { const int pc = k * 100 / chunks; set(Watching, pc, L"Watching your clip"); std::string content = "[{\"type\":\"text\",\"text\":" + ask::quote(look) + "}";
    for (size_t i = size_t(k) * 12; i < frames.size() && i < size_t(k + 1) * 12; i++) { char t[40]; snprintf(t, 40, "t=%.1fs", frames[i].first); content += std::string(",{\"type\":\"text\",\"text\":\"") + t + "\"},{\"type\":\"image_url\",\"image_url\":{\"url\":\"data:image/jpeg;base64," + frames[i].second + "\"}}"; }
    content += "]"; std::string answer; bool read = false; for (int tries = 0; tries < 2 && !read; tries++) { if (!model("[{\"role\":\"user\",\"content\":" + content + "}]", schema, .2, pc, answer, why)) return false; ask::J j; if ((read = ask::parse(answer, j))) readEvents(j.get("events"), events); }
    writeText(cache, ask::wide("{\"done\":" + std::to_string(k + 1) + ",\"all\":" + (k + 1 == chunks ? "true" : "false") + ",\"events\":" + eventsJson(events) + "}")); }
  logf("ai: watched %d stills in %.0f s, %d events", int(frames.size()), (now100() - t0) / 1e7, int(events.size())); return true; }

static std::string loudness(const std::wstring& file) {     // every quarter second, 1 is the loudest
  media::Bank bank; bank.load(file, kLongest + 1, &stopping); const auto p = bank.peek(file); if (!p || p->empty()) return "[]"; std::vector<double> v; const size_t step = 12000 * 2; double top = 1e-9;
  for (size_t i = 0; i < p->size(); i += step) { double s = 0; const size_t e = std::min(p->size(), i + step); for (size_t k = i; k < e; k++) s += double((*p)[k]) * (*p)[k]; v.push_back(std::sqrt(s / double(e - i))); top = std::max(top, v.back()); }
  std::string o = "["; char b[16]; for (size_t i = 0; i < v.size(); i++) { snprintf(b, 16, "%.2f", v[i] / top); o += std::string(i ? "," : "") + b; } return o + "]"; }

static const char* const kEditor =
  "You are a top short-form video editor. You turn one game clip into a vertical 9:16 video people watch to the end. You answer with a plan in JSON.\n"
  "All times are seconds in the original clip (the times in the events). Never work out times in the edit yourself.\n"
  "- keep: the stretches of the clip to keep, in order. Open on action within the first second. Keep only the best stretch, usually 6 to 15 seconds, and NEVER less than 6 seconds in total unless the whole clip is shorter. Cut menus, loading, black screens and walking.\n"
  "- slow: a smooth slow-motion ramp, only for the moment that earns it (the last kill of a multi-kill). Often one, sometimes none. 'at' is the moment, 'low' the speed, 'hold' seconds held.\n"
  "- zoom: a short punch-in on the key kill. 'zoom' is how much closer (1.1 to 2), 'hold' how long.\n"
  "- hook: one short line shown at the top for the first 2 seconds. No emoji spam, not cringe. Empty string for none.\n"
  "- fade_out: end on a fade.\n"
  "- say: one short plain sentence telling the user what you did or changed.\n"
  "Leave captions, tone, music_volume, game_volume, shape and split out unless the user asks for them or they are already in the current plan.\n"
  "Don't add effects for their own sake. The user's requests and remembered preferences come before these rules, except the 6 second minimum.";

// The whole pipeline for one request. Returns what went wrong, or nothing.
static std::wstring run(Work& w) {
  const media::Probe pb = media::probe(w.c->path); if (!(pb.secs > 0) || pb.w <= 0) return L"This clip can't be read."; if (pb.secs > kLongest) return L"That clip is too long for AI editing. Trim it to under 3 minutes first.";
  cut::Project look; const bool looked = cut::unpack(readText(editPath(L"look " + w.c->game)), look); cut::Project base; base.files = {w.c->path}; cut::base(base, looked ? &look : nullptr); cut::Part q = cut::shaped(looked ? &look : nullptr); q.from = 0; q.to = pb.secs; if (pb.h > pb.w) q.a.zoom = 1; base.parts = {q};
  if (!w.have) w.now = base, w.fresh = true;
  std::vector<Event> events; std::wstring why; if (!see(w, events, why)) return why;
  set(Thinking, 100, w.request.empty() ? L"Planning the edit" : L"Making your change"); const std::string loud = loudness(w.c->path); const std::wstring tag = w.c->kind == store::Auto ? tagOf(*w.c) : std::wstring();
  char secs[40]; snprintf(secs, 40, "%.2f", pb.secs); std::string user = "The clip is " + std::string(secs) + " seconds of " + ask::narrow(w.c->game) + ".\nWhat happens in it (from watching it): " + eventsJson(events) + "\nLoudness every 0.25 s (1 = loudest): " + loud + "\nIt was saved because: " + (tag.empty() ? std::string("the player pressed the save key") : ask::narrow(tag)) + "\n";
  user += "How the edit looks now (times here are edit times, only for your information):\n" + ask::narrow(ask::describe(w.now));
  if (!w.taste.empty()) { user += "Things this user always wants:\n"; for (auto& t : w.taste) user += "- " + ask::narrow(t) + "\n"; }
  if (!w.request.empty()) { if (!w.said.empty()) { user += "Earlier requests in this chat:\n"; for (auto& s : w.said) user += "- " + ask::narrow(s) + "\n"; } if (!w.fresh) user += "Current plan: " + ask::planOf(w.now) + "\nReturn the whole plan again with only what the request needs changed.\n"; user += "The user asks: " + ask::narrow(w.request) + "\n"; } else user += "Make the edit.\n";
  std::string messages = "[{\"role\":\"system\",\"content\":" + ask::quote(kEditor) + "},{\"role\":\"user\",\"content\":" + ask::quote(user) + "}";
  for (int tries = 0;; tries++) { std::string answer; if (!model(messages + "]", ask::planSchema(), .3, 100, answer, why)) return why;
    cut::Project trial = w.now; const ask::Result r = ask::plan(trial, answer, pb.secs); logf("ai: plan %s", answer.c_str());
    if (r.ok) { auto d = std::make_unique<Ready_>(); d->slot = w.slot; d->file = w.c->path; d->say = r.said; d->plan = answer; d->secs = pb.secs; d->fresh = w.request.empty(); d->base = base; ask::J j; if (ask::parse(answer, j)) if (const ask::J* c = j.get("captions")) d->wantsCaptions = c->b; std::lock_guard<std::mutex> l(m); ready_ = std::move(d); return L""; }
    logf("ai: that plan didn't work: %ls", r.err.c_str()); if (tries >= 2) return L"The AI couldn't make a good edit of this clip. Try asking another way.";
    messages += ",{\"role\":\"assistant\",\"content\":" + ask::quote(answer) + "},{\"role\":\"user\",\"content\":" + ask::quote("That plan can't be used: " + ask::narrow(r.err) + " Send a corrected whole plan.") + "}"; } }

static void deliver();
static void rest() {                                        // gives the graphics memory back after a few quiet minutes
  if (idling.exchange(true)) return; std::thread([]{ for (;;) { Sleep(5000); if (!working && now100() - used > 1800000000LL) { ai::stopServer(); break; } } idling = false; }).detach(); }
static bool begin(CP c, const std::wstring& request) {
  if (!c || working.exchange(true)) return false; const std::wstring slot = E && E->c == c ? E->slot : c->path; last = c; stopping = false;
  auto no = [&](const std::wstring& why) { set(Failed, 0, why); add(slot, false, why); working = false; return false; };
  if (!cfg.ai || !ai::ready()) return no(L"Turn on AI editing in Settings first.");
  Work w; w.c = c; w.slot = slot; w.request = request; w.fresh = false; { std::lock_guard<std::mutex> l(m); for (auto& x : log_[slot]) if (x.me) w.said.push_back(x.text); if (w.said.size() > 6) w.said.erase(w.said.begin(), w.said.end() - 6); }
  cut::Project p; if (E && E->slot == slot) p = E->p, w.have = true; else w.have = cut::unpack(readText(editPath(slot)), p) && !p.files.empty();
  if (w.have) { bool other = p.files.empty() || p.files[0] != c->path; for (auto& q : p.parts) other |= q.src != 0; if (other) return no(L"AI editing works on one clip at a time."); if (request.empty()) { p.words.erase(std::remove_if(p.words.begin(), p.words.end(), [](const cut::Words& x) { return !x.all; }), p.words.end()); } w.now = p; }
  if (!request.empty()) remember(request), add(slot, true, request); w.taste = tastes(); set(Watching, 0, L"Starting the AI");
  std::thread([w]() mutable { CoInitializeEx(nullptr, COINIT_MULTITHREADED); MFStartup(MF_VERSION, MFSTARTUP_LITE); const std::wstring why = run(w); used = now100();
    if (stopping) set(Idle, 0, L"Stopped."); else if (!why.empty()) { add(w.slot, false, why); set(Failed, 0, why); } else if (wnd) PostMessageW(wnd, WM_APP_THUMB, 21, 0); else deliver();
    working = false; if (wnd) PostMessageW(wnd, WM_APP_THUMB, 0, 0); rest(); MFShutdown(); CoUninitialize(); }).detach(); return true; }
static bool start(CP c) { return begin(c, L""); }
static bool ask(const std::wstring& request) { std::wstring r = request; while (!r.empty() && r.back() <= 32) r.pop_back(); if (r.empty()) return false; return begin(E ? E->c : last, r); }
static void cancel() { if (!working) return; stopping = true; set(Idle, 0, L"Stopped."); std::thread(ai::stopServer).detach(); }

static void show(const std::wstring& slot, const cut::Project& p) {   // puts an edit on screen if its clip is open, and saves it either way
  if (E && E->slot == slot) { mark(); E->p = p; E->word = -1; E->line = -1; E->typing = false; tidyAll(); touch(); E->reel->seek(0); E->reel->play(true); } else writeText(editPath(slot), cut::pack(p)); }
static void deliver() {
  std::unique_ptr<Ready_> d; { std::lock_guard<std::mutex> l(m); d = std::move(ready_); } if (!d) return;
  cut::Project cur; if (E && E->slot == d->slot) cur = E->p; else if (!cut::unpack(readText(editPath(d->slot)), cur) || cur.files.empty()) cur = d->base; if (cur.files.empty() || cur.files[0] != d->file) cur = d->base; const cut::Project was = cur;
  if (d->fresh) cur.words.erase(std::remove_if(cur.words.begin(), cur.words.end(), [](const cut::Words& x) { return !x.all; }), cur.words.end());
  const ask::Result r = ask::plan(cur, d->plan, d->secs); if (!r.ok) { add(d->slot, false, r.err); set(Failed, 0, r.err); return; }
  { std::lock_guard<std::mutex> l(m); auto& v = before[d->slot]; v.push_back(was); if (v.size() > 40) v.erase(v.begin()); }
  show(d->slot, cur); std::wstring s = r.said; if (d->wantsCaptions && cur.said.empty()) s += L" For captions, use Make captions in the Text tab first."; add(d->slot, false, s); set(Done, 100, s); }
static bool canUndo() { const std::wstring s = slotNow(); std::lock_guard<std::mutex> l(m); auto i = before.find(s); return i != before.end() && !i->second.empty(); }
static bool undo() {                                        // back to how it was before the AI's last change
  if (working) return false; const std::wstring s = slotNow(); cut::Project p; { std::lock_guard<std::mutex> l(m); auto i = before.find(s); if (i == before.end() || i->second.empty()) return false; p = i->second.back(); i->second.pop_back(); } show(s, p); add(s, false, L"Undid my last change."); set(Idle, 0, L""); return true; }
}

// ---------- the editor's one-time suggestion ----------
static bool nudgeCounted = false, nudgeClosed = false;
static void aiOnEditorOpen() { nudgeCounted = nudgeClosed = false; }
static bool aiNudge() { return !cfg.ai && !nudgeClosed && (cfg.aiNudges < 2 || nudgeCounted) && !engine::inGame(); }
static void aiNudgeSeen(bool dismissForever) { if (dismissForever) cfg.aiNudges = 2, nudgeClosed = true; else if (!nudgeCounted) cfg.aiNudges = std::min(2, cfg.aiNudges + 1), nudgeCounted = true; else return; saveSettings(); }
static void openAiSettings() { nudgeClosed = true; closeEditor(); go(4); }
