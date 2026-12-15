// Themes. Everything is drawn in the default theme's colors, and the plain grays in it are moved onto the chosen theme's scale right before painting.
#pragma once
struct Theme { const wchar_t* name; int bg, ink, a, b; };
static const Theme kThemes[] = {{L"Ember", 0x0D0E11, 0xF6F3EE, 0xFF6A45, 0xFFB547}, {L"Midnight", 0x0A0E1B, 0xEDF2FF, 0x4C86FF, 0x58DDFF}, {L"Grape", 0x110C1B, 0xF5EFFF, 0x9B6BFF, 0xFF7AD9}, {L"Mint", 0x0A1311, 0xEBF9F3, 0x24CC94, 0xB4EE6A}, {L"Cherry", 0x150B0F, 0xFFF0F2, 0xFF3D6B, 0xFF9872}, {L"Gold", 0x100E09, 0xFBF5E6, 0xF0A81E, 0xFFE07A}, {L"Mono", 0x000000, 0xF2F2F2, 0xD9D9D9, 0xFFFFFF}, {L"Paper", 0xF4F1EB, 0x1C1B19, 0xE9562F, 0xF39A2C}};
enum { kThemeCount = 8 };
static const Theme* theme = &kThemes[0]; static bool raw = false;    // raw: leave colors alone, for anything drawn over video
struct Raw { bool was = raw; Raw() { raw = true; } ~Raw() { raw = was; } };
static int tone(int c) {
  if (raw || theme == &kThemes[0]) return c; const int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255, hi = std::max({r, g, b}), lo = std::min({r, g, b}); if (hi - lo > 22) return c;   // real colors stay
  const float t = ((r * 3 + g * 6 + b) / 10.f - 14) / (243 - 14); int o = 0; for (int s = 0; s < 24; s += 8) { const float x = float(theme->bg >> s & 255), y = float(theme->ink >> s & 255); o |= int(std::clamp(x + (y - x) * std::clamp(t, -.06f, 1.f), 0.f, 255.f) + .5f) << s; } return o; }
