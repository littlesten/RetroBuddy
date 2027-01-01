// Game Boy Advance: memory, graphics, sound, timers, DMA, saves and the cartridge clock.
#include "gba.h"
#include <algorithm>
#include <cstring>
#include <ctime>
#define IO(a) s.io[(a) >> 1]
static bool has(const std::vector<u8>& r, const char* t) { size_t n = strlen(t); for (size_t i = 0; i + n <= r.size(); i += 4) if (r[i] == (u8)t[0] && !memcmp(&r[i], t, n)) return true; return false; }
Gba::Gba() {
  memset(&s, 0, sizeof s); memset(front, 0, sizeof front); memset(back, 0, sizeof back); memset(bios, 0, sizeof bios);
  bios[0x18 / 4] = 0xEA000042;      // our own small interrupt entry: save registers, call the game's handler, return
  static const u32 h[] = {0xE92D500F, 0xE3A00301, 0xE28FE000, 0xE510F004, 0xE8BD500F, 0xE25EF004}; memcpy(&bios[0x128 / 4], h, sizeof h); bios[0x144 / 4] = 0xE55EC002; setOptions({});
}
bool Gba::load(const std::vector<u8>& d, std::string& err) {
  if (d.size() < 0xC0) { err = "This file is too small to be a Game Boy Advance game."; return false; } if (d.size() > (32u << 20)) { err = "This file is too big to be a Game Boy Advance game."; return false; }
  rom = d; size_t n = 0x4000; while (n < rom.size()) n <<= 1; size_t had = rom.size(); rom.resize(n); for (size_t i = had & ~1u; i + 1 < n; i += 2) { rom[i] = i >> 1; rom[i + 1] = i >> 9; } if (had & 1) rom[had - 1] = d.back(); romMask = n - 1;
  title.clear(); for (int i = 0xA0; i < 0xAC && d[i]; i++) if (d[i] >= 32 && d[i] < 127) title += (char)d[i];
  u8 t = has(d, "EEPROM_V") ? GS_EEPROM : has(d, "FLASH1M_V") ? GS_FLASH128 : has(d, "FLASH_V") || has(d, "FLASH512_V") ? GS_FLASH64 : has(d, "SRAM_V") || has(d, "SRAM_F_V") ? GS_SRAM : GS_NONE;
  saveSize = t == GS_EEPROM ? 0x2000 : t == GS_FLASH128 ? 0x20000 : t == GS_FLASH64 ? 0x10000 : 0x8000; hasRtc = has(d, "SIIRTC_V"); memset(&s, 0, sizeof s); memset(s.save, 0xFF, sizeof s.save); s.saveType = t; reset(); return true;
}
void Gba::reset() {
  std::vector<u8> sv(s.save, s.save + sizeof s.save); u8 t = s.saveType, eb = s.eeBits; memset(&s, 0, sizeof s); memcpy(s.save, sv.data(), sv.size()); s.saveType = t; s.eeBits = eb ? eb : 14;
  s.cpsr = 0x1F; s.r[13] = 0x03007F00; s.bank[2][0] = 0x03007FA0; s.bank[3][0] = 0x03007FE0; s.keys = 0x3FF; IO(0x88) = 0x200; IO(0x130) = 0x3FF; IO(0) = 0x80; IO(0x20) = IO(0x26) = IO(0x30) = IO(0x36) = 0x100; IO(0x134) = 0x8000; s.intMem = 0x0D000020; s.biosLatch = 0xE129F000; s.ch[3].lfsr = 0x7FFF; s.vcount = 0x7E; s.waveSize = 0;
  waits(); cyc = 0; s.evLeft = 1; s.r[15] = 0x08000000; flush(); cyc = 0; irqLine = false; audio.clear();
}
void Gba::saveState(u8* p) const { GbaState* q = (GbaState*)p; memcpy(p, &s, stateSize()); q->evLeft = s.evLeft - cyc; }
void Gba::loadState(const u8* p) {
  memcpy(&s, p, stateSize()); cyc = 0; for (auto& c : s.ch) { c.pos &= 63; c.duty &= 3; c.vol &= 15; c.volInit &= 15; if (c.timer < 0 || c.timer > 1 << 26) c.timer = 16; } for (int i = 0; i < 2; i++) { s.ch[i].pos &= 7; s.fifoR[i] &= 31; if (s.fifoN[i] > 32) s.fifoN[i] = 0; }
  s.waveBank &= 1; s.vcount %= 228; s.lineCyc = std::max(0, std::min(1231, s.lineCyc)); s.flBank &= 1; s.rtcPos &= 7; if (s.eePos > 80) s.eePos = 0; for (auto& c : s.rtcBuf) (void)c; busy = false; s.r[15] &= ~1u; for (auto& d : s.dma) d.cnt &= 0x1FFFF; for (auto& t : s.tm) { t.count &= 0xFFFF; t.sub &= 1023; } waits(); irqLine = s.ime && (s.ie & s.iff); s.evLeft = std::max(1, std::min(1232, s.evLeft));
}
void Gba::setOptions(const CoreOptions& o) {
  if (o.look == look) return; look = o.look;
  for (int i = 0; i < 32768; i++) { int r = i & 31, g = i >> 5 & 31, b = i >> 10 & 31, R, G, B; if (look == 0) { R = std::min(960, r * 26 + g * 4 + b * 2) >> 2; G = std::min(960, g * 24 + b * 8) >> 2; B = std::min(960, r * 6 + g * 4 + b * 22) >> 2; R = R * 255 / 240; G = G * 255 / 240; B = B * 255 / 240; } else { R = r << 3 | r >> 2; G = g << 3 | g >> 2; B = b << 3 | b >> 2; } lut[i] = 0xFF000000u | R << 16 | G << 8 | B; }
}
std::vector<u8> Gba::saveData() const { if (s.saveType == GS_NONE && std::all_of(s.save, s.save + saveSize, [](u8 c) { return c == 0xFF; })) return {}; return std::vector<u8>(s.save, s.save + (s.saveType == GS_EEPROM && s.eeBits == 6 ? 512 : saveSize)); }
void Gba::loadSave(const std::vector<u8>& d) { memcpy(s.save, d.data(), std::min<size_t>(d.size(), saveSize)); if (s.saveType == GS_EEPROM) s.eeBits = d.size() == 512 ? 6 : 14; }
std::vector<MemRegion> Gba::memory() { return {{s.ewram, sizeof s.ewram, 0x02000000, "", false}, {s.iwram, sizeof s.iwram, 0x03000000, "", false}}; }
void Gba::setKeys(u32 m) {
  if ((m & 3) == 3) m &= ~3u; if ((m & 12) == 12) m &= ~12u; auto k = [&](int b) { return m >> b & 1; };
  s.keys = 0x3FF & ~(k(K_A) | k(K_B) << 1 | k(K_SELECT) << 2 | k(K_START) << 3 | k(K_RIGHT) << 4 | k(K_LEFT) << 5 | k(K_UP) << 6 | k(K_DOWN) << 7 | k(K_R) << 8 | k(K_L) << 9);
  u16 c = IO(0x132); if (c & 0x4000) { u16 p = ~s.keys & 0x3FF, w = c & 0x3FF; if (c & 0x8000 ? (p & w) == w && w : (p & w) != 0) raise(12); }
}
void Gba::runFrame() { s.frameDone = 0; run(); }

// ---------------------------------------------------------------- memory
void Gba::waits() {
  static const u8 N[] = {4, 3, 2, 8}; u16 w = s.waitcnt; for (int i = 0; i < 16; i++) wsN[i] = wsS[i] = 1; wsN[2] = wsS[2] = 3; const int S[3][2] = {{2, 1}, {4, 1}, {8, 1}};
  for (int i = 0; i < 3; i++) { wsN[8 + i * 2] = wsN[9 + i * 2] = 1 + N[w >> (2 + i * 3) & 3]; wsS[8 + i * 2] = wsS[9 + i * 2] = 1 + S[i][w >> (4 + i * 3) & 1]; } wsN[14] = wsN[15] = wsS[14] = wsS[15] = 1 + N[w & 3]; prefOn = w >> 14 & 1;
}
void Gba::cost(u32 a, int bytes, bool q) {
  if (!bytes) return; int r = a >> 24; if (r > 15) { cyc++; return; }
  if (r >= 8 && r < 14) { if (!(a & 0x1FFFF)) q = false; cyc += (q ? wsS[r] : wsN[r]) + (bytes == 4 ? wsS[r] : 0); s.prefetch = 0; return; }
  int n = r == 2 ? (bytes == 4 ? 6 : 3) : r == 5 || r == 6 ? (bytes == 4 ? 2 : 1) : wsN[r]; cyc += n; if (prefOn) s.prefetch += n;
}
// Fetching code from the cartridge. The prefetch buffer reads ahead while the processor is busy elsewhere.
u32 Gba::fetch16(u32 a, bool q) {
  int r = a >> 24; if (r >= 8 && r < 14) { int w = q ? wsS[r] : wsN[r]; if (q && prefOn && s.prefetch) { int c = std::min<int>(s.prefetch, 8 * w); int take = std::min(c, w - 1); cyc += w - take; s.prefetch = c - take; } else cyc += w; return s.openBus = romHalf(a); }
  cost(a, 2, true); switch (r) { case 0: if (a < 0x180) { s.biosLatch = bios[a >> 2]; return a & 2 ? s.biosLatch >> 16 : s.biosLatch & 0xFFFF; } return 0; case 2: return s.openBus = *(u16*)&s.ewram[a & 0x3FFFE]; case 3: return s.openBus = *(u16*)&s.iwram[a & 0x7FFE]; default: cyc -= 1; return rd16(a, true); }
}
u32 Gba::fetch32(u32 a, bool q) {
  int r = a >> 24; if (r >= 8 && r < 14) { int w = wsS[r] + (q ? wsS[r] : wsN[r]); if (q && prefOn && s.prefetch) { int c = std::min<int>(s.prefetch, 8 * wsS[r]); int take = std::min(c, w - 1); cyc += w - take; s.prefetch = c - take; } else cyc += w; return s.openBus = romHalf(a) | (u32)romHalf(a + 2) << 16; }
  cost(a, 4, true); switch (r) { case 0: if (a < 0x180) { return s.biosLatch = bios[a >> 2]; } return 0; case 2: return s.openBus = *(u32*)&s.ewram[a & 0x3FFFC]; case 3: return s.openBus = *(u32*)&s.iwram[a & 0x7FFC]; default: cyc -= 1; return rd32(a, true); }
}
u16 Gba::romHalf(u32 a) {
  u32 o = a & 0x1FFFFFE; if (s.gpioOn && o >= 0xC4 && o <= 0xC8) return gpioRead(o); if (o > romMask) return a >> 1; u16 v = *(u16*)&rom[o]; for (auto& p : patches) if (((p.addr ^ o) & 0x1FFFFFE) == 0) v = p.val; return v;
}
static inline u32 vr(u32 a) { a &= 0x1FFFF; return a >= 0x18000 ? a - 0x8000 : a; }
u32 Gba::rd32(u32 a, bool q) {
  a &= ~3u; cost(a, 4, q); switch (a >> 24) {
    case 0: if (a < 0x4000) return s.r[15] < 0x4000 && a < 0x180 ? bios[a >> 2] : s.biosLatch; break; case 2: return *(u32*)&s.ewram[a & 0x3FFFC]; case 3: return *(u32*)&s.iwram[a & 0x7FFC]; case 4: return io16(a) | (u32)io16(a + 2) << 16;
    case 5: return *(u32*)&s.pal[a & 0x3FC]; case 6: return *(u32*)&s.vram[vr(a)]; case 7: return *(u32*)&s.oam[a & 0x3FC]; case 13: if (s.saveType == GS_EEPROM && (rom.size() <= 0x1000000 || (a & 0x1FFFFFF) >= 0x1FFFF00)) return eeRead(); [[fallthrough]];
    case 8: case 9: case 10: case 11: case 12: return romHalf(a) | (u32)romHalf(a + 2) << 16; case 14: case 15: return saveRead(a) * 0x01010101u; }
  return s.cpsr & 0x20 ? s.openBus * 0x10001u : s.openBus;
}
u32 Gba::rd16(u32 a, bool q) {
  u32 u = a; a &= ~1u; cost(a, 2, q); switch (a >> 24) {
    case 0: if (a < 0x4000) return (s.r[15] < 0x4000 && a < 0x180 ? bios[a >> 2] : s.biosLatch) >> (a & 2) * 8 & 0xFFFF; break; case 2: return *(u16*)&s.ewram[a & 0x3FFFE]; case 3: return *(u16*)&s.iwram[a & 0x7FFE]; case 4: return io16(a);
    case 5: return *(u16*)&s.pal[a & 0x3FE]; case 6: return *(u16*)&s.vram[vr(a)]; case 7: return *(u16*)&s.oam[a & 0x3FE]; case 13: if (s.saveType == GS_EEPROM && (rom.size() <= 0x1000000 || (a & 0x1FFFFFF) >= 0x1FFFF00)) return eeRead(); [[fallthrough]];
    case 8: case 9: case 10: case 11: case 12: return romHalf(a); case 14: case 15: return saveRead(u) * 0x101u; }
  return (s.cpsr & 0x20 ? s.openBus * 0x10001u : s.openBus) >> (a & 2) * 8 & 0xFFFF;
}
u32 Gba::rd8(u32 a) {
  switch (a >> 24) { case 2: cost(a, 1, false); return s.ewram[a & 0x3FFFF]; case 3: cost(a, 1, false); return s.iwram[a & 0x7FFF]; case 14: case 15: cost(a, 1, false); return saveRead(a); default: return rd16(a & ~1u) >> (a & 1) * 8 & 255; }
}
void Gba::wr32(u32 a, u32 v, bool q) {
  u32 u = a; a &= ~3u; cost(a, 4, q); switch (a >> 24) { case 2: *(u32*)&s.ewram[a & 0x3FFFC] = v; break; case 3: *(u32*)&s.iwram[a & 0x7FFC] = v; break; case 4: ioW(a, v, 0xFFFF); ioW(a + 2, v >> 16, 0xFFFF); break; case 5: *(u32*)&s.pal[a & 0x3FC] = v; break; case 6: *(u32*)&s.vram[vr(a)] = v; break; case 7: *(u32*)&s.oam[a & 0x3FC] = v; break; case 8: gpioWrite(a & 0x1FFFFFF, v); gpioWrite((a & 0x1FFFFFF) + 2, v >> 16); break; case 13: if (s.saveType == GS_EEPROM) eeWrite(v); break; case 14: case 15: saveWrite(u, v >> (u & 3) * 8); break; }
}
void Gba::wr16(u32 a, u32 v, bool q) {
  u32 u = a; a &= ~1u; cost(a, 2, q); switch (a >> 24) { case 2: *(u16*)&s.ewram[a & 0x3FFFE] = v; break; case 3: *(u16*)&s.iwram[a & 0x7FFE] = v; break; case 4: ioW(a, v, 0xFFFF); break; case 5: *(u16*)&s.pal[a & 0x3FE] = v; break; case 6: *(u16*)&s.vram[vr(a)] = v; break; case 7: *(u16*)&s.oam[a & 0x3FE] = v; break; case 8: gpioWrite(a & 0x1FFFFFF, v); break; case 13: if (s.saveType == GS_EEPROM) eeWrite(v); break; case 14: case 15: saveWrite(u, v >> (u & 1) * 8); break; }
}
void Gba::wr8(u32 a, u32 v) {
  v &= 255; cost(a, 1, false); switch (a >> 24) { case 2: s.ewram[a & 0x3FFFF] = v; break; case 3: s.iwram[a & 0x7FFF] = v; break; case 4: ioW(a & ~1u, v * 0x101, a & 1 ? 0xFF00 : 0xFF); break; case 5: *(u16*)&s.pal[a & 0x3FE] = v * 0x101; break; case 6: { u32 o = vr(a) & ~1u; if (o < ((IO(0) & 7) >= 3 ? 0x14000u : 0x10000u)) *(u16*)&s.vram[o] = v * 0x101; break; } case 14: case 15: saveWrite(a, v); break; }
}
u16 Gba::io16(u32 a) {
  if ((a & 0xFFFFFC) == 0x800) return a & 2 ? s.intMem >> 16 : s.intMem; a &= 0xFFFFFF; if (a >= 0x400) return s.openBus >> (a & 2) * 8; if (a == 4 || a == 6 || (a >= 0x60 && a < 0xA8) || (a >= 0x100 && a < 0x110)) sync();
  switch (a) {
    case 0x04: return (IO(4) & 0xFFF8) | (s.vcount >= 160 && s.vcount < 227) | (s.lineCyc >= 1006) << 1 | (s.vcount == IO(4) >> 8) << 2; case 0x06: return s.vcount; case 0x100: case 0x104: case 0x108: case 0x10C: return s.tm[(a - 0x100) / 4].count; case 0x130: return s.keys;
    case 0x200: return s.ie; case 0x202: return s.iff; case 0x204: return s.waitcnt; case 0x208: return s.ime; case 0x300: return 1;
    case 0x48: case 0x4A: return IO(a) & 0x3F3F; case 0x50: return IO(a) & 0x3FFF; case 0x52: return IO(a) & 0x1F1F; case 0x60: return IO(a) & 0x7F; case 0x62: case 0x68: return IO(a) & 0xFFC0; case 0x64: case 0x6C: case 0x74: return IO(a) & 0x4000; case 0x70: return IO(a) & 0xE0; case 0x72: return IO(a) & 0xE000; case 0x78: return IO(a) & 0xFF00; case 0x7C: return IO(a) & 0x40FF; case 0x80: return IO(a) & 0xFF77; case 0x82: return IO(a) & 0x770F;
    case 0x84: return s.apuOn << 7 | s.ch[0].on | s.ch[1].on << 1 | s.ch[2].on << 2 | s.ch[3].on << 3; case 0xBA: case 0xC6: case 0xD2: return IO(a) & 0xF7E0; case 0xDE: return IO(a) & 0xFFE0;
    case 0x66: case 0x6A: case 0x6E: case 0x76: case 0x7A: case 0x7E: case 0x86: case 0x8A: case 0xB8: case 0xC4: case 0xD0: case 0xDC: case 0x136: case 0x142: case 0x15A: case 0x206: case 0x20A: case 0x302: return 0;
  }
  if ((a >= 0x10 && a < 0x48) || (a >= 0x4C && a < 0x50) || (a >= 0x54 && a < 0x60) || (a >= 0x8C && a < 0x90) || (a >= 0xA0 && a < 0xB8) || (a >= 0xBC && a < 0xC4) || (a >= 0xC8 && a < 0xD0) || (a >= 0xD4 && a < 0xDC) || (a >= 0xE0 && a < 0x100) || (a >= 0x110 && a < 0x120)) return s.openBus >> (a & 2) * 8;
  if (a >= 0x90 && a < 0xA0) { u8* w = s.wave[s.waveBank ^ 1] + (a - 0x90); return w[0] | w[1] << 8; } return IO(a);
}
void Gba::ioW(u32 a, u16 v, u16 m) {
  a &= 0xFFFFFF; if ((a & 0xFFFC) == 0x800 && a >= 0x800) { if (a & 2) s.intMem = (s.intMem & 0xFFFF) | v << 16; else s.intMem = (s.intMem & 0xFFFF0000) | v; return; } if (a >= 0x400) return;
  if (a >= 0x60 && a < 0xA8) { sync(); apuW(a, v, m); return; } u16 n = (IO(a) & ~m) | (v & m);
  if (a >= 0xB0 && a < 0xE0) { int i = (a - 0xB0) / 12, k = (a - 0xB0) % 12; if (k == 10) dmaCtl(i, n); else IO(a) = n; return; }
  if (a >= 0x100 && a < 0x110) { sync(); int i = (a - 0x100) / 4; auto& t = s.tm[i]; if (!(a & 2)) { t.reload = (t.reload & ~m) | (v & m); return; } u16 o = t.ctl; t.ctl = (o & ~m) | (v & m); IO(a) = t.ctl & 0xC7; t.ctl = IO(a); if (!(o & 0x80) && (t.ctl & 0x80)) { t.count = t.reload; t.sub = -2; } s.evLeft = 0; return; }
  switch (a) {
    case 0x00: IO(0) = n; return; case 0x04: IO(4) = (n & 0xFF38) | (IO(4) & 7); return; case 0x06: return; case 0x08: case 0x0A: IO(a) = n & 0xDFFF; return; case 0x130: return;
    case 0x28: case 0x2A: case 0x38: case 0x3A: IO(a) = n; { int i = a >= 0x38; u32 b = a & ~2u; s.bgx[i] = (s32)((IO(b) | (u32)IO(b + 2) << 16) << 4) >> 4; } return; case 0x2C: case 0x2E: case 0x3C: case 0x3E: IO(a) = n; { int i = a >= 0x3C; u32 b = a & ~2u; s.bgy[i] = (s32)((IO(b) | (u32)IO(b + 2) << 16) << 4) >> 4; } return;
    case 0x128: IO(a) = n & ~0x80; if ((n & 0x4080) == 0x4080) raise(7); return; case 0x132: IO(a) = n; return;
    case 0x200: s.ie = ((s.ie & ~m) | (v & m)) & 0x3FFF; irqLine = s.ime && (s.ie & s.iff); return; case 0x202: s.iff &= ~(v & m); irqLine = s.ime && (s.ie & s.iff); return; case 0x204: s.waitcnt = ((s.waitcnt & ~m) | (v & m)) & 0x5FFF; waits(); return; case 0x208: if (m & 1) s.ime = v & 1; irqLine = s.ime && (s.ie & s.iff); return; case 0x300: if (m & 0xFF00) s.halted = 1; return;
  }
  IO(a) = n;
}

// ---------------------------------------------------------------- DMA and timers
void Gba::dmaCtl(int i, u16 v) {
  auto& d = s.dma[i]; u32 b = 0xB0 + i * 12; u16 o = d.ctl; d.ctl = v; IO(b + 10) = v; if ((o & 0x8000) || !(v & 0x8000)) { d.on = v >> 15; return; }
  d.isrc = (IO(b) | (u32)IO(b + 2) << 16) & (i ? 0x0FFFFFFF : 0x07FFFFFF); d.idst = (IO(b + 4) | (u32)IO(b + 6) << 16) & (i == 3 ? 0x0FFFFFFF : 0x07FFFFFF); d.icnt = IO(b + 8); d.src = d.isrc; d.dst = d.idst; d.cnt = i == 3 ? d.icnt : d.icnt & 0x3FFF; if (!d.cnt) d.cnt = i == 3 ? 0x10000 : 0x4000; d.on = 1; if (!(v >> 12 & 3)) { cyc += 2; dmaRun(i); }
}
void Gba::dmaTrig(int w) { for (int i = 0; i < 4; i++) if (s.dma[i].on && (s.dma[i].ctl >> 12 & 3) == w) dmaRun(i); }
void Gba::dmaRun(int i) {
  auto& d = s.dma[i]; bool w = d.ctl >> 10 & 1, fifo = (i == 1 || i == 2) && (d.ctl >> 12 & 3) == 3; static const int ST[] = {1, -1, 0, 1}; int sz = w || fifo ? 4 : 2, ds = fifo ? 0 : ST[d.ctl >> 5 & 3] * sz, ss = ST[d.ctl >> 7 & 3] * sz; u32 n = fifo ? 4 : d.cnt; if (d.src >= 0x08000000 && d.src < 0x0E000000) ss = sz;
  if (i == 3 && s.saveType == GS_EEPROM && (d.dst >> 24) == 13 && !s.eeState) { if (n == 9 || n == 73) s.eeBits = 6; else if (n == 17 || n == 81) s.eeBits = 14; } u8 seq = s.seq; bool q = false; cyc += 2; u32 pf = s.prefetch;
  while (n--) { if (sz == 4) { if (d.src >= 0x02000000) s.dmaLatch = rd32(d.src, q); wr32(d.dst, s.dmaLatch, q); } else { if (d.src >= 0x02000000) s.dmaLatch = rd16(d.src, q) * 0x10001u; wr16(d.dst, s.dmaLatch >> (d.dst & 2) * 8, q); } d.src += ss; d.dst += ds; q = true; }
  s.seq = seq; s.prefetch = pf; if (d.ctl & 0x4000) raise(8 + i); if ((d.ctl & 0x200) && (d.ctl >> 12 & 3)) { d.cnt = i == 3 ? d.icnt : d.icnt & 0x3FFF; if (!d.cnt) d.cnt = i == 3 ? 0x10000 : 0x4000; if ((d.ctl >> 5 & 3) == 3) d.dst = d.idst; } else { d.on = 0; d.ctl &= 0x7FFF; IO(0xB0 + i * 12 + 10) = d.ctl; }
}
void Gba::overflow(int i) {
  auto& t = s.tm[i]; if (t.ctl & 0x40) raise(3 + i); u16 h = IO(0x82);
  if (i < 2 && s.apuOn) for (int f = 0; f < 2; f++) if ((h >> (10 + f * 4) & 1) == i) { if (s.fifoN[f]) { s.dsample[f] = s.fifo[f][s.fifoR[f]]; s.fifoR[f] = (s.fifoR[f] + 1) & 31; s.fifoN[f]--; } if (s.fifoN[f] <= 16) for (int d = 1; d < 3; d++) if (s.dma[d].on && (s.dma[d].ctl >> 12 & 3) == 3 && s.dma[d].idst == 0x040000A0u + f * 4) dmaRun(d); }
  if (i < 3 && (s.tm[i + 1].ctl & 0x84) == 0x84 && ++s.tm[i + 1].count > 0xFFFF) { s.tm[i + 1].count = s.tm[i + 1].reload; overflow(i + 1); }
}
static const u8 PRE[] = {0, 6, 8, 10};
void Gba::timers(int n) { for (int i = 0; i < 4; i++) { auto& t = s.tm[i]; if ((t.ctl & 0x84) != 0x80 && !(i == 0 && (t.ctl & 0x80))) continue; t.sub += n; if (t.sub < 0) continue; int p = PRE[t.ctl & 3]; u32 k = t.sub >> p; t.sub &= (1 << p) - 1; t.count += k; while (t.count > 0xFFFF) { t.count = t.count - 0x10000 + t.reload; overflow(i); } } }
void Gba::sync() {
  if (busy) return; busy = true; int n = cyc; cyc = 0; s.cycles += n; apu(n); timers(n); s.lineCyc += n; if (s.lineCyc >= 1006 && !s.hbl) { s.hbl = 1; if (s.vcount < 160) { draw(); dmaTrig(2); } if (IO(4) & 16) raise(1); if (s.vcount >= 2 && s.vcount < 162 && s.dma[3].on && (s.dma[3].ctl >> 12 & 3) == 3) { dmaRun(3); } }
  if (s.lineCyc >= 1232) { s.lineCyc -= 1232; s.hbl = 0; line(); }
  int e = (s.hbl ? 1232 : 1006) - s.lineCyc; for (int i = 0; i < 4; i++) { auto& t = s.tm[i]; if ((t.ctl & 0x84) == 0x80 || (i == 0 && (t.ctl & 0x80))) { s64 k = ((s64)(0x10000 - t.count) << PRE[t.ctl & 3]) - t.sub; if (k < e) e = (int)k; } } s.evLeft = std::max(1, e); busy = false;
}
void Gba::line() {
  if (++s.vcount == 228) s.vcount = 0; u16 st = IO(4); if (s.vcount == st >> 8 && (st & 32)) raise(2);
  if (s.vcount == 160) { if (st & 8) raise(0); dmaTrig(1); std::copy(back, back + 240 * 160, front); s.frameDone = 1; for (int i = 0; i < 2; i++) { u32 b = 0x28 + i * 16; s.bgx[i] = (s32)((IO(b) | (u32)IO(b + 2) << 16) << 4) >> 4; s.bgy[i] = (s32)((IO(b + 4) | (u32)IO(b + 6) << 16) << 4) >> 4; } }
  if (s.vcount == 162 && s.dma[3].on && (s.dma[3].ctl >> 12 & 3) == 3) { s.dma[3].on = 0; s.dma[3].ctl &= 0x7FFF; IO(0xDE) = s.dma[3].ctl; }
}

// ---------------------------------------------------------------- picture
void Gba::bgText(int n, u16* o) {
  u16 c = IO(8 + n * 2); int cb = (c >> 2 & 3) * 0x4000, sb = (c >> 8 & 31) * 0x800, w = c >> 14 & 1 ? 512 : 256, h = c >> 15 ? 512 : 256, y = s.vcount, mx = 1; if (c & 64) { y -= y % ((IO(0x4C) >> 4 & 15) + 1); mx = (IO(0x4C) & 15) + 1; }
  y = (y + IO(0x12 + n * 4)) & (h - 1); int x0 = IO(0x10 + n * 4) & 511; const u16* pal = (u16*)s.pal; if (y >= 256) sb += w == 512 ? 0x1000 : 0x800; const u16* row = (u16*)&s.vram[(sb + (y >> 3 & 31) * 64) & 0xFFFF]; bool big = c & 128; int lastT = -1; u16 e = 0; const u8* t = nullptr;
  for (int x = 0; x < 240; x++) {
    int px = (x0 + x) & (w - 1), tx = px >> 3; if (tx != lastT) { lastT = tx; const u16* r = px >= 256 ? (u16*)&s.vram[((u8*)row - s.vram + 0x800) & 0xFFFF] : row; e = r[tx & 31]; int ty = e & 0x800 ? 7 - (y & 7) : y & 7; u32 a = cb + (e & 1023) * (big ? 64 : 32) + ty * (big ? 8 : 4); t = a < 0x10000 ? &s.vram[a] : nullptr; }
    int k = e & 0x400 ? 7 - (px & 7) : px & 7; u8 v = !t ? 0 : big ? t[k] : t[k >> 1] >> (k & 1) * 4 & 15; o[x] = !v ? 0x8000 : pal[big ? v : (e >> 12) * 16 + v] & 0x7FFF;
  }
  if (mx > 1) for (int x = 0; x < 240; x++) o[x] = o[x - x % mx];
}
void Gba::bgAff(int n, u16* o, int mode) {
  int i = n - 2; u16 c = IO(8 + n * 2); s16 pa = IO(0x20 + i * 16), pc = IO(0x24 + i * 16); s32 X = s.bgx[i], Y = s.bgy[i]; const u16* pal = (u16*)s.pal; int mx = 1; if (c & 64) { mx = (IO(0x4C) & 15) + 1; int v = (IO(0x4C) >> 4 & 15) + 1, k = s.vcount % v; X -= k * (s16)IO(0x22 + i * 16); Y -= k * (s16)IO(0x26 + i * 16); }
  int cb = (c >> 2 & 3) * 0x4000, sb = (c >> 8 & 31) * 0x800, sz = 128 << (c >> 14); u32 pg = IO(0) & 16 ? 0xA000 : 0;
  for (int x = 0; x < 240; x++, X += pa, Y += pc) {
    int px = X >> 8, py = Y >> 8; u16 v = 0x8000;
    if (mode < 3) { if (c & 0x2000) { px &= sz - 1; py &= sz - 1; } if (px >= 0 && py >= 0 && px < sz && py < sz) { u8 t = s.vram[(sb + (py >> 3) * (sz >> 3) + (px >> 3)) & 0xFFFF]; u32 a = cb + t * 64 + (py & 7) * 8 + (px & 7); u8 k = a < 0x10000 ? s.vram[a] : 0; if (k) v = pal[k] & 0x7FFF; } }
    else if (mode == 3) { if (px >= 0 && py >= 0 && px < 240 && py < 160) v = *(u16*)&s.vram[(py * 240 + px) * 2] & 0x7FFF; } else if (mode == 4) { if (px >= 0 && py >= 0 && px < 240 && py < 160) { u8 k = s.vram[pg + py * 240 + px]; if (k) v = pal[k] & 0x7FFF; } } else if (px >= 0 && py >= 0 && px < 160 && py < 128) v = *(u16*)&s.vram[pg + (py * 160 + px) * 2] & 0x7FFF;
    o[x] = v;
  }
  if (mx > 1) for (int x = 0; x < 240; x++) o[x] = o[x - x % mx];
}
// at: bits 0-1 priority, 2 semi-transparent, 7 inside the object window
void Gba::objs(u16* o, u8* at) {
  static const u8 SZ[3][4][2] = {{{8, 8}, {16, 16}, {32, 32}, {64, 64}}, {{16, 8}, {32, 8}, {32, 16}, {64, 32}}, {{8, 16}, {8, 32}, {16, 32}, {32, 64}}}; const u16* pal = (u16*)&s.pal[0x200]; bool one = IO(0) & 64; int left = IO(0) & 32 ? 954 : 1210, mode = IO(0) & 7;
  for (int i = 0; i < 128 && left > 0; i++) {
    const u16* a = (u16*)&s.oam[i * 8]; bool af = a[0] & 256; if (!af && (a[0] & 512)) continue; int sh = a[0] >> 14; if (sh == 3) continue; int w = SZ[sh][a[1] >> 14][0], h = SZ[sh][a[1] >> 14][1], bw = w, bh = h, y = a[0] & 255, x = (s32)((u32)a[1] << 23) >> 23, gm = a[0] >> 10 & 3; if (gm == 3) continue; if (af && (a[0] & 512)) { bw *= 2; bh *= 2; } if (y + bh > 256) y -= 256; int ly = s.vcount - y; if (ly < 0 || ly >= bh) continue;
    left -= af ? 10 + bw * 2 : bw; bool big = a[0] & 0x2000, mos = a[0] & 0x1000; int mh = 1; if (mos) { mh = (IO(0x4C) >> 8 & 15) + 1; int mv = (IO(0x4C) >> 12) + 1; ly = (s.vcount - s.vcount % mv) - y; if (ly < 0) ly = 0; }
    int tile = a[2] & 1023, pr = a[2] >> 10 & 3, pb = (a[2] >> 12) * 16, step = one ? w >> 3 << big : 32; if (big && !one) tile &= ~1; s32 pa = 256, pbb = 0, pc = 0, pd = 256; if (af) { const u16* m = (u16*)&s.oam[(a[1] >> 9 & 31) * 32]; pa = (s16)m[3]; pbb = (s16)m[7]; pc = (s16)m[11]; pd = (s16)m[15]; }
    for (int q = 0; q < bw; q++) {
      int sx = x + q; if (sx < 0 || sx >= 240) continue; int lx = q; if (mos) { lx = sx - sx % mh - x; if (lx < 0) lx = 0; } int tx, ty; if (af) { int dx = lx - bw / 2, dy = ly - bh / 2; tx = ((pa * dx + pbb * dy) >> 8) + w / 2; ty = ((pc * dx + pd * dy) >> 8) + h / 2; if (tx < 0 || ty < 0 || tx >= w || ty >= h) continue; } else { tx = a[1] & 0x1000 ? w - 1 - lx : lx; ty = a[1] & 0x2000 ? h - 1 - ly : ly; if (tx < 0 || tx >= w) continue; }
      int t = (tile + (ty >> 3) * step + ((tx >> 3) << big)) & 1023; if (mode >= 3 && t < 512) continue; u32 ad = 0x10000 + t * 32 + (ty & 7) * (big ? 8 : 4) + (big ? tx & 7 : (tx & 7) >> 1); if (ad >= 0x18000) ad -= 0x8000; u8 v = s.vram[ad]; if (!big) v = v >> (tx & 1) * 4 & 15;
      if (gm == 2) { if (v) at[sx] |= 128; continue; } if (o[sx] != 0x8000 && (at[sx] & 3) <= pr) continue; if (v) { o[sx] = pal[big ? v : pb + v] & 0x7FFF; at[sx] = (at[sx] & 128) | pr | (gm == 1) << 2; } else if (o[sx] != 0x8000) at[sx] = (at[sx] & ~3) | pr;
    }
  }
}
void Gba::draw() {
  u32* out = back + s.vcount * 240; u16 dc = IO(0); int mode = dc & 7; if (dc & 128) { std::fill(out, out + 240, 0xFFFFFFFF); }
  else {
    u16 L[5][240]; u8 at[240] = {}; int ord[4], n = 0; for (int p = 0; p < 4; p++) for (int b = 0; b < 4; b++) if ((dc >> (8 + b) & 1) && (IO(8 + b * 2) & 3) == p && (mode == 0 || (mode == 1 && b < 3) || (mode == 2 && b >= 2) || (mode >= 3 && b == 2))) ord[n++] = b;
    for (int i = 0; i < n; i++) { int b = ord[i]; if (mode == 0 || (mode == 1 && b < 2)) bgText(b, L[b]); else bgAff(b, L[b], mode); } bool ob = dc & 0x1000; std::fill(L[4], L[4] + 240, 0x8000); if (ob) objs(L[4], at);
    u16 bc = IO(0x50), bd = ((u16*)s.pal)[0] & 0x7FFF; int bm = bc >> 6 & 3, ea = std::min(16, IO(0x52) & 31), eb = std::min(16, IO(0x52) >> 8 & 31), ey = std::min(16, IO(0x54) & 31); bool win = dc & 0xE000; u8 wm[240]; if (win) { memset(wm, IO(0x4A) & 63, 240); if (dc & 0x8000) for (int x = 0; x < 240; x++) if (at[x] & 128) wm[x] = IO(0x4A) >> 8 & 63;
      for (int k = 1; k >= 0; k--) if (dc >> (13 + k) & 1) { int y1 = IO(0x44 + k * 2) >> 8, y2 = IO(0x44 + k * 2) & 255, x1 = IO(0x40 + k * 2) >> 8, x2 = IO(0x40 + k * 2) & 255, y = s.vcount; bool in = y1 <= y2 ? y >= y1 && y < y2 : y >= y1 || y < y2; if (!in) continue; u8 v = IO(0x48) >> k * 8 & 63; for (int x = 0; x < 240; x++) if (x1 <= x2 ? x >= x1 && x < x2 : x >= x1 || x < x2) wm[x] = v; } }
    bool green = IO(2) & 1; u16 res[240];
    for (int x = 0; x < 240; x++) {
      u8 w = win ? wm[x] : 63; u16 c1 = bd, c2 = bd; int t1 = 5, t2 = 5, op = ob && (w & 16) && L[4][x] != 0x8000 ? at[x] & 3 : 9; bool semi = false; int got = 0; auto put = [&](u16 c, int t) { if (!got) { c1 = c; t1 = t; } else { c2 = c; t2 = t; } got++; };
      for (int i = 0; i < n && got < 2; i++) { int b = ord[i], p = IO(8 + b * 2) & 3; if (op <= p) { semi = at[x] & 4 && !got; put(L[4][x], 4); op = 9; if (got == 2) break; } if ((w >> b & 1) && L[b][x] != 0x8000) put(L[b][x], b); } if (op < 9 && got < 2) { semi = at[x] & 4 && !got; put(L[4][x], 4); }
      u16 c = c1; auto mix = [](u16 a, u16 b, int p, int q) { int r = std::min(31, ((a & 31) * p + (b & 31) * q) >> 4), g = std::min(31, ((a >> 5 & 31) * p + (b >> 5 & 31) * q) >> 4), l = std::min(31, ((a >> 10 & 31) * p + (b >> 10 & 31) * q) >> 4); return (u16)(r | g << 5 | l << 10); };
      if (semi && (bc >> (8 + t2) & 1)) c = mix(c1, c2, ea, eb); else if ((w & 32) && bm && (bc >> t1 & 1)) { if (bm == 1) { if (bc >> (8 + t2) & 1) c = mix(c1, c2, ea, eb); } else if (bm == 2) c = mix(c1, 0x7FFF, 16 - ey, ey); else c = mix(c1, 0, 16 - ey, 0); }
      res[x] = c;
    }
    if (green) for (int x = 0; x < 240; x += 2) { u16 g = res[x] & 0x3E0; res[x] = (res[x] & ~0x3E0) | (res[x + 1] & 0x3E0); res[x + 1] = (res[x + 1] & ~0x3E0) | g; } for (int x = 0; x < 240; x++) out[x] = lut[res[x]];
  }
  for (int i = 0; i < 2; i++) { s.bgx[i] += (s16)IO(0x22 + i * 16); s.bgy[i] += (s16)IO(0x26 + i * 16); }
}

// ---------------------------------------------------------------- sound
static const u8 DUTY[4] = {0x01, 0x81, 0x87, 0x7E};
static int nper(u16 r) { int d = r & 7; return (d ? d * 16 : 8) << (r >> 4 & 15) << 2; }
void Gba::apu(int n) {
  while (n > 0) {
    int k = std::min(n, 128); n -= k; if (s.apuOn) {
      s.fsCnt += k; if (s.fsCnt >= 32768) { s.fsCnt -= 32768; apuSeq(); }
      for (int i = 0; i < 2; i++) { auto& c = s.ch[i]; if (!c.on) { c.sample = 0; continue; } c.timer -= k; while (c.timer <= 0) { c.timer += (2048 - c.freq) * 16; c.pos = (c.pos + 1) & 7; } c.sample = DUTY[c.duty] >> c.pos & 1 ? c.vol : 0; }
      auto& w = s.ch[2]; if (w.on) { w.timer -= k; while (w.timer <= 0) { w.timer += (2048 - w.freq) * 8; w.pos = (w.pos + 1) & 31; if (!w.pos && s.waveSize) s.waveBank ^= 1; } u8 v = s.wave[s.waveBank][w.pos >> 1]; v = w.pos & 1 ? v & 15 : v >> 4; w.sample = w.volInit & 4 ? v * 3 / 4 : (w.volInit & 3) ? v >> ((w.volInit & 3) - 1) : 0; } else w.sample = 0;
      auto& q = s.ch[3]; if (q.on) { q.timer -= k; int p = nper(IO(0x7C)); while (q.timer <= 0) { q.timer += p; u16 b = (q.lfsr ^ q.lfsr >> 1) & 1; q.lfsr = q.lfsr >> 1 | b << 14; if (q.narrow) q.lfsr = (q.lfsr & ~0x40) | b << 6; } q.sample = q.lfsr & 1 ? 0 : q.vol; } else q.sample = 0;
    } if (!muted) apuOut(k);
  }
}
void Gba::apuOut(int k) {
  int l = 0, r = 0; if (s.apuOn) { u16 a = IO(0x80), h = IO(0x82); int pl = 0, pr = 0; for (int i = 0; i < 4; i++) { if (a >> (12 + i) & 1) pl += s.ch[i].sample; if (a >> (8 + i) & 1) pr += s.ch[i].sample; } int sh = 2 - std::min(2, h & 3); l = pl * ((a >> 4 & 7) + 1) >> sh; r = pr * ((a & 7) + 1) >> sh;
    for (int f = 0; f < 2; f++) { int v = s.dsample[f] * (h >> (2 + f) & 1 ? 4 : 2); if (h >> (9 + f * 4) & 1) l += v; if (h >> (8 + f * 4) & 1) r += v; } l = std::max(-512, std::min(511, l)); r = std::max(-512, std::min(511, r)); }
  acL += l * k; acR += r * k; acN += k; sph += k; if (sph >= spp) { sph -= spp; double x = acL / acN, y = acR / acN; acL = acR = acN = 0; hpL += (x - hpL) * .002; hpR += (y - hpR) * .002; audio.push_back((s16)std::max(-32000.0, std::min(32000.0, (x - hpL) * 40))); audio.push_back((s16)std::max(-32000.0, std::min(32000.0, (y - hpR) * 40))); if (sph >= spp) sph = 0; }
}
static int sweep(GbaPsg& c) { int d = c.shadow >> c.swShift, f = c.swNeg ? c.shadow - d : c.shadow + d; if (f > 2047) c.on = 0; return f; }
void Gba::apuSeq() {
  if (!(s.fsStep & 1)) for (auto& c : s.ch) if (c.lenOn && c.len && !--c.len) c.on = 0;
  if ((s.fsStep & 3) == 2) { auto& c = s.ch[0]; if (c.swCnt && !--c.swCnt) { c.swCnt = c.swPer ? c.swPer : 8; if (c.swOn && c.swPer) { int f = sweep(c); if (f <= 2047 && c.swShift) { c.freq = c.shadow = f; sweep(c); } } } }
  if (s.fsStep == 7) for (int i : {0, 1, 3}) { auto& c = s.ch[i]; if (c.envPer && c.envCnt && !--c.envCnt) { c.envCnt = c.envPer; if (c.envDir && c.vol < 15) c.vol++; else if (!c.envDir && c.vol) c.vol--; } } s.fsStep = (s.fsStep + 1) & 7;
}
void Gba::trig(int i) {
  auto& c = s.ch[i]; c.on = c.dac; if (!c.len) c.len = i == 2 ? 256 : 64; if (i == 2) { c.pos = 0; c.timer = (2048 - c.freq) * 8; return; } c.vol = c.volInit; c.envCnt = c.envPer; if (i == 3) { c.lfsr = 0x7FFF; c.timer = nper(IO(0x7C)); return; } c.timer = (2048 - c.freq) * 16; if (!i) { c.shadow = c.freq; c.swCnt = c.swPer ? c.swPer : 8; c.swOn = c.swPer || c.swShift; if (c.swShift) sweep(c); }
}
void Gba::fifoPush(int f, u32 v) { for (int i = 0; i < 4; i++) if (s.fifoN[f] < 32) { s.fifo[f][(s.fifoR[f] + s.fifoN[f]) & 31] = v >> i * 8; s.fifoN[f]++; } }
void Gba::apuW(u32 a, u16 v, u16 m) {
  if (a >= 0xA0) { int f = a >= 0xA4; for (int i = 0; i < 2; i++) if ((m >> i * 8 & 255) && s.fifoN[f] < 32) { s.fifo[f][(s.fifoR[f] + s.fifoN[f]) & 31] = v >> i * 8; s.fifoN[f]++; } return; } if (a >= 0x90) { u8* w = s.wave[s.waveBank ^ 1] + (a - 0x90); if (m & 255) w[0] = v; if (m >> 8) w[1] = v >> 8; return; }
  u16 n = (IO(a) & ~m) | (v & m); if (a == 0x84) { if (!(m & 255)) return; bool on = v & 128; if (s.apuOn && !on) { memset(s.ch, 0, sizeof s.ch); for (u32 b = 0x60; b < 0x82; b += 2) IO(b) = 0; s.ch[3].lfsr = 0x7FFF; } if (!s.apuOn && on) s.fsStep = 0; s.apuOn = on; IO(a) = v & 128; return; }
  if (a == 0x88) { IO(a) = n; return; } if (a == 0x82) { IO(a) = n & 0x770F; for (int f = 0; f < 2; f++) if (n >> (11 + f * 4) & 1) { s.fifoN[f] = s.fifoR[f] = 0; s.dsample[f] = 0; } return; } if (!s.apuOn) return; IO(a) = n;
  auto env = [&](GbaPsg& c) { if (m & 255) c.len = 64 - (v & 63); if (m >> 8) { c.volInit = v >> 12; c.envDir = v >> 11 & 1; c.envPer = v >> 8 & 7; c.dac = (v & 0xF800) != 0; if (!c.dac) c.on = 0; } };
  auto ctl = [&](int i) { auto& c = s.ch[i]; if (i < 3) c.freq = n & 2047; if (m >> 8) { c.lenOn = v >> 14 & 1; if (v & 0x8000) { trig(i); IO(a) &= 0x7FFF; } } };
  switch (a) { case 0x60: s.ch[0].swPer = n >> 4 & 7; s.ch[0].swNeg = n >> 3 & 1; s.ch[0].swShift = n & 7; break; case 0x62: env(s.ch[0]); s.ch[0].duty = n >> 6 & 3; break; case 0x64: ctl(0); break; case 0x68: env(s.ch[1]); s.ch[1].duty = n >> 6 & 3; break; case 0x6C: ctl(1); break;
    case 0x70: s.waveSize = n >> 5 & 1; s.waveBank = n >> 6 & 1; s.ch[2].dac = n >> 7 & 1; if (!s.ch[2].dac) s.ch[2].on = 0; break; case 0x72: if (m & 255) s.ch[2].len = 256 - (v & 255); s.ch[2].volInit = n >> 13; break; case 0x74: ctl(2); break; case 0x78: env(s.ch[3]); break; case 0x7C: s.ch[3].narrow = n >> 3 & 1; ctl(3); break; }
}

// ---------------------------------------------------------------- saves
u8 Gba::saveRead(u32 a) { a &= 0xFFFF; if (s.saveType == GS_FLASH64 || s.saveType == GS_FLASH128) { if (s.flId && a < 2) return s.saveType == GS_FLASH128 ? (a ? 0x13 : 0x62) : (a ? 0x1B : 0x32); return s.save[s.flBank * 0x10000 + a]; } if (s.saveType == GS_EEPROM) return 0xFF; return s.save[a & 0x7FFF]; }
void Gba::saveWrite(u32 a, u8 v) {
  a &= 0xFFFF; if (s.saveType == GS_EEPROM) return; if (s.saveType != GS_FLASH64 && s.saveType != GS_FLASH128) { if (s.save[a & 0x7FFF] != v) { s.save[a & 0x7FFF] = v; sramDirty = true; } return; } u8* b = &s.save[s.flBank * 0x10000];
  switch (s.flState) {      // 0 idle, 1 AA seen, 2 command next, +4 erase armed, 3 write byte, 8 bank
    case 3: b[a] = v; sramDirty = true; s.flState = 0; return; case 8: if (!a) s.flBank = v & (s.saveType == GS_FLASH128); s.flState = 0; return; case 0: case 4: if (a == 0x5555 && v == 0xAA) s.flState |= 1; else if (v == 0xF0) { s.flId = 0; s.flState = 0; } return; case 1: case 5: s.flState = a == 0x2AAA && v == 0x55 ? (s.flState & 4) | 2 : 0; return;
    case 6: if (a == 0x5555 && v == 0x10) { memset(s.save, 0xFF, saveSize); sramDirty = true; } else if (v == 0x30) { memset(b + (a & 0xF000), 0xFF, 0x1000); sramDirty = true; } s.flState = 0; return;
    case 2: s.flState = 0; if (a != 0x5555) return; if (v == 0x90) s.flId = 1; else if (v == 0xF0) s.flId = 0; else if (v == 0x80) s.flState = 4; else if (v == 0xA0) s.flState = 3; else if (v == 0xB0) s.flState = 8; return; } s.flState = 0;
}
u16 Gba::eeRead() { if (!s.eePos) return 1; s.eePos--; return s.eePos >= 64 ? 0 : s.eeBuf >> s.eePos & 1; }
void Gba::eeWrite(u16 v) {
  v &= 1; switch (s.eeState) { case 0: if (v) s.eeState = 1; s.eePos = 0; break; case 1: s.eeOut = v; s.eeState = 2; s.eeAddr = 0; s.eeLen = 0; break; case 2: s.eeAddr = s.eeAddr << 1 | v; if (++s.eeLen == s.eeBits) { s.eeState = s.eeOut ? 4 : 3; s.eeLen = 0; s.eeBuf = 0; } break;
    case 3: s.eeBuf = s.eeBuf << 1 | v; if (++s.eeLen == 64) { u32 o = (s.eeAddr & 1023) * 8; for (int i = 0; i < 8; i++) s.save[o + i] = s.eeBuf >> (56 - i * 8); sramDirty = true; s.eeState = 5; } break; case 4: { u32 o = (s.eeAddr & 1023) * 8; s.eeBuf = 0; for (int i = 0; i < 8; i++) s.eeBuf = s.eeBuf << 8 | s.save[o + i]; s.eePos = 68; s.eeState = 0; break; } default: s.eeState = 0; }
}
// ---------------------------------------------------------------- cartridge clock (three wires: clock, data, select)
u16 Gba::gpioRead(u32 o) { return o == 0xC4 ? (s.gpioDat & s.gpioDir) | (s.rtcOutN & ~s.gpioDir & 2) : o == 0xC6 ? s.gpioDir : s.gpioOn; }
void Gba::gpioWrite(u32 o, u16 v) { if (!hasRtc || o < 0xC4 || o > 0xC8) return; if (o == 0xC8) { s.gpioOn = v & 1; return; } if (o == 0xC6) { s.gpioDir = v & 15; return; } u8 old = s.gpioDat; s.gpioDat = (v & s.gpioDir) | (old & ~s.gpioDir); u8 n = s.gpioDat; if (!(n & 4)) { s.rtcState = 0; s.rtcPos = 0; s.eeLen = 0; return; } if (!(old & 4)) { s.rtcState = 1; s.rtcPos = 0; s.rtcCmd = 0; return; } if ((n & 1) && !(old & 1)) rtcClock(); }
void Gba::rtcFill() { time_t t = time(nullptr) + s.rtcOffset; tm* m = localtime(&t); auto b = [](int v) { return (u8)(v / 10 << 4 | v % 10); }; u8 f[7] = {b(m->tm_year % 100), b(m->tm_mon + 1), b(m->tm_mday), b(m->tm_wday), b(m->tm_hour), b(m->tm_min), b(m->tm_sec)}; if (m->tm_hour >= 12) f[4] |= 0x80; memset(s.rtcBuf, 0, 8); int r = s.rtcCmd >> 4 & 7; if (r == 2) memcpy(s.rtcBuf, f, 7); else if (r == 6) memcpy(s.rtcBuf, f + 4, 3); else if (r == 4) s.rtcBuf[0] = s.rtcCtl | 0x40; }
void Gba::rtcClock() {      // rtcState: 1 command, 2 sending to the game, 3 taking from it
  int bit = s.gpioDat >> 1 & 1; if (s.rtcState == 1) { s.rtcCmd |= bit << s.rtcPos; if (++s.rtcPos < 8) return; s.rtcPos = 0; u8 c = s.rtcCmd; if ((c & 15) != 6) { u8 r = 0; for (int i = 0; i < 8; i++) r |= (c >> i & 1) << (7 - i); c = s.rtcCmd = r; } if ((c & 15) != 6) { s.rtcState = 0; return; } int r = c >> 4 & 7; s.eeLen = 0; if (r == 0) { s.rtcCtl = 0x40; s.rtcState = 0; return; } if (c & 128) { rtcFill(); s.rtcState = 2; } else { memset(s.rtcBuf, 0, 8); s.rtcState = 3; } return; }
  static const u8 LEN[] = {0, 0, 7, 0, 1, 0, 3, 0}; int len = LEN[s.rtcCmd >> 4 & 7] * 8, p = s.eeLen; if (p >= len) return; if (s.rtcState == 2) s.rtcOutN = (s.rtcBuf[p >> 3] >> (p & 7) & 1) << 1; else if (s.rtcState == 3) { s.rtcBuf[p >> 3] |= bit << (p & 7); if (p == len - 1 && (s.rtcCmd >> 4 & 7) == 4) s.rtcCtl = s.rtcBuf[0]; } s.eeLen++;
}
std::unique_ptr<Core> makeGba() { return std::make_unique<Gba>(); }
