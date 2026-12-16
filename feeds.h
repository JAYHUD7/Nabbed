// Turns each game's official live data into moments. Pure logic, no sockets, so it can be tested with recorded messages.
#pragma once
#include <cstring>
#include <deque>
#include <functional>
#include "json.h"
struct Feeds {                                             // hit(trigger number, label, seconds back to start from or 0)
  std::function<void(int, const wchar_t*, double)> hit; double now = 0;
  int kills = -1, rk = 0, mvps = -1, steps = 0, hs = 0, hp = -1, deaths = -1, streak = -1; double first = 0; std::string phase, me; std::deque<double> when; int lastId = -1; bool started = false; int team = -1; std::string myId;
  void reset() { auto h = hit; double n = now; std::string a = me, b = myId; *this = Feeds(); hit = h; now = n; me = a; myId = b; }
  void cs2(const std::string& j) {
    std::string self = js::str(j, "provider.steamid"); if (self.empty()) return; const std::string who = js::str(j, "player.steamid"); const bool mine = who == self && js::str(j, "player.activity") != "menu"; std::string mp = js::str(j, "map.phase"); if (!who.empty() && who != self && hp > 0 && js::str(j, "round.phase") == "live") hit(9, L"Death", 0), hp = 0;   // when you die it starts showing who you spectate
    if (mine) { int k = js::num(j, "player.state.round_kills", -1), m = js::num(j, "player.match_stats.mvps", -1); const int h = js::num(j, "player.state.round_killhs", -1), life = js::num(j, "player.state.health", -1); std::string held; for (int w = 0; w < 12 && held.empty(); w++) { const std::string at = "player.weapons.weapon_" + std::to_string(w); if (js::str(j, (at + ".state").c_str()) == "active") held = js::str(j, (at + ".type").c_str()) + js::str(j, (at + ".name").c_str()); }
      if (k >= 0) { if (k < rk) rk = 0, hs = 0; if (k > rk && started) { if (!rk) first = now; hit(0, L"Kill", 0); if (h > hs) hit(7, L"Headshot", 0); if (held.find("Knife") != std::string::npos || held.find("taser") != std::string::npos) hit(8, L"Knife kill", 0); if (k == 2) hit(6, L"2 kills", now - first + 4); if (k == 3) hit(1, L"3 kills", now - first + 4); if (k == 4) hit(2, L"4 kills", now - first + 4); if (k >= 5 && rk < 5) hit(3, L"Ace", now - first + 4); } rk = k; if (h >= 0) hs = h; started = true; } if (life >= 0) { if (life == 0 && hp > 0 && js::str(j, "round.phase") == "live") hit(9, L"Death", 0); hp = life; }
      if (m > mvps && mvps >= 0) hit(4, L"Round MVP", 0); if (m >= 0) mvps = m; std::string t = js::str(j, "player.team"); if (!t.empty()) team = t == "CT"; }
    if (mp == "gameover" && phase == "live" && team >= 0) { int ct = js::num(j, "map.team_ct.score", 0), t = js::num(j, "map.team_t.score", 0); if (team ? ct > t : t > ct) hit(5, L"Match win", 0); } if (!mp.empty()) phase = mp; else if (js::at(j, "map").empty()) mvps = -1, phase.clear();
  }
  void dota(const std::string& j) {
    int k = js::num(j, "player.kills", -1); std::string t = js::str(j, "player.team_name"), w = js::str(j, "map.win_team"); if (k >= 0) { if (kills >= 0 && k > kills) for (int i = kills; i < k; i++) { while (!when.empty() && now - when.back() > 18) when.clear(); when.push_back(now); hit(0, L"Kill", 0); int n = int(when.size()); double back = now - when.front() + 4; static const wchar_t* nm[] = {L"Double kill", L"Triple kill", L"Ultra kill", L"Rampage"}; if (n >= 2) { const wchar_t* t = nm[std::min(n, 5) - 2]; hit(1, t, back); if (n >= 3) hit(4, t, back); if (n >= 4) hit(5, t, back); if (n == 5) hit(2, t, back); } } kills = k; } else kills = -1;
    const int s = js::num(j, "player.kill_streak", -1), d = js::num(j, "player.deaths", -1); if (s >= 0) { if (streak >= 0 && s >= 5 && streak < 5) hit(6, L"Killing spree", 0); if (streak >= 0 && s >= 9 && streak < 9) hit(7, L"Godlike", 0); streak = s; } if (d >= 0) { if (deaths >= 0 && d > deaths) hit(8, L"Death", 0); deaths = d; }
    if (!w.empty() && w != "none" && phase != w && started && w == t) hit(3, L"Match win", 0); if (!w.empty()) { phase = w; started = true; }
  }
  static std::string bare(const std::string& n) { return n.substr(0, n.find('#')); }
  void league(const std::string& j, const std::string& name) {
    std::string who = bare(name); auto v = js::list(js::at(j, "Events")); for (auto& e : v) { int id = js::num(e, "EventID", -1); if (id <= lastId) continue; lastId = id; if (!started) continue; std::string n = js::str(e, "EventName"); const bool mine = !who.empty() && bare(js::str(e, "KillerName")) == who;
      if (n == "ChampionKill" && mine) hit(0, L"Kill", 0); if (n == "Multikill" && mine) { int s = js::num(e, "KillStreak", 0); static const wchar_t* nm[] = {L"Double kill", L"Triple kill", L"Quadra kill", L"Pentakill"}; if (s >= 2) { const double back = (s - 1) * 6 + 4; const wchar_t* t = nm[std::min(s, 5) - 2]; hit(s >= 5 ? 2 : 1, t, back); if (s >= 3) hit(6, t, back); if (s >= 4) hit(7, t, back); } }
      if (n == "FirstBlood" && bare(js::str(e, "Recipient")) == who) hit(8, L"First blood", 0); if ((n == "DragonKill" || n == "BaronKill" || n == "HeraldKill") && mine && js::str(e, "Stolen") != "True") hit(9, n == "BaronKill" ? L"Baron" : n == "DragonKill" ? L"Dragon" : L"Herald", 0); if ((n == "TurretKilled" || n == "InhibKilled") && mine) hit(10, n == "TurretKilled" ? L"Turret" : L"Inhibitor", 0); if (n == "ChampionKill" && !who.empty() && bare(js::str(e, "VictimName")) == who) hit(11, L"Death", 0); if (n == "Ace" && bare(js::str(e, "Acer")) == who) hit(3, L"Ace", 0); if ((n == "DragonKill" || n == "BaronKill" || n == "HeraldKill") && mine && js::str(e, "Stolen") == "True") hit(4, L"Steal", 0); if (n == "GameEnd" && js::str(e, "Result") == "Win") hit(5, L"Match win", 0); }
    if (v.empty()) lastId = -1; started = true;
  }
  void rocket(const std::string& m) {
    std::string ev = js::str(m, "Event"), d = js::at(m, "Data"); if (!d.empty() && d[0] == '"') d = js::text(d);
    if (ev == "UpdateState" || ev == "PlayerJoined") { for (auto& p : js::list(js::at(d, "Players"))) { std::string id = js::str(p, "PrimaryId"), n = js::str(p, "Name"); if (!myId.empty() && id.find("|" + myId + "|") != std::string::npos) me = n; if (!me.empty() && n == me) team = js::num(p, "TeamNum", team); } }
    auto mine = [&](const char* who) { return me.empty() || js::str(d, (std::string(who) + ".Name").c_str()) == me; };
    if (ev == "GoalScored" && mine("Scorer")) hit(0, me.empty() ? L"Goal" : L"My goal", 0); if (ev == "StatfeedEvent" && mine("MainTarget")) { std::string n = js::str(d, "EventName"); if (n == "EpicSave") hit(1, L"Epic save", 0); if (n == "Save") hit(2, L"Save", 0); if (n == "Demolish") hit(3, L"Demolition", 0); if (n == "HatTrick") hit(4, L"Hat trick", 0); if (n == "AerialGoal") hit(6, L"Aerial goal", 0); if (n == "BicycleGoal") hit(7, L"Bicycle goal", 0); if (n == "LongGoal") hit(8, L"Long goal", 0); if (n == "OvertimeGoal") hit(9, L"Overtime goal", 0); if (n == "Assist") hit(10, L"Assist", 0); if (n == "MVP") hit(11, L"MVP", 0); }
    if (ev == "MatchEnded" && team >= 0 && js::num(d, "WinnerTeamNum", -2) == team) hit(5, L"Match win", 0);
  }
  static bool next(std::string& buf, std::string& msg) {   // pulls one whole object out of a running stream
    size_t i = buf.find('{'); if (i == std::string::npos) { buf.clear(); return false; } size_t e = js::skip(buf, i); if (e > buf.size() || buf[e-1] != '}') { if (i) buf.erase(0, i); if (buf.size() > 4000000) buf.clear(); return false; } msg = buf.substr(i, e - i); buf.erase(0, e); return true; }
};
