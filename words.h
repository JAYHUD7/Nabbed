// Matches what the screen says against your rules. Forgives the mix-ups text readers make (O/0, I/l/1, S/5, B/8), but only
// matches whole words, so "Ace" does not fire on "Place". "a + b" means both must be on screen together, "a + -b" means a without b.
#pragma once
#include <cwctype>
#include <string>
#include <vector>
inline std::vector<std::wstring> splitBy(const std::wstring& s, wchar_t d) { std::vector<std::wstring> v; size_t a = 0; while (a <= s.size()) { size_t b = s.find(d, a); if (b == std::wstring::npos) b = s.size(); size_t i = a, j = b; while (i < j && s[i] == L' ') i++; while (j > i && s[j-1] == L' ') j--; if (j > i) v.push_back(s.substr(i, j - i)); a = b + 1; } return v; }
struct Plain { std::wstring t; std::vector<bool> edge; };   // letters and digits only, remembering where words start
inline Plain plain(const std::wstring& s) { Plain p; bool gap = true; for (wchar_t c : s) { c = towupper(c); if (c == L'0') c = L'O'; if (c == L'1' || c == L'L' || c == L'|') c = L'I'; if (c == L'5') c = L'S'; if (c == L'8') c = L'B'; if (!iswalnum(c)) { if (c != L'\'' && c != L'-' && c != L'_') gap = true; continue; } p.t += c; p.edge.push_back(gap); gap = false; } p.edge.push_back(true); return p; }
inline bool onScreen(const Plain& scr, const std::wstring& w) { std::wstring p = plain(w).t; if (p.size() < 2) return false; for (size_t i = scr.t.find(p); i != std::wstring::npos; i = scr.t.find(p, i + 1)) if (scr.edge[i] && scr.edge[i + p.size()]) return true; return false; }
struct Rule { std::wstring text, name; double wait = 0; };  // wait: seconds to keep going after it appears, 0 = the usual
struct Pack { const wchar_t *title, *about, *words; };
static const Pack kPacks[] = {
  {L"Multi-kills", L"Double kill, triple kill, ace, team wipe and so on.", L"Double kill|Triple kill|Quad kill|Quadra kill|Penta kill|Multi kill|Multikill|Fury kill|Frenzy kill|Super kill|Mega kill|Ultra kill|Monster kill|Killtacular|Overkill|Ace|Team wipe|Squad wipe|Team eliminated|Squad eliminated|Killing spree|Rampage"},
  {L"Play of the game", L"Waits for the replay to finish, then saves it.", L"Play of the game|Best play|Play of the match|Final killcam"},
  {L"Wins", L"Victory, you win, champions and so on.", L"Victory|Victory royale|You win|You won|Winner|Champions|You are the champion|Match won|Mission accomplished|Enemy felled|Great enemy felled|Boss defeated"},
  {L"Deaths", L"You died, wasted and so on. Good for fails.", L"You died|You are dead|Wasted|Game over|Mission failed"},
  {L"Story moments", L"Level up, quest completed, achievement unlocked.", L"Level up|Welcome to level|Quest completed|Quest complete|Mission complete|Achievement unlocked|Trophy earned|New record"}};
enum { kPackCount = 5 };
inline std::vector<Rule> makeRules(int packs, const std::wstring& own, const std::wstring& me) {
  std::vector<Rule> r; for (int i = 0; i < kPackCount; i++) if (packs >> i & 1) for (auto& w : splitBy(kPacks[i].words, L'|')) r.push_back({i == 1 && !me.empty() ? w + L"+" + me : w, w, i == 1 ? 11. : 0.});
  for (auto& w : splitBy(own, L'|')) r.push_back({w, w, 0}); return r;
}
struct Watch {                                            // fires once when a rule appears, then waits for it to leave the screen
  struct S { std::wstring w; int gone; }; std::vector<S> st;
  const Rule* see(const std::vector<Rule>& rules, const std::wstring& screen) {
    Plain t = plain(screen); const Rule* hit = nullptr; std::vector<S> n; for (auto& r : rules) { S s{r.text, 2}; for (auto& o : st) if (o.w == r.text) s = o; bool here = true; auto parts = splitBy(r.text, L'+'); for (auto& q : parts) here &= q[0] == L'-' ? !onScreen(t, q.substr(1)) : onScreen(t, q); if (parts.empty()) here = false; if (here) { if (s.gone >= 2 && (!hit || r.name.size() > hit->name.size())) hit = &r; s.gone = 0; } else if (s.gone < 2) s.gone++; n.push_back(s); } st.swap(n); return hit;
  }
};
