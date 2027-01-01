#include "cheats.h"
int valSize(int t) { return t == V_BYTE ? 1 : t == V_BCD ? 3 : t >= V_LONG ? 4 : 2; }
u32 valMax(int t) { return t == V_BYTE ? 255 : t == V_BCD ? 999999 : t >= V_LONG ? 999999999 : 65535; }
// The Mega Drive keeps the high byte first; the others keep the low byte first. The usual way round is offered first, and by the plain name.
std::string CheatEngine::typeName(int t) const { bool be = con == C_MD || con == C_GC; switch (t) { case V_BYTE: return "Small number (0 to 255)"; case V_WORD: return be ? "Big number, low byte first" : "Big number (0 to 65,535)"; case V_WORDBE: return be ? "Big number (0 to 65,535)" : "Big number, high byte first"; case V_BCD: return "Score stored as 6 digits"; case V_LONG: return be ? "Huge number, low byte first" : "Huge number (up to 999,999,999)"; default: return be ? "Huge number (up to 999,999,999)" : "Huge number, high byte first"; } }
void CheatEngine::nextType(int d) { static const int A[] = {V_BYTE, V_WORD, V_LONG, V_BCD, V_WORDBE, V_LONGBE}, B[] = {V_BYTE, V_WORDBE, V_LONGBE, V_BCD, V_WORD, V_LONG}; const int* o = con == C_MD || con == C_GC ? B : A; int i = 0; while (o[i] != type) i++; type = o[(i + (d < 0 ? 5 : 1)) % 6]; }
const char* CheatEngine::codeHelp() const { return con == C_NDS ? "Action Replay codes have 16 digits, such as 02345678 0000270F. Add one line at a time. Lines that check for a button won't work." : con == C_PSP ? "CWCheat codes have 16 digits once you leave out the 0x, such as 20123456 0000270F. Add one line at a time." : con == C_XBOX ? "Xbox cheats came as whole programs, not codes, so there's nothing to type in. Use Find a value in the game instead." : con == C_PS2 ? "Raw codes have 16 digits, such as 20123456 0000270F. Add one line at a time. Encrypted codes need converting to raw first." : con == C_GC ? "Raw Action Replay and Gecko codes have 16 digits, such as 04123456 0000270F. Add one line at a time. Codes with dashes are encrypted, and won't work." : con == C_N64 ? "GameShark codes have 12 digits, such as 8133B21E 0140. Add one line at a time." : con == C_PS1 ? "GameShark and Action Replay codes have 12 digits, such as 80012345 0063. Add one line at a time." : con == C_MD ? "Game Genie codes look like ABCD-EFGH. Action Replay codes have 10 digits, such as FF1234:0099." : con == C_GBA ? "CodeBreaker codes have 12 digits. GameShark and Action Replay codes have 16." : "GameShark codes have 8 digits. Game Genie codes have 6 or 9."; }
u8* CheatEngine::at(u32 a, bool* sv) const { for (auto& m : mem) { if (a < m.size) { if (sv) *sv = m.tag[0] == 'S'; return m.p + a; } a -= m.size; } return nullptr; }
bool CheatEngine::find(u32 ad, int bank, u32& j) const { u32 b = 0; for (auto& m : mem) { u32 o = ad - m.addr; if (m.tag[0] == 'W') { if (ad >= 0xC000 && ad < 0xD000) { j = b + ad - 0xC000; return true; } if (ad >= 0xD000 && ad < 0xE000) { j = b + std::max(1, bank & 7) * 0x1000 + ad - 0xD000; return true; } } else if (ad >= m.addr && o < m.size && (m.tag[0] != 'S' || o < 0x2000)) { j = b + o; return true; } b += m.size; } return false; }
std::vector<u8> CheatEngine::snapshot() const { std::vector<u8> v; v.reserve(size); for (auto& m : mem) v.insert(v.end(), m.p, m.p + m.size); return v; }
u32 CheatEngine::dec(const std::vector<u8>& m, u32 a, int t) {
  if (a + valSize(t) > m.size()) return ~0u; const u8* p = &m[a];
  switch (t) { case V_BYTE: return p[0]; case V_WORD: return p[0] | p[1] << 8; case V_WORDBE: return p[0] << 8 | p[1]; case V_LONG: return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; case V_LONGBE: return (u32)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
  u32 r = 0; for (int i = 0; i < 3; i++) { int h = p[i] >> 4, l = p[i] & 15; if (h > 9 || l > 9) return ~0u; r = r * 100 + h * 10 + l; } return r;
}
bool CheatEngine::valid(u32 a, int t) const { return a < size && size - a >= (u32)valSize(t); }
u32 CheatEngine::get(u32 a, int t) const { if (!valid(a, t)) return 0; std::vector<u8> v; for (int i = 0; i < valSize(t); i++) v.push_back(*at(a + i)); return dec(v, 0, t); }
void CheatEngine::begin() { prev = snapshot(); hits.clear(); for (u32 a = 0; a < prev.size(); a++) if (dec(prev, a, type) != ~0u) hits.push_back(a); started = true; }
void CheatEngine::filter(Cmp c, u32 v) {
  if (!started) begin();
  auto now = snapshot(); std::vector<u32> k;
  for (u32 a : hits) {
    u32 n = dec(now, a, type), o = dec(prev, a, type); if (n == ~0u) continue;
    if (c == CMP_EQ ? n == v : c == CMP_UP ? n > o : c == CMP_DOWN ? n < o : c == CMP_CHANGED ? n != o : n == o) k.push_back(a);
  }
  hits.swap(k); prev.swap(now);
}
void CheatEngine::apply() {
  for (auto& c : list) {
    if (!c.on || c.genie || !valid(c.addr, c.type)) continue;
    u32 v = c.value; u8 b[4]; int n = valSize(c.type);
    if (c.type == V_BCD) for (int i = 2; i >= 0; i--) { b[i] = (v % 10) | (v / 10 % 10) << 4; v /= 100; } else { bool be = c.type == V_WORDBE || c.type == V_LONGBE; for (int i = 0; i < n; i++) b[be ? n - 1 - i : i] = v >> i * 8; }
    for (int i = 0; i < n; i++) { bool sv = false; u8* p = at(c.addr + i, &sv); if (p && *p != b[i]) { *p = b[i]; if (sv) core->sramDirty = true; } }
  }
}
void CheatEngine::syncPatches() { core->patches.clear(); for (auto& c : list) if (c.on && c.genie) core->patches.push_back(c.patch); }
std::string CheatEngine::label(u32 a) const { for (auto& m : mem) { if (a < m.size) { if (m.tag[0] == 'W') return a < 0x1000 ? fmt("%04X", 0xC000 + a) : fmt("%u:%04X", a >> 12, 0xD000 + (a & 0xFFF)); if (m.tag[0] == 'S') return fmt("S%u:%04X", a >> 13, 0xA000 + (a & 0x1FFF)); return fmt(m.addr > 0xFFFF ? "%06X" : "%04X", m.addr + a); } a -= m.size; } return "?"; }
static void tea(u32& a, u32& b, const u32* k) { u32 s = 0xC6EF3720; for (int i = 0; i < 32; i++) { b -= ((a << 4) + k[2]) ^ (a + s) ^ ((a >> 5) + k[3]); a -= ((b << 4) + k[0]) ^ (b + s) ^ ((b >> 5) + k[1]); s -= 0x9E3779B9; } }
bool CheatEngine::addCode(const std::string& text, const std::string& name, std::string& err) {
  std::string h; for (char c : text) if (c != '-' && c != ' ' && c != ':') h += (char)toupper((unsigned char)c); Cheat c; c.name = name; c.code = h; bool hex = true; for (char x : h) hex &= isxdigit((unsigned char)x) != 0;
  auto X = [&](int p, int n) { return (u32)strtoul(h.substr(p, n).c_str(), nullptr, 16); }; auto done = [&] { if (c.name.empty()) c.name = h; list.push_back(c); syncPatches(); return true; }; const char* noMem = "That code points at memory this game doesn't have. Check for a mistyped digit.";
  if (con == C_MD) {
    if (h.size() == 8) {      // Game Genie: eight letters or digits, five bits each, shuffled
      static const std::string A = "ABCDEFGHJKLMNPRSTVWXYZ0123456789"; u64 v = 0; for (char x : h) { size_t i = A.find(x); if (i == A.npos) { err = "Game Genie codes don't use the letters I, O, Q or U. Check for a mistyped one."; return false; } v = v << 5 | i; }
      u32 ijklmnop = v >> 32 & 255, IJ = v >> 24 & 255, AH = v >> 16 & 255, d = v >> 8 & 255, QX = v & 255; u8 top = (u8)((d & 7) << 5 | d >> 3); c.genie = true; c.patch.addr = AH << 16 | IJ << 8 | QX; c.patch.val = top << 8 | ijklmnop; c.patch.cmp = -1; if (c.patch.addr >= 0x400000) { err = "That isn't a valid Game Genie code. Check for a mistyped letter."; return false; } c.patch.addr &= ~1u; return done(); }
    if (h.size() == 10 && hex) { u32 a = X(0, 6), v = X(6, 4); if (a >= 0xE00000) { if (!find(0xFF0000 | (a & 0xFFFF), 0, c.addr)) { err = noMem; return false; } if (v < 256 && (a & 1)) c.type = V_BYTE; else c.type = v < 256 ? V_BYTE : V_WORDBE; c.value = v; return done(); } if (a < 0x400000) { c.genie = true; c.patch.addr = a & ~1u; c.patch.val = v; c.patch.cmp = -1; return done(); } err = noMem; return false; }
    err = codeHelp(); return false;
  }
  if (!hex) { err = "Codes for this console only use the digits 0 to 9 and the letters A to F."; return false; }
  if (con == C_N64) {      // the console keeps the high byte first; the core keeps each group of four bytes the other way round
    if (h.size() != 12) { err = codeHelp(); return false; } u32 t = X(0, 2), a = X(2, 6), v = X(8, 4); if (t != 0x80 && t != 0x81 && t != 0xA0 && t != 0xA1) { err = "That kind of code isn't supported. Codes starting with 80 or 81 are."; return false; } bool one = !(t & 1); c.type = one ? V_BYTE : V_WORD; c.value = one ? v & 255 : v; if (!find(0x80000000 | (one ? a ^ 3 : (a & ~1u) ^ 2), 0, c.addr)) { err = noMem; return false; } return done();
  }
  if (con == C_XBOX) { err = codeHelp(); return false; }
  if (con == C_NDS || con == C_PSP) {      // the two count widths the opposite way round
    if (h.size() != 16) { err = codeHelp(); return false; } const bool ds = con == C_NDS; u32 a = X(0, 8), v = X(8, 8), t = a >> 28; int w = ds ? t == 0 ? 4 : t == 1 ? 2 : t == 2 ? 1 : 0 : t == 0 ? 1 : t == 1 ? 2 : t == 2 ? 4 : 0; a &= 0xFFFFFFF;
    if (!w || (w == 1 && v > 255) || (w == 2 && v > 65535)) { err = "That kind of code isn't supported. Codes starting with 0, 1 or 2 are."; return false; }
    c.type = w == 1 ? V_BYTE : w == 2 ? V_WORD : V_LONG; c.value = v; if ((a & (w - 1)) || !find(ds ? a : 0x8800000 + a, 0, c.addr)) { err = noMem; return false; } return done();
  }
  if (con == C_PS2 || con == C_GC) {
    if (h.size() != 16) { err = codeHelp(); return false; } bool gc = con == C_GC; u32 a = X(0, 8), v = X(8, 8), t = gc ? a >> 24 : a >> 28, o = gc ? a & 0x1FFFFFF : a & 0x1FFFFFF; int w = gc ? (t & 0xFE) == 0 ? 1 : (t & 0xFE) == 2 ? 2 : (t & 0xFE) == 4 ? 4 : 0 : t == 0 ? 1 : t == 1 ? 2 : t == 2 ? 4 : 0;
    if (!w || (w == 1 && v > 255) || (w == 2 && v > 65535)) { err = gc ? "That kind of code isn't supported. Codes starting with 00, 02 or 04 are, for one value at a time." : "That kind of code isn't supported. Codes starting with 0, 1 or 2 are."; return false; }
    c.type = w == 1 ? V_BYTE : gc ? w == 2 ? V_WORDBE : V_LONGBE : w == 2 ? V_WORD : V_LONG; c.value = v; if ((w == 2 && o & 1) || (w == 4 && o & 3) || !find((gc ? 0x80000000 : 0) + o, 0, c.addr)) { err = noMem; return false; } return done();
  }
  if (con == C_PS1) {
    if (h.size() != 12) { err = codeHelp(); return false; } u32 t = X(0, 2), a = X(2, 6), v = X(8, 4); if (t != 0x80 && t != 0x30) { err = "That kind of code isn't supported. Codes starting with 80 or 30 are."; return false; } c.type = t == 0x30 ? V_BYTE : V_WORD; c.value = t == 0x30 ? v & 255 : v; if (!find(0x80000000 | a, 0, c.addr)) { err = noMem; return false; } return done();
  }
  if (con == C_GBA) {
    if (h.size() == 12) { u32 a = X(0, 8), v = X(8, 4); int t = a >> 28; if (t != 3 && t != 8) { err = "That kind of CodeBreaker code isn't supported. Codes starting with 3 or 8 are. If it's a master code, you don't need it here."; return false; } c.type = t == 3 ? V_BYTE : V_WORD; c.value = t == 3 ? v & 255 : v; if (!find(a & 0x0FFFFFFF, 0, c.addr)) { err = noMem; return false; } return done(); }
    if (h.size() == 16) { static const u32 K1[] = {0x09F4FBBD, 0x9681884A, 0x352027E9, 0xF3DEE5A7}, K3[] = {0x7AA9648F, 0x7FAE6994, 0xC0EFAAD5, 0x42712C57};
      for (int k = 0; k < 3; k++) { u32 a = X(0, 8), b = X(8, 8); if (k == 0) tea(a, b, K1); if (k == 1) tea(a, b, K3); u32 ad = a & 0x0FFFFFFF; int t = a >> 28; if (k == 1) { u32 y = a & 0xFE000000; ad = (a & 0xF00000) << 4 | (a & 0x3FFFF); t = y == 0 ? 0 : y == 0x02000000 ? 1 : y == 0x04000000 ? 2 : 9; if (t == 0 && b >> 8) continue; } if (t > 2 || (t == 0 && b > 255) || (t == 1 && b > 65535) || !find(ad, 0, c.addr)) continue; c.type = t == 0 ? V_BYTE : t == 1 ? V_WORD : V_LONG; c.value = b; return done(); }
      err = "That code couldn't be read, or it's a kind that isn't supported. If it's a master code, you don't need it here."; return false; } err = codeHelp(); return false;
  }
  if (h.size() == 8) { int ad = X(6, 2) << 8 | X(4, 2); c.value = X(2, 2); if (!find(ad, X(0, 2), c.addr)) { err = noMem; return false; } }      // GameShark: type, value, address (low byte first)
  else if (h.size() == 6 || h.size() == 9) {   // Game Genie: changes what the cartridge reads as
    c.genie = true; c.patch.val = X(0, 2); c.patch.addr = (X(5, 1) ^ 15) << 12 | X(2, 3); c.patch.cmp = -1; if (h.size() == 9) { int g = X(6, 1) << 4 | X(8, 1); c.patch.cmp = ((g >> 2 | g << 6) & 255) ^ 0xBA; } if (c.patch.addr >= 0x8000) { err = "That isn't a valid Game Genie code. Check for a mistyped digit."; return false; }
  } else { err = codeHelp(); return false; } return done();
}
void CheatEngine::load(const fs::path& p) {
  for (auto& l : readLines(p)) {
    auto f = split(l, '\t'); if (f.size() < 6) continue; Cheat c; c.on = f[0] == "1"; c.name = f[5];
    if (f[1] == "code") { std::string e; if (addCode(f[2], c.name, e)) list.back().on = c.on; continue; }
    c.type = atoi(f[2].c_str()); c.addr = strtoul(f[3].c_str(), nullptr, 10); c.value = strtoul(f[4].c_str(), nullptr, 10);
    if (c.type >= 0 && c.type < V_TYPES && valid(c.addr, c.type)) list.push_back(c);
  }
  syncPatches();
}
bool CheatEngine::save(const fs::path& p) const {
  std::string o; for (auto& c : list) o += c.code.empty() ? fmt("%d\tmem\t%d\t%u\t%u\t", c.on, c.type, c.addr, c.value) + c.name + "\n" : fmt("%d\tcode\t%s\t0\t0\t", c.on, c.code.c_str()) + c.name + "\n";
  std::error_code ec; if (o.empty()) { fs::remove(p, ec); return true; } return writeFile(p, o.data(), o.size());
}
