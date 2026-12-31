// AI editing: a model on this PC watches a clip, then writes a plan for the edit (ask.h carries it out). Part of library.cpp, included after auto.h.
// One job at a time, all of it off the window's thread. Only deliver() touches the edit, and it runs on the window's thread.
namespace aiEdit {
struct Event { double t = 0; std::string kind, note; };
struct Work { CP c; std::wstring slot, request; std::vector<std::wstring> said; cut::Project now; bool have = false, fresh = false; std::vector<std::wstring> taste; };   // now: the edit as it was when asked
struct Ready_ { std::wstring slot, file, say; std::string plan; double secs = 0; bool fresh = false, wantsCaptions = false; cut::Project base; };
static std::mutex m; static State st; static std::atomic<bool> working{false}, stopping{false}, idling{false}; static std::atomic<int64_t> used{0}; static std::map<std::wstring, std::vector<Msg>> log_; static std::map<std::wstring, std::vector<cut::Project>> before; static std::unique_ptr<Ready_> ready_; static CP last;
static constexpr double kLongest = 600;                    // seconds of clip it will watch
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
static std::wstring eventsFile(const std::wstring& clip) { WIN32_FILE_ATTRIBUTE_DATA a = {}; GetFileAttributesExW(clip.c_str(), GetFileExInfoStandard, &a); wchar_t n[60]; swprintf(n, 60, L"\\thumbs\\%016llx-%x.ai2", (unsigned long long)key(clip), UINT(a.nFileSizeLow)); return dataDir() + n; }

// Looks at the clip a few seconds at a time and lists what happens. Kept beside the clip's other scan, so asking again never watches twice.
static bool see(const Work& w, std::vector<Event>& events, std::wstring& why) {
  const std::wstring cache = eventsFile(w.c->path); int done = 0;
  std::string of;   // which stills a half-done watch was using: it only carries on with the same ones
  { ask::J j; if (ask::parse(ask::narrow(readText(cache)), j)) { const ask::J *d = j.get("done"), *all = j.get("all"); if (all && all->b) { readEvents(j.get("events"), events); return true; } if (d && d->kind == ask::J::Num) { const ask::J* o = j.get("of"); of = o && o->kind == ask::J::Str ? o->s : "?"; done = int(d->n); readEvents(j.get("events"), events); } } }
  set(Watching, 0, L"Finding the action"); const double secs = media::probe(w.c->path).secs; std::vector<std::pair<double, double>> parts;   // the quick scan finds the fights from sound, hits and movement; the AI only looks at those
  if (secs > 40) { auto s = learn(w.c->path, w.c->game, true); for (int i = 0; i < 50 && s->state < 2 && !stopping; i++) Sleep(100);   // the full scan reads text in every frame and is slow on a long match: use it only if it's already done
    if (s->state < 2) { media::Bank bank; bank.load(w.c->path, kLongest + 1, &stopping); if (const auto pc = bank.peek(w.c->path); pc && !pc->empty()) {   // otherwise the sound alone: gunfire and fights are the loud parts
      std::vector<double> v; const size_t step = 12000 * 2; for (size_t i = 0; i < pc->size(); i += step) { double q = 0; const size_t e = std::min(pc->size(), i + step); for (size_t k = i; k < e; k++) q += double((*pc)[k]) * (*pc)[k]; v.push_back(std::sqrt(q / double(e - i))); }
      std::vector<double> sorted = v; std::sort(sorted.begin(), sorted.end()); for (double q : {.72, .85, .93, .97}) { parts.clear(); const double line = sorted[std::min(sorted.size() - 1, size_t(sorted.size() * q))]; for (size_t i = 0; i < v.size(); i++) if (v[i] >= line && v[i] > 1e-3) parts.push_back({std::max(0., i * .25 - 3), std::min(secs, i * .25 + 2.5)}); double cover = 0, end = -1; for (auto& p : parts) { cover += std::max(0., p.second - std::max(p.first, end)); end = std::max(end, p.second); } if (cover < secs * .55) break; } } }   // loud enough to stand out, raised until it picks out the fights
    else { for (auto& f : s->clip.found.fights) parts.push_back({std::max(0., f.from - 2.5), std::min(secs, f.to + 2.5)}); for (double t : s->clip.signs.kills) parts.push_back({std::max(0., t - 3), std::min(secs, t + 2)}); for (double t : s->clip.signs.deaths) parts.push_back({std::max(0., t - 2), std::min(secs, t + 1)}); }
    std::sort(parts.begin(), parts.end()); std::vector<std::pair<double, double>> m; for (auto& p : parts) if (!m.empty() && p.first <= m.back().second + 1) m.back().second = std::max(m.back().second, p.second); else m.push_back(p); parts = m; double tot = 0; for (auto& p : parts) tot += p.second - p.first; if (tot > secs * .7) parts.clear();
    logf("ai: the scan found %d action parts, %.0f s of %.0f s", int(parts.size()), tot, secs); }
  { std::string now = std::to_string(parts.size()); for (auto& p : parts) now += "," + std::to_string(int(p.first)); if (done && of != now) { done = 0; events.clear(); } of = now; }
  auto inside = [&](double t) { if (parts.empty()) return true; for (auto& p : parts) if (t >= p.first && t <= p.second) return true; return false; };
  set(Watching, 0, L"Watching the action"); std::vector<std::pair<double, std::string>> frames; const double every = parts.empty() && secs > 150 ? 1. : .5;
  for (;;) { waitForGame(0); if (stopping) return false; frames.clear(); std::atomic<bool> stop{false}; const bool ok = media::stills(w.c->path, every, 640, stop, [&](double t, const std::vector<uint8_t>& jpg) { if (inside(t)) frames.push_back({t, base64(jpg)}); if (stopping || engine::inGame()) stop = true; }); if (stopping) return false; if (stop) continue; if (!ok || frames.empty()) { why = L"This clip can't be read."; return false; } break; }
  const std::string game = ask::narrow(w.c->game), look = "You are watching a video game clip (" + game + ") as stills taken every " + std::string(every > .75 ? "second" : "half second") + (parts.empty() ? std::string() : " from the action parts only (quiet stretches were skipped, so times jump)") + ", each labelled with its time in seconds. List what happens. A KILL is only when you see the player's shot land and an enemy go down, or a NEW kill feed line, or a NEW kill popup appearing. Popups, medals and +XP numbers stay on screen for 1 to 3 seconds: they belong to the kill that made them, so never report them again in the next stills. One kill, one event. Motion blur, running, reloading or aiming are not kills. Also list the player's death, and dull stretches (walking, menus, looting). Use 'multikill' only for the medal that names it, at the kill that earned it. If unsure whether something is a kill, leave it out. Be exact about times.";
  std::string kinds; for (int i = 0; i < 8; i++) kinds += std::string(i ? "," : "") + "\"" + kKinds[i] + "\"";
  const std::string schema = "{\"type\":\"object\",\"properties\":{\"events\":{\"type\":\"array\",\"maxItems\":24,\"items\":{\"type\":\"object\",\"properties\":{\"t\":{\"type\":\"number\"},\"kind\":{\"type\":\"string\",\"enum\":[" + kinds + "]},\"note\":{\"type\":\"string\",\"maxLength\":120}},\"required\":[\"t\",\"kind\",\"note\"]}},\"summary\":{\"type\":\"string\",\"maxLength\":300}},\"required\":[\"events\",\"summary\"]}";
  const int chunks = int((frames.size() + 11) / 12); const int64_t t0 = now100();
  for (int k = done; k < chunks; k++) { const int pc = k * 100 / chunks; set(Watching, pc, L"Watching the action"); std::string content = "[{\"type\":\"text\",\"text\":" + ask::quote(look) + "}";
    for (size_t i = size_t(k) * 12; i < frames.size() && i < size_t(k + 1) * 12; i++) { char t[40]; snprintf(t, 40, "t=%.1fs", frames[i].first); content += std::string(",{\"type\":\"text\",\"text\":\"") + t + "\"},{\"type\":\"image_url\",\"image_url\":{\"url\":\"data:image/jpeg;base64," + frames[i].second + "\"}}"; }
    content += "]"; std::string answer; bool read = false; for (int tries = 0; tries < 2 && !read; tries++) { if (!model("[{\"role\":\"user\",\"content\":" + content + "}]", schema, .2, pc, answer, why)) return false; ask::J j; if ((read = ask::parse(answer, j))) readEvents(j.get("events"), events); }
    writeText(cache, ask::wide("{\"of\":" + ask::quote(of) + ",\"done\":" + std::to_string(k + 1) + ",\"all\":" + (k + 1 == chunks ? "true" : "false") + ",\"events\":" + eventsJson(events) + "}")); }
  logf("ai: watched %d stills in %.0f s, %d events", int(frames.size()), (now100() - t0) / 1e7, int(events.size())); return true; }

static std::string loudness(const std::wstring& file) {     // every quarter second, 1 is the loudest
  media::Bank bank; bank.load(file, kLongest + 1, &stopping); const auto p = bank.peek(file); if (!p || p->empty()) return "[]"; std::vector<double> v; const size_t step = 12000 * 2; double top = 1e-9;
  for (size_t i = 0; i < p->size(); i += step) { double s = 0; const size_t e = std::min(p->size(), i + step); for (size_t k = i; k < e; k++) s += double((*p)[k]) * (*p)[k]; v.push_back(std::sqrt(s / double(e - i))); top = std::max(top, v.back()); }
  std::string o = "["; char b[16]; for (size_t i = 0; i < v.size(); i++) { snprintf(b, 16, "%.2f", v[i] / top); o += std::string(i ? "," : "") + b; } return o + "]"; }

static const char* const kEditor =
  "You are the editor's assistant in a game clip app. A program does the actual cutting. You only set its controls, in JSON. The program cuts clean: it starts lead_in seconds before the first chosen moment, ends 'after' seconds after the last one, cuts dead time between kills when cut_slow_parts is true, and never shows the player's death unless show_death is true.\n"
  "The controls:\n"
  "- moments: numbers (#) of the moments to build the edit around. Empty [] means the program picks the best run of kills by itself, which is usually right for a first edit.\n"
  "- start_at / end_at: a moment number the edit must start / end at (-1 for none). Use these for requests like 'start at the second kill' or 'end on the headshot'.\n"
  "- lead_in: seconds before the first moment (1.5 is normal, 3-5 for more build-up, 0.5 for straight into the action). after: seconds after the last moment (1 is normal).\n"
  "- longest: the most seconds the edit may run ('fit' = as long as the action needs). whole_clip: true keeps the entire clip.\n"
  "- slow_mo: 'none', 'last kill' or 'every kill'. slow_speed: '0.25' very slow, '0.4' normal, '0.6' light. zoom: 'none', 'last kill' or 'every kill'. zoom_amount: 1.1 to 2.\n"
  "- title: short text on screen for the first 2 seconds, or empty. It names the PLAY (like '4 KILL STREAK' or 'NO SCOPE'), never the game's name. It must be TRUE to the moments list (never say more kills than there are). No emoji, not cringe. fade_out: end on a fade.\n"
  "- tone, shape, split, music_volume, game_volume: leave out unless asked.\n"
  "- think: write it FIRST. One or two sentences: what the user asked, and which controls you change to do it.\n"
  "When the user asks for a change, copy the current controls and change ONLY what the request needs. Examples: 'shorter' -> lower lead_in and after, or a smaller longest. 'longer' or 'more build-up' -> raise lead_in. 'no slow mo' -> slow_mo 'none'. 'more slow mo' -> 'every kill' or slow_speed '0.25'. 'start at the 2nd kill' -> start_at = that kill's #. 'only the last kill' -> moments [its #]. 'show the whole thing' -> whole_clip true. 'show me dying' -> show_death true. 'no text' -> title empty.\n"
  "For a first edit with no request: moments [], lead_in 1.5, after 1, longest 'fit', slow_mo 'last kill' only when there are two or more kills close together (otherwise 'none'), zoom 'none', a short title only if a moment earns it.";

static std::string knobsFile(const std::wstring& slot) { CreateDirectoryW((dataDir() + L"\\ai").c_str(), nullptr); wchar_t n[40]; swprintf(n, 40, L"\\knobs-%016llx.json", (unsigned long long)key(slot)); return ask::narrow(dataDir() + L"\\ai" + n); }
// The whole pipeline for one request. Returns what went wrong, or nothing.
static std::wstring run(Work& w) {
  const media::Probe pb = media::probe(w.c->path); if (!(pb.secs > 0) || pb.w <= 0) return L"This clip can't be read."; if (pb.secs > kLongest) return L"That clip is too long for AI editing. Trim it to under 10 minutes first.";
  cut::Project look; const bool looked = cut::unpack(readText(editPath(L"look " + w.c->game)), look); cut::Project base; base.files = {w.c->path}; cut::base(base, looked ? &look : nullptr); cut::Part q = cut::shaped(looked ? &look : nullptr); q.from = 0; q.to = pb.secs; if (pb.h > pb.w) q.a.zoom = 1; base.parts = {q};
  if (!w.have) w.now = base, w.fresh = true;
  if (!w.request.empty()) logf("ai: asked \"%ls\"", w.request.c_str());
  std::vector<Event> events; std::wstring why; if (!see(w, events, why)) return why;
  std::vector<double> kills, deaths; { auto s = learn(w.c->path, w.c->game, true); if (s->state == 2) kills = s->clip.signs.kills, deaths = s->clip.signs.deaths; }   // only if the slow scan is already done
  std::vector<craft::Moment> seen; for (auto& e : events) seen.push_back({e.t, e.kind, e.note, false}); const auto moments = craft::merge(kills, deaths, seen, pb.secs);
  logf("ai: %d kills from the feed, %d moments:\n%s", int(kills.size()), int(moments.size()), craft::list(moments).c_str());
  set(Thinking, 100, w.request.empty() ? L"Planning the edit" : L"Making your change");
  const std::wstring kf = ask::wide(knobsFile(w.slot)); craft::Knobs was; const bool known = !w.request.empty() && craft::read(ask::narrow(readText(kf)), was);
  const craft::Cut now = craft::build(moments, pb.secs, was);
  char secs[40]; snprintf(secs, 40, "%.1f", pb.secs); std::string user = "The clip is " + std::string(secs) + " seconds of " + ask::narrow(w.c->game) + ".\nMoments in it (# number, time, what):\n" + craft::list(moments);
  if (!w.taste.empty()) { user += "Things this user always wants:\n"; for (auto& t : w.taste) user += "- " + ask::narrow(t) + "\n"; }
  if (!w.request.empty()) { if (!w.said.empty()) { user += "Earlier requests in this chat, already done:\n"; for (auto& s : w.said) if (s != w.request) user += "- " + ask::narrow(s) + "\n"; } user += "Current controls: " + craft::show(was) + "\nThat makes this edit: " + ask::narrow(now.said) + "\nThe user now asks: " + ask::narrow(w.request) + "\nSend all the controls, changed only as the request needs."; }
  else user += "Make the first edit of this clip. Send all the controls.";
  std::string messages = "[{\"role\":\"system\",\"content\":" + ask::quote(kEditor) + "},{\"role\":\"user\",\"content\":" + ask::quote(user) + "}";
  for (int tries = 0;; tries++) { std::string answer; if (!model(messages + "]", craft::schema(), .2, 100, answer, why)) return why; logf("ai: controls %s", answer.c_str());
    craft::Knobs k = was; std::wstring err; craft::Cut c; if (!craft::read(answer, k)) err = L"The answer wasn't valid JSON."; else { if (known) craft::keepUnasked(w.request, was, k); { std::wstring h = ask::wide(k.hook), g = w.c->game; for (auto* s : {&h, &g}) for (auto& ch : *s) ch = towlower(ch); if (!h.empty() && (h == g || g.find(h) != std::wstring::npos || h.find(g) != std::wstring::npos)) k.hook.clear(); } c = craft::build(moments, pb.secs, k); }
    cut::Project trial = w.now; ask::Result r; if (err.empty()) { r = ask::plan(trial, c.plan, pb.secs); if (!r.ok) err = r.err; }
    if (err.empty() && known && craft::show(k) == craft::show(was) && tries < 2) { logf("ai: nothing changed, asking again"); messages += ",{\"role\":\"assistant\",\"content\":" + ask::quote(answer) + "},{\"role\":\"user\",\"content\":" + ask::quote("Those are the same controls as before, so nothing the user asked for would happen. The user asked: " + ask::narrow(w.request) + "\nChange the controls that do that and send them all again.") + "}"; continue; }
    if (err.empty()) { writeText(kf, ask::wide(craft::show(k))); auto d = std::make_unique<Ready_>(); d->slot = w.slot; d->file = w.c->path; d->say = c.said; d->plan = c.plan; d->secs = pb.secs; d->fresh = w.request.empty(); d->base = base; std::lock_guard<std::mutex> l(m); ready_ = std::move(d); return L""; }
    logf("ai: those controls didn't work: %ls", err.c_str()); if (tries >= 2) return L"The AI couldn't make a good edit of this clip. Try asking another way.";
    messages += ",{\"role\":\"assistant\",\"content\":" + ask::quote(answer) + "},{\"role\":\"user\",\"content\":" + ask::quote("That can't be used: " + ask::narrow(err) + " Send corrected controls.") + "}"; } }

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
