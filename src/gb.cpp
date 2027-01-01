#include "gb.h"
#include <cstring>
#include <algorithm>
#ifndef OS
#define OS 84
#endif
enum { FZ = 0x80, FN = 0x40, FH = 0x20, FC = 0x10 };
#define HL (u16)(s.h << 8 | s.l)

// ---------------------------------------------------------------- cartridge
bool GB::load(const std::vector<u8>& data, std::string& err) {
  if (data.size() < 0x150) { err = "This file is too small to be a Game Boy game."; return false; }
  if (data.size() > (8u << 20)) { err = "This file is too big to be a Game Boy game."; return false; }
  rom = data;
  size_t n = 0x8000; while (n < rom.size()) n <<= 1;
  rom.resize(n, 0xFF); romMask = n / 0x4000 - 1;
  u8 t = rom[0x147];
  hasBattery = hasRtc = false;
  switch (t) {
    case 0x00: case 0x08: mapper = MAP_NONE; break;
    case 0x09: mapper = MAP_NONE; hasBattery = true; break;
    case 0x01: case 0x02: mapper = MAP_MBC1; break;
    case 0x03: mapper = MAP_MBC1; hasBattery = true; break;
    case 0x05: mapper = MAP_MBC2; break;
    case 0x06: mapper = MAP_MBC2; hasBattery = true; break;
    case 0x0F: case 0x10: mapper = MAP_MBC3; hasBattery = hasRtc = true; break;
    case 0x11: case 0x12: mapper = MAP_MBC3; break;
    case 0x13: mapper = MAP_MBC3; hasBattery = true; break;
    case 0x19: case 0x1A: case 0x1C: case 0x1D: mapper = MAP_MBC5; break;
    case 0x1B: case 0x1E: mapper = MAP_MBC5; hasBattery = true; break;
    default: { char b[96]; snprintf(b, sizeof b, "This cartridge uses a rare chip (type %02X) that isn't supported yet.", t); err = b; return false; }
  }
  static const u32 rs[] = {0, 0x800, 0x2000, 0x8000, 0x20000, 0x10000};
  ramSize = mapper == MAP_MBC2 ? 512 : rom[0x149] < 6 ? rs[rom[0x149]] : 0;
  cgb = rom[0x143] & 0x80;
  title.clear();
  for (int i = 0x134; i < (cgb ? 0x143 : 0x144) && rom[i]; i++) if (rom[i] >= 32 && rom[i] < 127) title += (char)rom[i];
  memset(&s, 0, sizeof s);
  memset(s.cram, 0xFF, sizeof s.cram);
  reset(); buildColours();
  return true;
}
void GB::reset() {
  std::vector<u8> keep(s.cram, s.cram + sizeof s.cram); u8 rtc[5]; memcpy(rtc, s.rtc, 5);
  memset(&s, 0, sizeof s);
  memcpy(s.cram, keep.data(), keep.size()); memcpy(s.rtc, rtc, 5);
  if (cgb) { s.a = 0x11; s.f = 0x80; s.d = 0xFF; s.e = 0x56; s.l = 0x0D; s.div = 0x1EA0; }
  else { s.a = 1; s.f = 0xB0; s.c = 0x13; s.e = 0xD8; s.h = 1; s.l = 0x4D; s.div = 0xABC8; }
  s.sp = 0xFFFE; s.pc = 0x100; s.romBank = 1; s.iflag = 1; s.tac = 0;
  s.lcdc = 0x91; s.bgp = 0xFC; s.obp0 = s.obp1 = 0xFF; s.dmaReg = cgb ? 0 : 0xFF; s.svbk = 1; s.joySel = 0x30;
  s.stat = 0; s.mode = 1; s.ly = 153; s.dot = 396; s.drawX = 0;
  memset(s.bgpal, 0xFF, 64); memset(s.obpal, 0xFF, 64);
  s.hdmaLen = 0x7F; s.apuOn = 1; s.nr50 = 0x77; s.nr51 = 0xF3;
  static const u8 regs[] = {0x80, 0xBF, 0xF3, 0xFF, 0xBF, 0xFF, 0x3F, 0x00, 0xFF, 0xBF, 0x7F, 0xFF, 0x9F, 0xFF, 0xBF, 0xFF, 0xFF, 0x00, 0x00, 0xBF};
  memcpy(s.apuReg, regs, sizeof regs);
  s.ch[0].on = s.ch[0].dac = 1; s.ch[0].duty = 2; s.ch[0].volInit = 15; s.ch[0].envPer = 3; s.ch[0].timer = 4; s.ch[0].freq = 0x7C1;
  s.ch[3].lfsr = 0x7FFF; s.ch[0].len = s.ch[1].len = s.ch[3].len = 64; s.ch[2].len = 256;
  if (cgb) for (int i = 0; i < 16; i++) s.wave[i] = i & 1 ? 0xFF : 0;
  audio.clear(); serial.clear(); hitLdBB = false;
  std::fill(front, front + 160 * 144, cgb ? 0xFFFFFFFF : dmgPal[0]); std::copy(front, front + 160 * 144, back);
}
void GB::saveState(u8* p) const { memcpy(p, &s, stateSize()); }
void GB::loadState(const u8* p) {
  memcpy(&s, p, stateSize());
  // keep anything used as an index in range even if a file is damaged
  if (s.sprCount > 10) s.sprCount = 0; for (u8& x : s.spr) x %= 40;
  if (s.ly > 153) s.ly = 0; if (s.drawX < 0 || s.drawX > 160) s.drawX = 160;
  if (s.dmaPos >= 160) s.dmaPos = 159; s.fsStep &= 7; s.dot = std::max(0, std::min(456, s.dot)); s.mode3Len = std::max(0, std::min(400, s.mode3Len)); s.vbk &= 1; s.svbk &= 7; s.mode &= 3;
  for (auto& c : s.ch) { c.pos &= 31; c.duty &= 3; c.sweepShift &= 7; c.freq &= 2047; if (c.timer < 0 || c.timer > 1 << 22) c.timer = 4; }
  for (int i = 0; i < 2; i++) s.ch[i].pos &= 7;
  s.ch[2].vol &= 3;
}
void GB::rtcAdvance(u64 sec) {
  if (!hasRtc || (s.rtc[4] & 0x40)) return;
  u64 days = s.rtc[3] | (s.rtc[4] & 1) << 8, t = (u64)s.rtc[0] + s.rtc[1] * 60 + s.rtc[2] * 3600 + days * 86400 + sec;
  s.rtc[0] = t % 60; s.rtc[1] = t / 60 % 60; s.rtc[2] = t / 3600 % 24; days = t / 86400;
  if (days > 511) s.rtc[4] |= 0x80;
  s.rtc[3] = days; s.rtc[4] = (s.rtc[4] & 0xC0) | (days >> 8 & 1);
}
u8* GB::cramPtr(u16 a) {
  if (!ramSize || (mapper != MAP_NONE && !s.ramEn)) return nullptr;
  u32 bank = mapper == MAP_MBC1 ? (s.mbcMode ? s.ramBank & 3 : 0) : mapper == MAP_NONE || mapper == MAP_MBC2 ? 0 : s.ramBank;
  return &s.cram[(bank * 0x2000 + (a & 0x1FFF)) & (ramSize - 1)];
}
void GB::cartWrite(u16 a, u8 v) {
  switch (mapper) {
    case MAP_NONE: break;
    case MAP_MBC1:
      if (a < 0x2000) s.ramEn = (v & 15) == 10;
      else if (a < 0x4000) { v &= 31; s.romBank = (s.romBank & 0x60) | (v ? v : 1); }
      else if (a < 0x6000) { s.ramBank = v & 3; s.romBank = (s.romBank & 31) | (v & 3) << 5; }
      else s.mbcMode = v & 1;
      break;
    case MAP_MBC2:
      if (a < 0x4000) { if (a & 0x100) { v &= 15; s.romBank = v ? v : 1; } else s.ramEn = (v & 15) == 10; }
      break;
    case MAP_MBC3:
      if (a < 0x2000) s.ramEn = (v & 15) == 10;
      else if (a < 0x4000) s.romBank = v ? v : 1;
      else if (a < 0x6000) s.ramBank = v & 15;
      else { if (s.rtcLatchPrev == 0 && v == 1) memcpy(s.rtcLatched, s.rtc, 5); s.rtcLatchPrev = v; }
      break;
    case MAP_MBC5:
      if (a < 0x2000) s.ramEn = v == 10;
      else if (a < 0x3000) s.romBank = (s.romBank & 0x100) | v;
      else if (a < 0x4000) s.romBank = (s.romBank & 0xFF) | (v & 1) << 8;
      else if (a < 0x6000) s.ramBank = v & 15;
      break;
  }
}

// ---------------------------------------------------------------- memory bus
u8 GB::read(u16 a) {
  if (a < 0x8000) {
    u32 bank = a < 0x4000 ? (mapper == MAP_MBC1 && s.mbcMode ? s.romBank & 0x60 : 0) : s.romBank;
    u8 v = rom[(bank & romMask) * 0x4000 + (a & 0x3FFF)];
    for (auto& p : patches) if (p.addr == a && (p.cmp < 0 || p.cmp == v)) return p.val;
    return v;
  }
  if (a < 0xA000) return s.mode == 3 && (s.lcdc & 0x80) ? 0xFF : s.vram[s.vbk * 0x2000 + (a & 0x1FFF)];
  if (a < 0xC000) {
    if (mapper == MAP_MBC3 && s.ramBank >= 8) return s.ramEn && hasRtc && s.ramBank <= 12 ? s.rtcLatched[s.ramBank - 8] : 0xFF;
    u8* p = cramPtr(a); return p ? (mapper == MAP_MBC2 ? *p | 0xF0 : *p) : 0xFF;
  }
  if (a < 0xFE00) { a &= 0x1FFF; return a < 0x1000 ? s.wram[a] : s.wram[(cgb ? (s.svbk ? s.svbk : 1) : 1) * 0x1000 + (a & 0xFFF)]; }
  if (a < 0xFEA0) return s.dmaOn || (s.mode >= 2 && (s.lcdc & 0x80)) ? 0xFF : s.oam[a - 0xFE00];
  if (a < 0xFF00) return cgb ? 0xFF : 0;
  if (a < 0xFF80) return ioRead(a & 0xFF);
  return a == 0xFFFF ? s.ie : s.hram[a - 0xFF80];
}
u8 GB::peek(u16 a) { return read(a); }
void GB::write(u16 a, u8 v) {
  if (a < 0x8000) return cartWrite(a, v);
  if (a < 0xA000) { if (s.mode != 3 || !(s.lcdc & 0x80)) s.vram[s.vbk * 0x2000 + (a & 0x1FFF)] = v; return; }
  if (a < 0xC000) {
    if (mapper == MAP_MBC3 && s.ramBank >= 8) {
      if (s.ramEn && hasRtc && s.ramBank <= 12) { static const u8 m[] = {63, 63, 31, 255, 0xC1}; s.rtc[s.ramBank - 8] = v & m[s.ramBank - 8]; if (s.ramBank == 8) s.rtcSub = 0; sramDirty = true; }
      return;
    }
    u8* p = cramPtr(a); if (p) { if (*p != v) sramDirty = true; *p = v; } return;
  }
  if (a < 0xFE00) { a &= 0x1FFF; (a < 0x1000 ? s.wram[a] : s.wram[(cgb ? (s.svbk ? s.svbk : 1) : 1) * 0x1000 + (a & 0xFFF)]) = v; return; }
  if (a < 0xFEA0) { if (!s.dmaOn && (s.mode < 2 || !(s.lcdc & 0x80))) s.oam[a - 0xFE00] = v; return; }
  if (a < 0xFF00) return;
  if (a < 0xFF80) return ioWrite(a & 0xFF, v);
  if (a == 0xFFFF) s.ie = v; else s.hram[a - 0xFF80] = v;
}
void GB::setKeys(u8 m) {
  if ((m & 3) == 3) m &= ~3; if ((m & 12) == 12) m &= ~12;   // a real pad can't press opposite directions
  u8 before = ioRead(0) & 15; s.keys = m; u8 now = ioRead(0) & 15;
  if (before & ~now) s.iflag |= 16;
}
u8 GB::ioRead(u8 r) {
  switch (r) {
    case 0x00: { u8 v = 15; if (!(s.joySel & 0x10)) v &= ~(s.keys & 15); if (!(s.joySel & 0x20)) v &= ~(s.keys >> 4); return 0xC0 | s.joySel | (v & 15); }
    case 0x01: return s.sb;
    case 0x02: return s.sc | (cgb ? 0x7C : 0x7E);
    case 0x04: return s.div >> 8;
    case 0x05: return s.tima; case 0x06: return s.tma; case 0x07: return s.tac | 0xF8;
    case 0x0F: return s.iflag | 0xE0;
    case 0x40: return s.lcdc;
    case 0x41: return 0x80 | s.stat | (s.lyRead == s.lyc ? 4 : 0) | (s.lcdc & 0x80 ? s.mode : 0);
    case 0x42: return s.scy; case 0x43: return s.scx; case 0x44: return s.lyRead; case 0x45: return s.lyc; case 0x46: return s.dmaReg;
    case 0x47: return s.bgp; case 0x48: return s.obp0; case 0x49: return s.obp1; case 0x4A: return s.wy; case 0x4B: return s.wx;
  }
  if (r >= 0x10 && r < 0x40) return apuRead(r);
  if (cgb) switch (r) {
    case 0x4D: return s.dbl << 7 | s.key1 | 0x7E;
    case 0x4F: return s.vbk | 0xFE;
    case 0x55: return s.hdmaOn ? s.hdmaLen : 0x80 | s.hdmaLen;
    case 0x56: return s.rp | 0x3E;
    case 0x68: return s.bcps | 0x40; case 0x69: return s.mode == 3 ? 0xFF : s.bgpal[s.bcps & 63];
    case 0x6A: return s.ocps | 0x40; case 0x6B: return s.mode == 3 ? 0xFF : s.obpal[s.ocps & 63];
    case 0x6C: return s.opri | 0xFE; case 0x70: return s.svbk | 0xF8;
    case 0x76: { int q[2] = {}; for (int i = 0; i < 2; i++) q[i] = s.ch[i].sample; return q[0] | q[1] << 4; }
    case 0x77: return s.ch[2].sample | s.ch[3].sample << 4;
  }
  return 0xFF;
}
void GB::ioWrite(u8 r, u8 v) {
  if (r >= 0x40 && r <= 0x4B && s.mode == 3 && (s.lcdc & 0x80)) drawTo(s.dot - 80 - 10);   // mid-line effects
  switch (r) {
    case 0x00: { u8 b = ioRead(0) & 15; s.joySel = v & 0x30; if (b & ~(ioRead(0) & 15)) s.iflag |= 16; return; }
    case 0x01: s.sb = v; return;
    case 0x02: s.sc = v & (cgb ? 0x83 : 0x81); if ((v & 0x81) == 0x81) { s.serialCnt = (cgb && (v & 2)) ? 128 : 4096; serial += (char)s.sb; } return;
    case 0x04: divWrite(0); return;
    case 0x05: if (s.timaReload != 2) { s.tima = v; s.timaReload = 0; } return;
    case 0x06: s.tma = v; if (s.timaReload == 2) s.tima = v; return;
    case 0x07: {
      static const int b[] = {9, 3, 5, 7}; bool o = (s.tac & 4) && (s.div >> b[s.tac & 3] & 1); s.tac = v & 7; bool n = (s.tac & 4) && (s.div >> b[s.tac & 3] & 1);
      if (o && !n && ++s.tima == 0) s.timaReload = 1; return; }
    case 0x0F: s.iflag = v & 31; return;
    case 0x40: {
      u8 o = s.lcdc; s.lcdc = v;
      if ((o & 0x80) && !(v & 0x80)) lcdOff();
      else if (!(o & 0x80) && (v & 0x80)) { s.ly = s.lyRead = 0; s.dot = 4; s.mode = 0; s.winLine = s.winTrig = 0; s.mode3Len = 172; s.drawX = 0; s.sprCount = 0; s.frameSkip = 1; updStat(); }
      return; }
    case 0x41: if (!cgb && (s.lcdc & 0x80)) { u8 k = s.stat; s.stat = 0x78; updStat(); s.stat = k; } s.stat = v & 0x78; updStat(); return;
    case 0x42: s.scy = v; return; case 0x43: s.scx = v; return;
    case 0x45: s.lyc = v; updStat(); return;
    case 0x46: s.dmaReg = v; s.dmaSrc = v << 8; s.dmaDelay = 2; return;
    case 0x47: s.bgp = v; return; case 0x48: s.obp0 = v; return; case 0x49: s.obp1 = v; return;
    case 0x4A: s.wy = v; return; case 0x4B: s.wx = v; return;
  }
  if (r >= 0x10 && r < 0x40) return apuWrite(r, v);
  if (cgb) switch (r) {
    case 0x4D: s.key1 = v & 1; return;
    case 0x4F: s.vbk = v & 1; return;
    case 0x51: s.hdmaSrc = (s.hdmaSrc & 0xF0) | v << 8; return;
    case 0x52: s.hdmaSrc = (s.hdmaSrc & 0xFF00) | (v & 0xF0); return;
    case 0x53: s.hdmaDst = (s.hdmaDst & 0xF0) | (v & 31) << 8; return;
    case 0x54: s.hdmaDst = (s.hdmaDst & 0x1F00) | (v & 0xF0); return;
    case 0x55:
      if (s.hdmaOn && !(v & 0x80)) { s.hdmaOn = 0; s.hdmaLen = v & 127; return; }
      s.hdmaLen = v & 127;
      if (v & 0x80) { s.hdmaOn = 1; if (!(s.lcdc & 0x80) || s.mode == 0) hdmaBlock(); }
      else { s.hdmaOn = 1; while (s.hdmaOn) hdmaBlock(); }
      return;
    case 0x56: s.rp = v & 0xC1; return;
    case 0x68: s.bcps = v & 0xBF; return;
    case 0x69: if (s.mode != 3 || !(s.lcdc & 0x80)) s.bgpal[s.bcps & 63] = v; if (s.bcps & 0x80) s.bcps = 0x80 | ((s.bcps + 1) & 63); return;
    case 0x6A: s.ocps = v & 0xBF; return;
    case 0x6B: if (s.mode != 3 || !(s.lcdc & 0x80)) s.obpal[s.ocps & 63] = v; if (s.ocps & 0x80) s.ocps = 0x80 | ((s.ocps + 1) & 63); return;
    case 0x6C: s.opri = v & 1; return;
    case 0x70: s.svbk = v & 7; return;
  }
}
void GB::hdmaBlock() {
  for (int i = 0; i < 16; i++) {
    u16 a = s.hdmaSrc++; u8 v = (a >= 0x8000 && a < 0xA000) || a >= 0xE000 ? 0xFF : read(a);
    s.vram[s.vbk * 0x2000 + (s.hdmaDst++ & 0x1FFF)] = v;
  }
  if (s.hdmaLen-- == 0) { s.hdmaOn = 0; s.hdmaLen = 0x7F; }
  for (int i = s.dbl ? 16 : 8; i--;) tick();
}

// ---------------------------------------------------------------- time
void GB::divWrite(u16 v) {
  static const int b[] = {9, 3, 5, 7}; u16 fall = s.div & ~v;
  if ((s.tac & 4) && (fall >> b[s.tac & 3] & 1) && ++s.tima == 0) s.timaReload = 1;
  if (fall >> (s.dbl ? 13 : 12) & 1) apuSeq();
  s.div = v;
}
void GB::timerTick() {
  if (s.timaReload == 2) s.timaReload = 0;
  if (s.timaReload == 1) { s.timaReload = 2; s.tima = s.tma; s.iflag |= 4; }
  divWrite(s.div + 4);
}
void GB::tick() {     // one machine cycle
  s.cycles += 4;
  timerTick();
  if (s.serialCnt > 0 && (s.serialCnt -= 4) <= 0) { s.sb = 0xFF; s.sc &= 0x7F; s.iflag |= 8; }
  if (s.dmaOn) {
    u16 a = s.dmaSrc + s.dmaPos; if (a >= 0xFE00) a -= 0x2000;
    s.oam[s.dmaPos] = a >= 0x8000 && a < 0xA000 ? s.vram[s.vbk * 0x2000 + (a & 0x1FFF)] : read(a);
    if (++s.dmaPos >= 160) s.dmaOn = 0;
  }
  if (s.dmaDelay && --s.dmaDelay == 0) { s.dmaOn = 1; s.dmaPos = 0; }
  int n = s.dbl ? 2 : 4;
  if (hasRtc && !(s.rtc[4] & 0x40) && (s.rtcSub += n) >= 4194304) {
    s.rtcSub -= 4194304;
    if (++s.rtc[0] == 60) { s.rtc[0] = 0; if (++s.rtc[1] == 60) { s.rtc[1] = 0; if (++s.rtc[2] == 24) { s.rtc[2] = 0; if (++s.rtc[3] == 0) { if (s.rtc[4] & 1) s.rtc[4] = (s.rtc[4] & 0x40) | 0x80; else s.rtc[4] |= 1; } } else s.rtc[2] &= 31; } else s.rtc[1] &= 63; } else s.rtc[0] &= 63;
  }
  s.frameDots += n; ppuTick(n); apuTick(n);
}
void GB::runFrame() {
  frameDrawn = false; hitLdBB = false; int guard = 0;
  while (s.frameDots < 70224) { if (s.locked) tick(); else step(); if (++guard > 400000) break; }
  s.frameDots = s.frameDots >= 70224 ? s.frameDots - 70224 : 0;
  if (!(s.lcdc & 0x80) && !frameDrawn) std::fill(front, front + 160 * 144, cgb ? lut[0x7FFF] : dmgPal[0]);
}

// ---------------------------------------------------------------- picture
void GB::buildColours() {
  for (int i = 0; i < 32768; i++) {
    int r = i & 31, g = i >> 5 & 31, b = i >> 10 & 31, R, G, B;
    if (colourCorrect) {      // the real screen mixes channels and is softer than a modern one
      R = std::min(960, r * 26 + g * 4 + b * 2) >> 2; G = std::min(960, g * 24 + b * 8) >> 2; B = std::min(960, r * 6 + g * 4 + b * 22) >> 2;
      R = R * 255 / 240; G = G * 255 / 240; B = B * 255 / 240;
    } else { R = r << 3 | r >> 2; G = g << 3 | g >> 2; B = b << 3 | b >> 2; }
    lut[i] = 0xFF000000u | R << 16 | G << 8 | B;
  }
}
void GB::updStat() {
  bool l = false;
  if (s.lcdc & 0x80) l = ((s.stat & 0x40) && s.lyRead == s.lyc) || ((s.stat & 8) && (s.mode == 0 || s.hbEarly)) || ((s.stat & 0x20) && s.mode == 2) || ((s.stat & 0x10) && s.mode == 1);
  if (l && !s.statLine) s.iflag |= 2;
  s.statLine = l;
}
void GB::lcdOff() { s.hbEarly = 0; s.ly = s.lyRead = 0; s.dot = 0; s.mode = 0; s.winLine = 0; updStat(); }
void GB::scanOam() {
  s.sprCount = 0; int hgt = s.lcdc & 4 ? 16 : 8;
  for (int i = 0; i < 40 && s.sprCount < 10; i++) { int y = s.oam[i * 4] - 16; if (s.ly >= y && s.ly < y + hgt) s.spr[s.sprCount++] = i; }
  if (!cgb) std::stable_sort(s.spr, s.spr + s.sprCount, [&](u8 p, u8 q) { return s.oam[p * 4 + 1] < s.oam[q * 4 + 1]; });
}
void GB::ppuTick(int n) {
  if (!(s.lcdc & 0x80)) return;
  s.dot += n;
  if (s.dot >= 456) {
    s.dot -= 456;
    if (++s.ly > 153) { s.ly = 0; s.winLine = 0; s.winTrig = 0; s.frameSkip = 0; }
    s.lyRead = s.ly;
    if (s.ly < 144) { s.mode = 2; }
    else if (s.ly == 144) {
      if (!cgb && (s.stat & 0x20) && !s.statLine) s.iflag |= 2;   // line 144 also pulses the OAM interrupt
      s.mode = 1; s.iflag |= 1;
      if (!s.frameSkip) std::copy(back, back + 160 * 144, front); else std::fill(front, front + 160 * 144, cgb ? lut[0x7FFF] : dmgPal[0]);
      frameDrawn = true;
    }
    updStat(); return;
  }
  if (s.ly == 153 && s.lyRead && s.dot >= 4) { s.lyRead = 0; updStat(); }
  if (s.ly >= 144) return;
  if (s.dot >= OS && s.dot < OS + n && s.mode != 3) {
    if (s.wy == s.ly) s.winTrig = 1;
    scanOam(); s.drawX = 0; s.winUsed = 0;
    int len = 172 + (s.scx & 7);
    if ((s.lcdc & 2) && s.sprCount) {      // sprites make the drawing phase longer, depending on how they line up with tiles
      u8 xs[10]; int k = s.sprCount, pen = 0; u32 seen[2] = {}; for (int i = 0; i < k; i++) xs[i] = s.oam[s.spr[i] * 4 + 1];
      std::sort(xs, xs + k);
      for (int i = 0; i < k; i++) { if (xs[i] >= 168) continue; int q = xs[i] + (s.scx & 7), tl = q >> 3; pen += 6; if (!(seen[tl >> 5 & 1] >> (tl & 31) & 1)) { seen[tl >> 5 & 1] |= 1u << (tl & 31); pen += std::max(0, 5 - (q & 7)); } }
      len += pen & ~3;
    }
    if ((s.lcdc & 0x20) && s.winTrig && s.wx < 167) len += 6;
    s.mode3Len = std::min(len, 289); s.mode = 3; updStat();
  } else if (s.mode == 3 && s.dot >= OS + s.mode3Len) {
    s.hbEarly = 0;
    drawTo(160); if (s.winUsed) s.winLine++;
    s.mode = 0; updStat();
    if (s.hdmaOn && !s.halted) s.hdmaHalt = 1;
  } else if (s.mode == 3 && !s.hbEarly && s.dot >= OS + s.mode3Len - 4) { s.hbEarly = 1; updStat(); }   // the interrupt leads the visible mode change
}
void GB::drawTo(int xe) {
  if (xe > 160) xe = 160; int x = s.drawX; if (x >= xe) return;
  s.drawX = xe;
  u32* out = back + s.ly * 160; int x0 = x;
  bool win = (s.lcdc & 0x20) && s.winTrig && s.wx < 167 && (cgb || (s.lcdc & 1));
  bool bgOn = cgb || (s.lcdc & 1);
  while (x < xe) {
    bool w = win && x + 7 >= s.wx; int px, py, map;
    if (w) { px = x + 7 - s.wx; py = s.winLine; map = s.lcdc & 0x40 ? 0x1C00 : 0x1800; s.winUsed = 1; }
    else { px = (x + s.scx) & 255; py = (s.ly + s.scy) & 255; map = s.lcdc & 8 ? 0x1C00 : 0x1800; }
    int m = map + (py >> 3) * 32 + (px >> 3); u8 t = s.vram[m], at = cgb ? s.vram[0x2000 + m] : 0;
    int row = at & 0x40 ? 7 - (py & 7) : py & 7;
    int ad = (s.lcdc & 0x10 ? t * 16 : 0x1000 + (int8_t)t * 16) + row * 2 + (at & 8 ? 0x2000 : 0);
    u8 lo = s.vram[ad], hi = s.vram[ad + 1];
    int end = std::min(xe, x + 8 - (px & 7)); if (win && !w) end = std::min(end, std::max(x + 1, s.wx - 7));
    for (int b = px & 7; x < end; x++, b++) {
      int k = at & 0x20 ? b : 7 - b, ci = bgOn ? (lo >> k & 1) | (hi >> k & 1) << 1 : 0;
      lineIdx[x] = ci; linePri[x] = at & 0x80;
      if (cgb) { int p = (at & 7) * 8 + ci * 2; out[x] = lut[(s.bgpal[p] | s.bgpal[p + 1] << 8) & 0x7FFF]; }
      else out[x] = bgOn ? dmgPal[s.bgp >> ci * 2 & 3] : dmgPal[0];
    }
  }
  if (!(s.lcdc & 2)) return;
  int hgt = s.lcdc & 4 ? 16 : 8;
  for (int i = s.sprCount - 1; i >= 0; i--) {
    const u8* o = &s.oam[s.spr[i] * 4]; int sx = o[1] - 8, row = s.ly - (o[0] - 16); u8 at = o[3];
    if (sx >= xe || sx + 8 <= x0 || row < 0 || row >= hgt) continue;
    if (at & 0x40) row = hgt - 1 - row;
    int ad = (hgt == 16 ? o[2] & 0xFE : o[2]) * 16 + row * 2 + (cgb && (at & 8) ? 0x2000 : 0); u8 lo = s.vram[ad], hi = s.vram[ad + 1];
    for (int b = 0; b < 8; b++) {
      int X = sx + b; if (X < x0 || X >= xe) continue;
      int k = at & 0x20 ? b : 7 - b, ci = (lo >> k & 1) | (hi >> k & 1) << 1; if (!ci) continue;
      // a lower-priority sprite may already be here; drawing back to front lets the winner overwrite it
      bool behind = lineIdx[X] && (cgb ? (s.lcdc & 1) && ((at & 0x80) || linePri[X]) : (at & 0x80));
      if (behind) { // the winning sprite still hides those under it
        if (cgb) { }
        int c = lineIdx[X]; (void)c;
        // restore the background colour
        bool w = win && X + 7 >= s.wx; int px = w ? X + 7 - s.wx : (X + s.scx) & 255, py = w ? s.winLine : (s.ly + s.scy) & 255;
        int m = ((w ? s.lcdc & 0x40 : s.lcdc & 8) ? 0x1C00 : 0x1800) + (py >> 3) * 32 + (px >> 3);
        if (cgb) { int p = (s.vram[0x2000 + m] & 7) * 8 + c * 2; out[X] = lut[(s.bgpal[p] | s.bgpal[p + 1] << 8) & 0x7FFF]; }
        else out[X] = dmgPal[s.bgp >> c * 2 & 3];
        continue;
      }
      if (cgb) { int p = (at & 7) * 8 + ci * 2; out[X] = lut[(s.obpal[p] | s.obpal[p + 1] << 8) & 0x7FFF]; }
      else out[X] = at & 0x10 ? dmgPal[8 + (s.obp1 >> ci * 2 & 3)] : dmgPal[4 + (s.obp0 >> ci * 2 & 3)];
    }
  }
}

// ---------------------------------------------------------------- sound
static const u8 DUTY[4] = {0x01, 0x81, 0x87, 0x7E};
static inline int noisePeriod(u8 r) { int d = r & 7; return (d ? d * 16 : 8) << (r >> 4); }
void GB::apuTick(int n) {
  if (s.apuOn) {
    for (int i = 0; i < 2; i++) {
      Channel& c = s.ch[i]; if (!c.on) { c.sample = 0; continue; }
      c.timer -= n; while (c.timer <= 0) { c.timer += (2048 - c.freq) * 4; c.pos = (c.pos + 1) & 7; }
      c.sample = DUTY[c.duty] >> c.pos & 1 ? c.vol : 0;
    }
    Channel& w = s.ch[2];
    if (w.on) {
      w.timer -= n; while (w.timer <= 0) { w.timer += (2048 - w.freq) * 2; w.pos = (w.pos + 1) & 31; }
      u8 v = s.wave[w.pos >> 1]; v = w.pos & 1 ? v & 15 : v >> 4; w.sample = w.vol ? v >> (w.vol - 1) : 0;
    } else w.sample = 0;
    Channel& q = s.ch[3];
    if (q.on) {
      q.timer -= n; int per = noisePeriod(s.apuReg[0x12]);
      while (q.timer <= 0) { q.timer += per; u16 x = (q.lfsr ^ q.lfsr >> 1) & 1; q.lfsr = q.lfsr >> 1 | x << 14; if (q.narrow) q.lfsr = (q.lfsr & ~0x40) | x << 6; }
      q.sample = q.lfsr & 1 ? 0 : q.vol;
    } else q.sample = 0;
  }
  if (muted) return;
  int L = 0, R = 0;
  if (s.apuOn) for (int i = 0; i < 4; i++) if (s.ch[i].dac) { int v = s.ch[i].sample * 2 - 15; if (!s.ch[i].on) v = -15; if (s.nr51 >> (4 + i) & 1) L += v; if (s.nr51 >> i & 1) R += v; }
  accL += L * ((s.nr50 >> 4 & 7) + 1) * n; accR += R * ((s.nr50 & 7) + 1) * n; accN += n; sphase += n;
  if (sphase >= spp) {
    sphase -= spp; double l = accL / accN, r = accR / accN; accL = accR = accN = 0;
    hpL += (l - hpL) * 0.003; hpR += (r - hpR) * 0.003; l -= hpL; r -= hpR;      // removes the constant offset, as the real circuit does
    audio.push_back((s16)std::max(-32000.0, std::min(32000.0, l * 42))); audio.push_back((s16)std::max(-32000.0, std::min(32000.0, r * 42)));
  }
}
void GB::clockLen(int i) { Channel& c = s.ch[i]; if (c.lenOn && c.len && --c.len == 0) c.on = 0; }
int GB::sweepCalc() { Channel& c = s.ch[0]; int d = c.shadow >> c.sweepShift; if (c.sweepNeg) { c.sweepUsedNeg = 1; d = -d; } int f = c.shadow + d; if (f > 2047) c.on = 0; return f; }
void GB::apuSeq() {
  if (!s.apuOn) return;
  if (!(s.fsStep & 1)) for (int i = 0; i < 4; i++) clockLen(i);
  if (s.fsStep == 2 || s.fsStep == 6) {
    Channel& c = s.ch[0];
    if (c.sweepCnt && --c.sweepCnt == 0) {
      c.sweepCnt = c.sweepPer ? c.sweepPer : 8;
      if (c.sweepOn && c.sweepPer) { int f = sweepCalc(); if (f <= 2047 && c.sweepShift) { c.freq = c.shadow = f; s.apuReg[3] = f; s.apuReg[4] = (s.apuReg[4] & 0xF8) | f >> 8; sweepCalc(); } }
    }
  }
  if (s.fsStep == 7) for (int i : {0, 1, 3}) {
    Channel& c = s.ch[i]; if (!c.envPer || !c.envCnt) continue;
    if (--c.envCnt == 0) { c.envCnt = c.envPer; if (c.envDir && c.vol < 15) c.vol++; else if (!c.envDir && c.vol) c.vol--; }
  }
  s.fsStep = (s.fsStep + 1) & 7;
}
void GB::trigger(int i) {
  Channel& c = s.ch[i]; c.on = c.dac;
  if (!c.len) { c.len = i == 2 ? 256 : 64; if (c.lenOn && (s.fsStep & 1)) c.len--; }
  if (i == 2) { c.pos = 0; c.timer = (2048 - c.freq) * 2 + 6; return; }
  c.vol = c.volInit; c.envCnt = c.envPer;
  if (i == 3) { c.lfsr = 0x7FFF; c.timer = noisePeriod(s.apuReg[0x12]); return; }
  c.timer = (2048 - c.freq) * 4;
  if (i == 0) { c.shadow = c.freq; c.sweepCnt = c.sweepPer ? c.sweepPer : 8; c.sweepOn = c.sweepPer || c.sweepShift; c.sweepUsedNeg = 0; if (c.sweepShift) sweepCalc(); }
}
u8 GB::apuRead(u8 r) {
  static const u8 M[] = {0x80, 0x3F, 0x00, 0xFF, 0xBF, 0xFF, 0x3F, 0x00, 0xFF, 0xBF, 0x7F, 0xFF, 0x9F, 0xFF, 0xBF, 0xFF, 0xFF, 0x00, 0x00, 0xBF, 0x00, 0x00, 0x70};
  if (r == 0x26) { u8 v = 0x70 | s.apuOn << 7; for (int i = 0; i < 4; i++) v |= s.ch[i].on << i; return v; }
  if (r == 0x24) return s.nr50; if (r == 0x25) return s.nr51;
  if (r < 0x24) return s.apuReg[r - 0x10] | M[r - 0x10];
  if (r >= 0x30) return s.ch[2].on ? (cgb ? s.wave[s.ch[2].pos >> 1] : 0xFF) : s.wave[r & 15];
  return 0xFF;
}
void GB::apuWrite(u8 r, u8 v) {
  if (r >= 0x30) { if (!s.ch[2].on) s.wave[r & 15] = v; else if (cgb) s.wave[s.ch[2].pos >> 1] = v; return; }
  if (r == 0x26) {
    bool on = v & 0x80;
    if (s.apuOn && !on) {
      u16 len[4]; for (int i = 0; i < 4; i++) len[i] = s.ch[i].len;
      memset(s.ch, 0, sizeof s.ch); memset(s.apuReg, 0, sizeof s.apuReg); s.nr50 = s.nr51 = 0;
      if (!cgb) for (int i = 0; i < 4; i++) s.ch[i].len = len[i];
      s.ch[3].lfsr = 0x7FFF;
    } else if (!s.apuOn && on) s.fsStep = 0;
    s.apuOn = on; return;
  }
  if (!s.apuOn) { if (cgb) return; if (r == 0x11) s.ch[0].len = 64 - (v & 63); if (r == 0x16) s.ch[1].len = 64 - (v & 63); if (r == 0x1B) s.ch[2].len = 256 - v; if (r == 0x20) s.ch[3].len = 64 - (v & 63); return; }
  if (r == 0x24) { s.nr50 = v; return; } if (r == 0x25) { s.nr51 = v; return; }
  if (r > 0x25) return;
  s.apuReg[r - 0x10] = v; int i = (r - 0x10) / 5, k = (r - 0x10) % 5; if (i > 3) return; Channel& c = s.ch[i];
  switch (k) {
    case 0:
      if (i == 0) { c.sweepPer = v >> 4 & 7; bool n = v & 8; if (c.sweepUsedNeg && !n) c.on = 0; c.sweepNeg = n; c.sweepShift = v & 7; }
      else if (i == 2) { c.dac = v >> 7; if (!c.dac) c.on = 0; }
      break;
    case 1: if (i == 2) c.len = 256 - v; else { c.len = 64 - (v & 63); c.duty = v >> 6; } break;
    case 2:
      if (i == 2) { c.vol = v >> 5 & 3; break; }
      c.volInit = v >> 4; c.envDir = v >> 3 & 1; c.envPer = v & 7; c.dac = (v & 0xF8) != 0; if (!c.dac) c.on = 0; break;
    case 3: if (i == 3) c.narrow = v >> 3 & 1; else c.freq = (c.freq & 0x700) | v; break;
    case 4: {
      if (i != 3) c.freq = (c.freq & 0xFF) | (v & 7) << 8;
      bool was = c.lenOn; c.lenOn = v >> 6 & 1;
      if (!was && c.lenOn && (s.fsStep & 1) && c.len && --c.len == 0 && !(v & 0x80)) c.on = 0;
      if (v & 0x80) trigger(i); }
  }
}

// ---------------------------------------------------------------- processor
void GB::push(u16 v) { tick(); wr(--s.sp, v >> 8); wr(--s.sp, v); }
u16 GB::pop() { u8 l = rd(s.sp++); return l | rd(s.sp++) << 8; }
u8 GB::getR(int i) { switch (i) { case 0: return s.b; case 1: return s.c; case 2: return s.d; case 3: return s.e; case 4: return s.h; case 5: return s.l; case 6: return rd(HL); default: return s.a; } }
void GB::setR(int i, u8 v) { switch (i) { case 0: s.b = v; break; case 1: s.c = v; break; case 2: s.d = v; break; case 3: s.e = v; break; case 4: s.h = v; break; case 5: s.l = v; break; case 6: wr(HL, v); break; default: s.a = v; } }
bool GB::cond(int i) { switch (i & 3) { case 0: return !(s.f & FZ); case 1: return s.f & FZ; case 2: return !(s.f & FC); default: return s.f & FC; } }
void GB::alu(int op, u8 v) {
  int c = s.f >> 4 & 1, r;
  switch (op) {
    case 0: c = 0; [[fallthrough]];
    case 1: r = s.a + v + c; s.f = (r & 255 ? 0 : FZ) | ((s.a & 15) + (v & 15) + c > 15 ? FH : 0) | (r > 255 ? FC : 0); s.a = r; break;
    case 2: case 7: c = 0; [[fallthrough]];
    case 3: r = s.a - v - c; s.f = FN | (r & 255 ? 0 : FZ) | ((s.a & 15) - (v & 15) - c < 0 ? FH : 0) | (r < 0 ? FC : 0); if (op != 7) s.a = r; break;
    case 4: s.a &= v; s.f = (s.a ? 0 : FZ) | FH; break;
    case 5: s.a ^= v; s.f = s.a ? 0 : FZ; break;
    case 6: s.a |= v; s.f = s.a ? 0 : FZ; break;
  }
}
void GB::step() {
  if (s.hdmaHalt) { s.hdmaHalt = 0; if (s.hdmaOn) hdmaBlock(); }
  u8 pend = s.ie & s.iflag & 31;
  if (s.halted) { if (!pend) { tick(); return; } s.halted = 0; }
  if (s.ime && pend) {
    s.ime = 0; tick(); tick(); wr(--s.sp, s.pc >> 8);
    u8 p = s.ie & s.iflag & 31; wr(--s.sp, s.pc);
    if (!p) s.pc = 0; else { int i = 0; while (!(p >> i & 1)) i++; s.iflag &= ~(1 << i); s.pc = 0x40 + i * 8; }
    tick(); return;
  }
  if (s.imeDelay) { s.ime = 1; s.imeDelay = 0; }
  u8 op = rd(s.pc); if (s.haltBug) s.haltBug = 0; else s.pc++;
  exec(op);
}
void GB::exec(u8 op) {
  int x = op >> 6, y = op >> 3 & 7, z = op & 7;
  auto rp = [&](int i) -> u16 { switch (i) { case 0: return s.b << 8 | s.c; case 1: return s.d << 8 | s.e; case 2: return HL; default: return s.sp; } };
  auto srp = [&](int i, u16 v) { switch (i) { case 0: s.b = v >> 8; s.c = v; break; case 1: s.d = v >> 8; s.e = v; break; case 2: s.h = v >> 8; s.l = v; break; default: s.sp = v; } };
  if (x == 1) {
    if (op == 0x76) { u8 p = s.ie & s.iflag & 31; if (!s.ime && p) s.haltBug = 1; else s.halted = 1; return; }
    if (op == 0x40) hitLdBB = true;
    setR(y, getR(z)); return;
  }
  if (x == 2) { alu(y, getR(z)); return; }
  if (x == 0) switch (z) {
    case 0:
      if (y == 0) return;
      if (y == 1) { u16 a = imm16(); wr(a, s.sp); wr(a + 1, s.sp >> 8); return; }
      if (y == 2) { s.pc++; if (cgb && (s.key1 & 1)) { s.dbl ^= 1; s.key1 = 0; divWrite(0); for (int i = 0; i < 2050; i++) tick(); } else if (!cgb) divWrite(0); return; }
      { int8_t e = imm(); if (y == 3 || cond(y - 4)) { tick(); s.pc += e; } return; }
    case 1:
      if (y & 1) { u16 h = HL, v = rp(y >> 1); int r = h + v; s.f = (s.f & FZ) | ((h & 0xFFF) + (v & 0xFFF) > 0xFFF ? FH : 0) | (r > 0xFFFF ? FC : 0); srp(2, r); tick(); }
      else srp(y >> 1, imm16());
      return;
    case 2: {
      int p = y >> 1; u16 a = p < 2 ? rp(p) : HL; if (y & 1) s.a = rd(a); else wr(a, s.a);
      if (p == 2) srp(2, a + 1); if (p == 3) srp(2, a - 1); return; }
    case 3: srp(y >> 1, rp(y >> 1) + (y & 1 ? -1 : 1)); tick(); return;
    case 4: { u8 v = getR(y) + 1; s.f = (s.f & FC) | (v ? 0 : FZ) | (v & 15 ? 0 : FH); setR(y, v); return; }
    case 5: { u8 v = getR(y) - 1; s.f = (s.f & FC) | FN | (v ? 0 : FZ) | ((v & 15) == 15 ? FH : 0); setR(y, v); return; }
    case 6: setR(y, imm()); return;
    case 7: switch (y) {
      case 0: s.f = s.a >> 7 ? FC : 0; s.a = s.a << 1 | s.a >> 7; return;
      case 1: s.f = s.a & 1 ? FC : 0; s.a = s.a >> 1 | s.a << 7; return;
      case 2: { u8 c = s.f >> 4 & 1; s.f = s.a >> 7 ? FC : 0; s.a = s.a << 1 | c; return; }
      case 3: { u8 c = s.f >> 4 & 1; s.f = s.a & 1 ? FC : 0; s.a = s.a >> 1 | c << 7; return; }
      case 4: {
        int a = s.a, adj = 0; bool c = s.f & FC;
        if ((s.f & FH) || (!(s.f & FN) && (a & 15) > 9)) adj |= 6;
        if (c || (!(s.f & FN) && a > 0x99)) { adj |= 0x60; c = true; }
        s.a = s.f & FN ? a - adj : a + adj; s.f = (s.f & FN) | (s.a ? 0 : FZ) | (c ? FC : 0); return; }
      case 5: s.a = ~s.a; s.f |= FN | FH; return;
      case 6: s.f = (s.f & FZ) | FC; return;
      case 7: s.f = (s.f & FZ) | (s.f & FC ? 0 : FC); return;
    }
  }
  switch (z) {
    case 0:
      if (y < 4) { tick(); if (cond(y)) { s.pc = pop(); tick(); } return; }
      if (y == 4) { u8 n = imm(); wr(0xFF00 | n, s.a); return; }
      if (y == 6) { u8 n = imm(); s.a = rd(0xFF00 | n); return; }
      { int8_t e = imm(); u16 r = s.sp + e; s.f = ((s.sp & 15) + (e & 15) > 15 ? FH : 0) | ((s.sp & 255) + (u8)e > 255 ? FC : 0); tick(); if (y == 5) { tick(); s.sp = r; } else srp(2, r); return; }
    case 1:
      if (!(y & 1)) { u16 v = pop(); if (y == 6) { s.a = v >> 8; s.f = v & 0xF0; } else srp(y >> 1, v); return; }
      if (y == 1) { s.pc = pop(); tick(); return; } if (y == 3) { s.pc = pop(); tick(); s.ime = 1; return; }
      if (y == 5) { s.pc = HL; return; } s.sp = HL; tick(); return;
    case 2:
      if (y < 4) { u16 a = imm16(); if (cond(y)) { tick(); s.pc = a; } return; }
      if (y == 4) { wr(0xFF00 | s.c, s.a); return; } if (y == 6) { s.a = rd(0xFF00 | s.c); return; }
      { u16 a = imm16(); if (y == 5) wr(a, s.a); else s.a = rd(a); return; }
    case 3:
      if (y == 0) { u16 a = imm16(); tick(); s.pc = a; return; }
      if (y == 1) { cb(); return; }
      if (y == 6) { s.ime = s.imeDelay = 0; return; }
      if (y == 7) { if (!s.ime) s.imeDelay = 1; return; }
      break;
    case 4: if (y < 4) { u16 a = imm16(); if (cond(y)) { push(s.pc); s.pc = a; } return; } break;
    case 5:
      if (!(y & 1)) { push(y == 6 ? s.a << 8 | s.f : rp(y >> 1)); return; }
      if (y == 1) { u16 a = imm16(); push(s.pc); s.pc = a; return; }
      break;
    case 6: alu(y, imm()); return;
    case 7: push(s.pc); s.pc = y * 8; return;
  }
  s.locked = 1;    // these opcodes freeze a real Game Boy too
}
void GB::cb() {
  u8 op = imm(); int x = op >> 6, y = op >> 3 & 7, z = op & 7; u8 v = getR(z), c = s.f >> 4 & 1;
  if (x == 1) { s.f = (s.f & FC) | FH | (v >> y & 1 ? 0 : FZ); return; }
  if (x == 2) { setR(z, v & ~(1 << y)); return; }
  if (x == 3) { setR(z, v | 1 << y); return; }
  u8 o;
  switch (y) {
    case 0: o = v >> 7; v = v << 1 | o; break; case 1: o = v & 1; v = v >> 1 | o << 7; break;
    case 2: o = v >> 7; v = v << 1 | c; break; case 3: o = v & 1; v = v >> 1 | c << 7; break;
    case 4: o = v >> 7; v <<= 1; break; case 5: o = v & 1; v = v >> 1 | (v & 0x80); break;
    case 6: o = 0; v = v << 4 | v >> 4; break; default: o = v & 1; v >>= 1;
  }
  s.f = (v ? 0 : FZ) | (o ? FC : 0); setR(z, v);
}
