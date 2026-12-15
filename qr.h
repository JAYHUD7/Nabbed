// A small QR code maker: text up to 106 bytes, the kind phone cameras read. Returns a square of true (dark) and false.
#pragma once
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>
namespace qr {
inline std::vector<std::vector<char>> make(const std::string& s) {
  static const int total[] = {0, 26, 44, 70, 100, 134}, ec[] = {0, 7, 10, 15, 20, 26}; int v = 1; while (v < 6 && int(s.size()) + 2 > total[v] - ec[v]) v++; if (v > 5) return {}; const int n = 17 + 4 * v, dn = total[v] - ec[v];
  std::vector<uint8_t> d; { std::vector<char> b; auto put = [&](int x, int k) { while (k--) b.push_back(x >> k & 1); }; put(4, 4); put(int(s.size()), 8); for (uint8_t c : s) put(c, 8); for (int i = 0; i < 4 && int(b.size()) < dn * 8; i++) b.push_back(0); while (b.size() % 8) b.push_back(0); for (size_t i = 0; i < b.size(); i += 8) { int x = 0; for (int k = 0; k < 8; k++) x = x << 1 | b[i + k]; d.push_back(uint8_t(x)); } for (int i = 0; int(d.size()) < dn; i++) d.push_back(i & 1 ? 0x11 : 0xEC); }
  auto mul = [](int a, int b) { int r = 0; for (; b; b >>= 1, a = a << 1 ^ (a & 128 ? 0x11D : 0)) if (b & 1) r ^= a; return r; }; const int e = ec[v]; std::vector<int> g(e + 1, 0); g[0] = 1; int a = 1; for (int i = 0; i < e; i++, a = mul(a, 2)) for (int k = i + 1; k > 0; k--) g[k] ^= mul(g[k-1], a);
  std::vector<int> r(d.begin(), d.end()); r.resize(dn + e); for (int i = 0; i < dn; i++) if (int q = r[i]) for (int k = 1; k <= e; k++) r[i + k] ^= mul(g[k], q); for (int i = 0; i < e; i++) d.push_back(uint8_t(r[dn + i]));
  std::vector<std::vector<char>> m(n, std::vector<char>(n, 0)), f = m; auto set = [&](int y, int x, bool b) { if (y >= 0 && x >= 0 && y < n && x < n) m[y][x] = b, f[y][x] = 1; };
  for (auto c : {std::pair<int, int>{3, 3}, {3, n - 4}, {n - 4, 3}}) for (int y = -4; y <= 4; y++) for (int x = -4; x <= 4; x++) { int q = std::max(std::abs(y), std::abs(x)); set(c.first + y, c.second + x, q != 2 && q != 4); } for (int i = 8; i < n - 8; i++) set(6, i, !(i & 1)), set(i, 6, !(i & 1)); if (v > 1) for (int y = -2; y <= 2; y++) for (int x = -2; x <= 2; x++) set(n - 7 + y, n - 7 + x, std::max(std::abs(y), std::abs(x)) != 1);
  for (int i = 0; i < 9; i++) f[8][i] = f[i][8] = 1; for (int i = 0; i < 8; i++) f[8][n - 1 - i] = f[n - 1 - i][8] = 1; { size_t i = 0; bool up = true; for (int x = n - 1; x > 0; x -= 2, up = !up) { if (x == 6) x--; for (int k = 0; k < n; k++) for (int c = 0; c < 2; c++) { int y = up ? n - 1 - k : k; if (f[y][x - c]) continue; m[y][x - c] = i < d.size() * 8 ? d[i / 8] >> (7 - i % 8) & 1 : 0; i++; } } }
  std::vector<std::vector<char>> best; int low = 1 << 30; for (int k = 0; k < 8; k++) { auto t = m; for (int y = 0; y < n; y++) for (int x = 0; x < n; x++) if (!f[y][x]) { int q = k == 0 ? (x + y) % 2 : k == 1 ? y % 2 : k == 2 ? x % 3 : k == 3 ? (x + y) % 3 : k == 4 ? (y / 2 + x / 3) % 2 : k == 5 ? x * y % 2 + x * y % 3 : k == 6 ? (x * y % 2 + x * y % 3) % 2 : ((x + y) % 2 + x * y % 3) % 2; t[y][x] ^= q == 0; }
    int b = 1 << 3 | k, c = b << 10; for (int i = 14; i >= 10; i--) if (c >> i & 1) c ^= 0x537 << (i - 10); b = (b << 10 | c) ^ 0x5412; for (int i = 0; i < 15; i++) { char z = b >> i & 1; if (i < 6) t[i][8] = z; else if (i < 8) t[i + 1][8] = z; else t[n - 15 + i][8] = z; if (i < 8) t[8][n - 1 - i] = z; else if (i == 8) t[8][7] = z; else t[8][14 - i] = z; } t[n - 8][8] = 1;
    int bad = 0, dark = 0; for (int w = 0; w < 2; w++) for (int y = 0; y < n; y++) { int run = 0; char last = 2; for (int x = 0; x < n; x++) { char z = w ? t[x][y] : t[y][x]; run = z == last ? run + 1 : 1; last = z; if (run == 5) bad += 3; else if (run > 5) bad++; if (!w) dark += z; } } for (int y = 1; y < n; y++) for (int x = 1; x < n; x++) if (t[y][x] == t[y-1][x] && t[y][x] == t[y][x-1] && t[y][x] == t[y-1][x-1]) bad += 3; bad += std::abs(dark * 20 - n * n * 10) / (n * n) * 10; if (bad < low) low = bad, best = t; }
  return best; }
}
