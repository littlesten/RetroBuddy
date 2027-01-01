// Mega Drive: memory, VDP (graphics), pads, saves and timing.
#include "md.h"
#include <algorithm>
#include <cstring>
#define H40 (s.reg[12] & 1)
MegaDrive::MegaDrive() { memset(&s, 0, sizeof s); cpu.m = this; z.m = this; memset(front, 0, sizeof front); memset(back, 0, sizeof back); setOptions({}); }
void MegaDrive::setOptions(const CoreOptions& o) {
  if (o.look != look) { look = o.look; static const u8 T[15] = {0, 29, 52, 70, 87, 101, 116, 130, 144, 158, 172, 187, 206, 228, 255}; for (int m = 0; m < 3; m++) for (int i = 0; i < 512; i++) { auto f = [&](int v) { int l = m == 0 ? v * 2 : m == 1 ? v : v + 7; return look == 0 ? (int)T[l] : l * 255 / 14; }; pal[m][i] = 0xFF000000u | f(i & 7) << 16 | f(i >> 3 & 7) << 8 | f(i >> 6 & 7); } }
  if (o.region != region) { region = o.region; if (!rom.empty()) { setRegion(); setSampleRate(rate); } }
}
void MegaDrive::setRegion() { bool u = false, j = false, e = false; for (int i = 0x1F0; i < 0x1F3 && i < (int)rom.size(); i++) { char c = rom[i]; if (c == 'U') u = true; else if (c == 'J') j = true; else if (c == 'E' && (rom[i + 1] == ' ' || rom[i + 1] == 0 || u || j || !isxdigit(rom[i + 1]))) e = true; else if (isxdigit((u8)c)) { int v = c <= '9' ? c - '0' : (c & 15) + 9; j |= v & 1; u |= v & 4; e |= v & 8; } } int r = region ? region : u ? 2 : j ? 3 : e ? 1 : 2; pal50 = r == 1; japan = r == 3; }
bool MegaDrive::load(const std::vector<u8>& d0, std::string& err) {
  std::vector<u8> d = d0; auto sega = [](const std::vector<u8>& q) { return q.size() > 0x200 && (!memcmp(&q[0x100], "SEGA", 4) || !memcmp(&q[0x101], "SEGA", 4)); };
  if (d.size() % 0x4000 == 512 && !sega(d)) { std::vector<u8> t(d.begin() + 512, d.end()), o(t.size()); if (sega(t)) d = t; else { for (size_t b = 0; b + 0x4000 <= t.size(); b += 0x4000) for (int i = 0; i < 0x2000; i++) { o[b + i * 2 + 1] = t[b + i]; o[b + i * 2] = t[b + 0x2000 + i]; } d = o; } }      // .smd files store the odd and even bytes apart
  if (d.size() < 0x400) { err = "This file is too small to be a Mega Drive game."; return false; } if (d.size() > (10u << 20)) { err = "This file is too big to be a Mega Drive game."; return false; } if (d.size() & 1) d.push_back(0xFF); rom = d; title.clear(); for (int i = 0x150; i < 0x180; i++) { char c = rom[i]; if (c == ' ' && (title.empty() || title.back() == ' ')) continue; if (c >= 32 && c < 127) title += c; } while (!title.empty() && title.back() == ' ') title.pop_back();
  sramSize = 0; if (rom[0x1B0] == 'R' && rom[0x1B1] == 'A') { auto w = [&](int o) { return (u32)rom[o] << 24 | rom[o + 1] << 16 | rom[o + 2] << 8 | rom[o + 3]; }; sramA = w(0x1B4) & ~1u; sramB = w(0x1B8); u8 t = rom[0x1B2]; sramOdd = (t & 0x18) != 0; if (sramA >= 0x200000 && sramB > sramA && sramB < 0x400000) { sramB |= 1; sramSize = std::min<u32>(0x10000, sramOdd ? (sramB - sramA + 1) / 2 : sramB - sramA + 1); } } if (!sramSize) { sramA = 0x200000; sramB = 0x203FFF; sramOdd = true; sramSize = 0x2000; }
  memset(&s, 0, sizeof s); memset(s.sram, 0xFF, sizeof s.sram); setRegion(); setSampleRate(rate); reset(); return true;
}
void MegaDrive::reset() {
  std::vector<u8> sv(s.sram, s.sram + sizeof s.sram); u32 k = s.keys; memset(&s, 0, sizeof s); memcpy(s.sram, sv.data(), sv.size()); s.keys = k; for (int i = 0; i < 8; i++) s.map[i] = i; s.busReq = 0; s.zReset = 1; s.sramOn = sramA >= rom.size(); for (auto& c : s.ioData) c = 0x7F; s.reg[10] = 255; s.hintCnt = 255; s.reg[15] = 2; ym.reset(); psg.reset(); z.reset(); cpu.reset(); cpu.cyc = 0; tpsg = 0; yl = yr = pv = 0; audio.clear();
}
void MegaDrive::saveState(u8* p) const { memcpy(p, &s, stateSize()); MdState* q = (MdState*)p; q->cpu = cpu.s; q->z = z.s; q->ym = ym.s; q->psg = psg.s; }
void MegaDrive::loadState(const u8* p) { memcpy(&s, p, stateSize()); cpu.s = s.cpu; z.s = s.z; ym.s = s.ym; psg.s = s.psg; tpsg = s.ts; for (auto& c : ym.s.ch) { c.alg &= 7; c.fb &= 7; c.ams &= 3; c.pms &= 7; c.block &= 7; c.fnum &= 2047; for (auto& o : c.op) { o.level &= 1023; o.ks &= 3; o.mul &= 15; o.dt &= 7; o.tl &= 127; o.ar &= 31; o.dr &= 31; o.sr &= 31; o.rr &= 15; o.state &= 3; } } for (auto& f : ym.s.fn3) f &= 2047; for (auto& f : ym.s.bl3) f &= 7; for (auto& a : ym.s.addr) (void)a; ym.s.lfoFreq &= 7; for (auto& c : s.cram) c &= 511; for (auto& v : psg.s.vol) v &= 15; psg.s.latch &= 7; s.line = std::max(0, std::min(312, s.line)); cpu.cyc = 0; z.cyc = 0; if (s.t68 < 0 || s.t68 > 20000000) s.t68 = 0; if (s.tz < s.t68 - 200000 || s.tz > s.t68 + 200000) s.tz = s.t68; if (s.ts < s.t68 - 200000 || s.ts > s.t68 + 200000) { s.ts = s.t68; } if (s.tym < s.ts - 2000 || s.tym > s.ts + 2000) s.tym = s.ts; tpsg = s.ts; }
std::vector<u8> MegaDrive::saveData() const { bool any = rom.size() > 0x1B1 && rom[0x1B0] == 'R' && rom[0x1B1] == 'A'; if (!any && std::all_of(s.sram, s.sram + sramSize, [](u8 c) { return c == 0xFF; })) return {}; return std::vector<u8>(s.sram, s.sram + sramSize); }
void MegaDrive::loadSave(const std::vector<u8>& d) { memcpy(s.sram, d.data(), std::min<size_t>(d.size(), sramSize)); }
std::vector<MemRegion> MegaDrive::memory() { return {{s.ram, sizeof s.ram, 0xFF0000, "", false}}; }
void MegaDrive::Cpu::irqAck(int l) { if (l == 6) m->s.vint = 0; else if (l == 4) m->s.hint = 0; m->irqs(); } void MegaDrive::Cpu::busReset() { m->ym.reset(); }
void MegaDrive::irqs() { cpu.s.irq = s.vint && (s.reg[1] & 32) ? 6 : s.hint && (s.reg[0] & 16) ? 4 : 0; }

// ---------------------------------------------------------------- memory
u16 MegaDrive::romW(u32 a) { u32 o = s.map[a >> 19 & 7] * 0x80000u + (a & 0x7FFFE); if (o >= rom.size()) return rom.size() < 0x80000 && a < 0x400000 && a < 0x200000 ? 0xFFFF : 0xFFFF; u16 v = rom[o] << 8 | rom[o + 1]; for (auto& p : patches) if (p.addr == a && (p.cmp < 0 || p.cmp == v)) v = p.val; return v; }
u8 MegaDrive::sramRd(u32 a) { if (sramOdd) return a & 1 ? s.sram[((a - sramA) >> 1) % sramSize] : 0xFF; return s.sram[(a - sramA) % sramSize]; }
void MegaDrive::sramWr(u32 a, u8 v) { if (sramOdd && !(a & 1)) return; u32 i = (sramOdd ? (a - sramA) >> 1 : a - sramA) % sramSize; if (s.sram[i] != v) { s.sram[i] = v; sramDirty = true; } }
#define SRAMHIT(a) (s.sramOn && (a) >= sramA && (a) <= sramB)
u16 MegaDrive::rd16(u32 a) {
  if (a >= 0xE00000) { a &= 0xFFFE; return s.ram[a] << 8 | s.ram[a + 1]; } if (a < 0x400000) { if (SRAMHIT(a)) return sramRd(a) << 8 | sramRd(a + 1); return romW(a); } if (a >= 0xC00000) return (a & 0xE700E0) == 0xC00000 ? vdpR(a) : 0; if (a < 0xA00000) return 0; if (a < 0xA10000) { u8 v = rd8(a); return v << 8 | v; } if (a < 0xA10020) { u8 v = ioR(a); return v << 8 | v; } if ((a & 0xFFFF00) == 0xA11100) { runZ(now()); return (s.busReq && !s.zReset ? 0 : 0x100) | (rd16(cpu.s.pc & 0xFFFFFE) & 0xFEFF); } return 0;
}
u8 MegaDrive::rd8(u32 a) {
  if (a >= 0xE00000) return s.ram[a & 0xFFFF]; if (a < 0x400000) { if (SRAMHIT(a)) return sramRd(a); return romW(a & ~1u) >> (a & 1 ? 0 : 8); } if (a >= 0xC00000) { if ((a & 0xE700E0) != 0xC00000) return 0; return vdpR(a & ~1u) >> (a & 1 ? 0 : 8); } if (a < 0xA00000) return 0; if (a < 0xA10000) { runZ(now()); if (!s.busReq || s.zReset) return 0xFF; return zrd(a & 0x7FFF); } if (a < 0xA10020) return ioR(a); if ((a & 0xFFFF00) == 0xA11100) { runZ(now()); u16 bus = rd16(cpu.s.pc & 0xFFFFFE); return a & 1 ? bus & 255 : (bus >> 8 & 0xFE) | !(s.busReq && !s.zReset); } /* unconnected lines show whatever the processor fetched last */ return 0;
}
void MegaDrive::wr16(u32 a, u16 v) {
  if (a >= 0xE00000) { a &= 0xFFFE; s.ram[a] = v >> 8; s.ram[a + 1] = v; return; } if (a < 0x400000) { if (SRAMHIT(a)) { sramWr(a, v >> 8); sramWr(a + 1, v); } return; } if (a >= 0xC00000) { if ((a & 0xE700E0) == 0xC00000) vdpW(a, v); return; } if (a >= 0xA00000 && a < 0xA10000) { wr8(a, v >> 8); return; } if (a >= 0xA10000 && a < 0xA10020) { ioW(a | 1, v); return; } if ((a & 0xFFFF00) == 0xA11100 || (a & 0xFFFF00) == 0xA11200) { wr8(a & ~1u, v >> 8); return; } if ((a & 0xFFFF00) == 0xA13000) wr8(a | 1, v);
}
void MegaDrive::wr8(u32 a, u8 v) {
  if (a >= 0xE00000) { s.ram[a & 0xFFFF] = v; return; } if (a < 0x400000) { if (SRAMHIT(a)) sramWr(a, v); return; } if (a >= 0xC00000) { if ((a & 0xE700E0) == 0xC00000) { if ((a & 0x1F) >= 0x10 && (a & 0x1F) < 0x18) { if (a & 1) { sound(now()); psg.write(v); } } else vdpW(a & ~1u, v << 8 | v); } return; }
  if (a >= 0xA00000 && a < 0xA10000) { runZ(now()); if (s.busReq && !s.zReset) zwr(a & 0x7FFF, v); return; } if (a >= 0xA10000 && a < 0xA10020) { ioW(a, v); return; }
  if ((a & 0xFFFF01) == 0xA11100) { runZ(now()); s.busReq = v & 1; return; } if ((a & 0xFFFF01) == 0xA11200) { runZ(now()); bool r = !(v & 1); if (r && !s.zReset) { sound(now()); ym.reset(); } if (!r && s.zReset) { z.reset(); s.tz = now(); } s.zReset = r; return; }
  if ((a & 0xFFFFF0) == 0xA130F0) { if ((a & 15) == 1) s.sramOn = rom.size() <= sramA ? 1 : v & 1; else if (a & 1) s.map[(a & 15) >> 1] = v & 31; }
}
u8 MegaDrive::zrd(u16 a) {
  if (a < 0x4000) return s.zram[a & 0x1FFF]; if (a < 0x6000) { sound(std::max(s.tz + z.cyc * 15, s.ts)); return ym.read(); } if (a < 0x8000) { if ((a & 0xFF00) == 0x7F00) return vdpR(0xC00000 | (a & 0x1E)) >> (a & 1 ? 0 : 8); return 0xFF; } u32 b = (u32)s.bank << 15 | (a & 0x7FFF); z.cyc += 3; if (b < 0x400000) { if (SRAMHIT(b)) return sramRd(b); return romW(b & ~1u) >> (b & 1 ? 0 : 8); } if (b >= 0xE00000) return s.ram[b & 0xFFFF]; return 0xFF;
}
void MegaDrive::zwr(u16 a, u8 v) {
  if (a < 0x4000) { s.zram[a & 0x1FFF] = v; return; } if (a < 0x6000) { sound(s.busReq ? now() : s.tz + z.cyc * 15); ym.write(a & 3, v); return; } if (a < 0x6100) { s.bank = (s.bank >> 1 | (v & 1) << 8) & 511; return; } if ((a & 0xFF00) == 0x7F00) { if ((a & 0xFF) >= 0x10 && (a & 0xFF) < 0x18) { sound(s.busReq ? now() : s.tz + z.cyc * 15); psg.write(v); } else if ((a & 0xFF) < 0x10) vdpW(0xC00000 | (a & 0x1E), v << 8 | v); return; } if (a < 0x8000) return; u32 b = (u32)s.bank << 15 | (a & 0x7FFF); z.cyc += 3; if (b >= 0xE00000) s.ram[b & 0xFFFF] = v; else if (b < 0x400000 && SRAMHIT(b)) sramWr(b, v);
}
u8 MegaDrive::padR(int p) {      // six-button pad: the extra buttons appear after the select line has been toggled three times
  if (p) return 0x7F; u32 k = ~s.keys; auto b = [&](int i) { return k >> i & 1; }; u8 d = s.ioData[0], c = s.ioCtl[0]; bool th = c & 64 ? d & 64 : true; if (now() + (s64)s.frame * 3420 * lines() - s.thAt[0] > 53693 * 1.6) s.thCnt[0] = 0; int n = s.thCnt[0] >> 1; u8 v;
  if (th) v = n == 3 ? 0x40 | b(K_Z) | b(K_Y) << 1 | b(K_X) << 2 | b(K_SELECT) << 3 | b(K_B) << 4 | b(K_C) << 5 : 0x40 | b(K_UP) | b(K_DOWN) << 1 | b(K_LEFT) << 2 | b(K_RIGHT) << 3 | b(K_B) << 4 | b(K_C) << 5; else v = n == 2 ? b(K_A) << 4 | b(K_START) << 5 : n == 3 ? 15 | b(K_A) << 4 | b(K_START) << 5 : b(K_UP) | b(K_DOWN) << 1 | b(K_A) << 4 | b(K_START) << 5; return (v & ~(c & 0x7F)) | (d & c & 0x7F) | (d & 0x80);
}
u8 MegaDrive::ioR(u32 a) { switch (a >> 1 & 15) { case 0: return (japan ? 0 : 0x80) | (pal50 ? 0x40 : 0) | 0x20; case 1: return padR(0); case 2: return padR(1); case 3: return 0x7F; case 4: case 5: case 6: return s.ioCtl[(a >> 1 & 15) - 4]; case 7: case 10: case 13: return 0xFF; default: return 0; } }
void MegaDrive::ioW(u32 a, u8 v) { int r = a >> 1 & 15; if (r >= 1 && r <= 3) { int p = r - 1; if (p == 0) { padR(0); bool o = s.ioCtl[0] & 64 ? s.ioData[0] & 64 : true, n = s.ioCtl[0] & 64 ? v & 64 : true; if (n != o) { if (!n || s.thCnt[0]) s.thCnt[0]++; if (s.thCnt[0] > 8) s.thCnt[0] = 8; s.thAt[0] = now() + (s64)s.frame * 3420 * lines(); } } s.ioData[p] = v; } else if (r >= 4 && r <= 6) { if (r == 4) { bool o = s.ioCtl[0] & 64 ? s.ioData[0] & 64 : true, n = v & 64 ? s.ioData[0] & 64 : true; if (o != n && !n) { padR(0); s.thCnt[0]++; s.thAt[0] = now() + (s64)s.frame * 3420 * lines(); } } s.ioCtl[r - 4] = v; } }

// ---------------------------------------------------------------- VDP ports
u16 MegaDrive::hv() { s64 t = now() - (s64)s.line * 3420; int u = std::max<s64>(0, std::min<s64>(3419, t)) * (H40 ? 210 : 171) / 3420, h = H40 ? (u <= 0xB6 ? u : u + 0x2D) : (u <= 0x93 ? u : u + 0x55), v = s.line + (u >= (H40 ? 0xA5 : 0x85)); if (v >= lines()) v = 0; if (pal50) { int m = s.reg[1] & 8 ? 0x10A : 0x102; if (v > m) v -= 57; } else if (v > 0xEA) v -= 6; if ((s.reg[12] & 6) == 6) v = (v << 1 & 0xFE) | (v >> 7 & 1); return (v & 255) << 8 | (h & 255); }
u16 MegaDrive::status() { s64 t = now() - (s64)s.line * 3420; bool hb = t >= 2600 || t < 60; u16 v = 0x3600 | s.vint << 7 | s.sprOver << 6 | s.sprHit << 5 | (s.field && (s.reg[12] & 2)) << 4 | (s.line >= height() || !(s.reg[1] & 64)) << 3 | hb << 2 | pal50; s.pend = 0; s.sprOver = s.sprHit = 0; return v; }
u16 MegaDrive::vdpR(u32 a) {
  switch (a & 0x1C) { case 0: { s.pend = 0; u16 v = 0; switch (s.code & 15) { case 0: { u32 q = s.addr & 0xFFFE; v = s.vram[q] << 8 | s.vram[q + 1]; break; } case 4: { int i = s.addr >> 1 & 63; v = i < 40 ? s.vsram[i] : s.vsram[0]; break; } case 8: { u16 c = s.cram[s.addr >> 1 & 63]; v = (c & 7) << 1 | (c >> 3 & 7) << 5 | (c >> 6 & 7) << 9; break; } case 12: v = s.vram[s.addr ^ 1]; break; } s.addr += s.reg[15]; return v; } case 4: return status(); case 8: case 12: return (s.reg[0] & 2) && s.latched ? s.hvLatch : hv(); } return 0xFFFF;
}
void MegaDrive::vdpW(u32 a, u16 v) { switch (a & 0x1C) { case 0: dataW(v); break; case 4: ctlW(v); break; case 0x10: case 0x14: sound(now()); psg.write(v); break; } }
void MegaDrive::ctlW(u16 v) {
  if (!s.pend) { if ((v & 0xC000) == 0x8000) { int r = v >> 8 & 31; if (r < 24 && ((s.reg[1] & 4) || r < 11)) { u8 o = s.reg[r]; s.reg[r] = v; if (r == 0 && (v & 2) && !(o & 2)) { s.hvLatch = hv(); s.latched = 1; } if (r < 2) irqs(); } s.code = (s.code & 0x3C); return; } s.ctl1 = v; s.pend = 1; s.addr = (s.addr & 0xC000) | (v & 0x3FFF); s.code = (s.code & 0x3C) | v >> 14; return; }
  s.pend = 0; s.addr = (s.ctl1 & 0x3FFF) | (v & 3) << 14; s.code = s.ctl1 >> 14 | (v >> 2 & 0x3C); if ((s.code & 32) && (s.reg[1] & 16)) { switch (s.reg[23] >> 6) { case 0: case 1: dma68(); break; case 2: s.fillWait = 1; break; case 3: dmaCopy(); break; } }
}
void MegaDrive::memW(u16 v) { switch (s.code & 15) { case 1: if (s.addr & 1) v = v >> 8 | v << 8; s.vram[s.addr & 0xFFFE] = v >> 8; s.vram[s.addr | 1] = v; break; case 3: s.cram[s.addr >> 1 & 63] = (v >> 1 & 7) | (v >> 5 & 7) << 3 | (v >> 9 & 7) << 6; break; case 5: { int i = s.addr >> 1 & 63; if (i < 40) s.vsram[i] = v & 0x7FF; break; } } s.addr += s.reg[15]; }
void MegaDrive::dataW(u16 v) { s.pend = 0; memW(v); s.lastW = v; if (s.fillWait) { s.fillWait = 0; dmaFill(v); } }
static void take(s64& t68, int& cyc, double acc, bool bl, bool h40) { cyc += (int)(acc * 3420 / (bl ? (h40 ? 205 : 167) : (h40 ? 18 : 16)) / 7); (void)t68; }
void MegaDrive::dma68() {
  u32 n = s.reg[19] | s.reg[20] << 8, a = (s.reg[21] | s.reg[22] << 8 | (s.reg[23] & 127) << 16) << 1; if (!n) n = 0x10000; int per = (s.code & 15) == 1 ? 2 : 1; u32 left = n;
  while (left) {      // how long the processor is held up depends on whether the picture is being drawn
    s64 t = now(); int l = (int)(t / 3420); bool bl = !(s.reg[1] & 64) || l % lines() >= height(); double r = bl ? (H40 ? 205 : 167) : (H40 ? 18 : 16); s64 to = (s64)(l + 1) * 3420 - t; u32 can = std::max<u32>(1, (u32)(to * r / 3420 / per)); u32 k = std::min(left, can); if (k == can && k < left) cpu.cyc += (int)(to / 7 + 1); else take(s.t68, cpu.cyc, (double)k * per, bl, H40); left -= k; }
  for (u32 i = 0; i < n; i++) { u16 v = a >= 0xE00000 ? s.ram[a & 0xFFFE] << 8 | s.ram[(a & 0xFFFE) + 1] : a < 0x400000 ? (SRAMHIT(a) ? sramRd(a) << 8 | sramRd(a + 1) : romW(a)) : 0; memW(v); a = (a & 0xFE0000) | ((a + 2) & 0x1FFFF); } a >>= 1; s.reg[21] = a; s.reg[22] = a >> 8; s.reg[19] = s.reg[20] = 0; s.code &= ~32;
}
void MegaDrive::dmaFill(u16 v) { u32 n = s.reg[19] | s.reg[20] << 8; if (!n) n = 0x10000; if ((s.code & 15) == 1) for (u32 i = 0; i < n; i++) { s.vram[s.addr ^ 1] = v >> 8; s.addr += s.reg[15]; } else for (u32 i = 0; i < n; i++) memW(v); s.reg[19] = s.reg[20] = 0; s.code &= ~32; }
void MegaDrive::dmaCopy() { u32 n = s.reg[19] | s.reg[20] << 8; u16 a = s.reg[21] | s.reg[22] << 8; if (!n) n = 0x10000; for (u32 i = 0; i < n; i++) { s.vram[s.addr ^ 1] = s.vram[a ^ 1]; a++; s.addr += s.reg[15]; } s.reg[21] = a; s.reg[22] = a >> 8; s.reg[19] = s.reg[20] = 0; s.code &= ~32; }

// ---------------------------------------------------------------- picture. A pixel is: priority bit 6, palette bits 4-5, colour bits 0-3
void MegaDrive::tile(u16 e, int row, u8* o, int n) { bool i2 = (s.reg[12] & 6) == 6; int hgt = i2 ? 16 : 8; if (e & 0x1000) row = hgt - 1 - row; u32 a = i2 ? (e & 1023) * 64 + row * 4 : (e & 2047) * 32 + row * 4; const u8* p = &s.vram[a & 0xFFFC]; u8 c = (e >> 13 & 3) << 4 | (e >> 15) << 6; for (int i = 0; i < n; i++) { int k = e & 0x800 ? 7 - i : i; u8 v = p[k >> 1] >> (k & 1 ? 0 : 4) & 15; o[i] = c | v; } }
void MegaDrive::plane(int w, int l, u8* o) {
  static const int SZ[] = {32, 64, 32, 128}; int pw = SZ[s.reg[16] & 3], ph = SZ[s.reg[16] >> 4 & 3], W = H40 ? 320 : 256; if (pw == 128) ph = 32; else if (pw == 64 && ph == 128) ph = 64; bool i2 = (s.reg[12] & 6) == 6; int th = i2 ? 16 : 8, ly = i2 ? l * 2 + s.field : l; u32 base = w ? (s.reg[4] & 7) << 13 : (s.reg[2] & 0x38) << 10, hb = (s.reg[13] & 63) << 10; static const int HM[] = {0, 7, 0xF8, 255}; u32 ha = (hb + (l & HM[s.reg[11] & 3]) * 4 + w * 2) & 0xFFFE; int hs = (s.vram[ha] << 8 | s.vram[ha + 1]) & 1023; bool col = s.reg[11] & 4;
  int x = -(hs & 15) ? -(hs & 15) : 0; int cell0 = (-(hs & ~15)) >> 3; if (hs & 15) { x = (hs & 15) - 16; cell0 -= 2; } int c2 = 0; for (; x < W; x += 16, cell0 += 2, c2++) {      // two tiles at a time, as columns can scroll separately
    int vi; if (!col) vi = w; else { int k = (hs & 15) ? c2 - 1 : c2; vi = k < 0 ? (H40 ? 38 + w : -1) : k * 2 + w; } int vs = vi < 0 ? 0 : s.vsram[vi & 63]; if (col && vi >= 38 && x < 0) vs = s.vsram[38] & s.vsram[39]; int y = (ly + vs) & (ph * th - 1), ty = y / th, row = y % th; for (int k = 0; k < 2; k++) { int tx = (cell0 + k) & (pw - 1); u32 na = (base + ((ty * pw + tx) * 2)) & 0xFFFE; u8 t[8]; tile(s.vram[na] << 8 | s.vram[na + 1], row, t, 8); int px = x + k * 8; for (int i = 0; i < 8; i++) if (px + i >= 0 && px + i < W) o[px + i] = t[i]; } }
}
void MegaDrive::window(int l, int x0, int x1, u8* o) { bool i2 = (s.reg[12] & 6) == 6; int th = i2 ? 16 : 8, ly = i2 ? l * 2 + s.field : l, pw = H40 ? 64 : 32; u32 base = (s.reg[3] & (H40 ? 0x3C : 0x3E)) << 10; int ty = ly / th, row = ly % th; for (int x = x0; x < x1; x += 8) { u32 na = (base + (ty * pw + (x >> 3)) * 2) & 0xFFFE; tile(s.vram[na] << 8 | s.vram[na + 1], row, o + x, 8); } }
void MegaDrive::sprites(int l, u8* o) {
  int W = H40 ? 320 : 256, max = H40 ? 80 : 64, per = H40 ? 20 : 16, px = W, n = 0, link = 0; u32 base = (s.reg[5] & (H40 ? 0x7E : 0x7F)) << 9; bool i2 = (s.reg[12] & 6) == 6, seen = false, mask = false; int ly = i2 ? l * 2 + s.field + 256 : l + 128, th = i2 ? 16 : 8;
  for (int i = 0; i < max; i++) {
    const u8* e = &s.vram[(base + link * 8) & 0xFFF8]; int y = (e[0] << 8 | e[1]) & (i2 ? 1023 : 511), w = (e[2] >> 2 & 3) + 1, h = (e[2] & 3) + 1; link = e[3] & 127; int dy = ly - y; if (dy >= 0 && dy < h * th) {
      if (++n > per) { s.sprOver = 1; break; } int x = (e[6] << 8 | e[7]) & 511; if (x == 0) { if (seen) mask = true; } else seen = true; u16 a = e[4] << 8 | e[5]; int row = a & 0x1000 ? h * th - 1 - dy : dy; int sx = x - 128; for (int c = 0; c < w; c++) { px -= 8; if (!mask && sx + c * 8 > -8 && sx + c * 8 < W) { int cc = a & 0x800 ? w - 1 - c : c; u16 t = (a & 0xE800) | ((a + (cc * h + row / th)) & 0x7FF); u8 q[8]; tile(t, row % th, q, 8); for (int k = 0; k < 8; k++) { int X = sx + c * 8 + k; if (X < 0 || X >= W || !(q[k] & 15)) continue; if (o[X] & 15) s.sprHit = 1; else o[X] = q[k]; } } if (px <= 0) { s.sprOver |= c < w - 1; return; } } } if (!link || link >= max) break; }
}
void MegaDrive::render(int l) {
  int W = H40 ? 320 : 256; u32* out = back + l * W; u16 bd = s.cram[s.reg[7] & 63]; if (!(s.reg[1] & 64)) { std::fill(out, out + W, pal[0][bd]); return; } u8 A[320], B[320], S[320] = {}; plane(1, l, B); int wy = (s.reg[18] & 31) * 8; bool full = s.reg[18] & 128 ? l >= wy : l < wy; int wx = std::min(W, (s.reg[17] & 31) * 16); if (full) window(l, 0, W, A); else { plane(0, l, A); if (s.reg[17] & 128) { if (wx < W) window(l, wx, W, A); } else if (wx) window(l, 0, wx, A); } sprites(l, S); bool sh = s.reg[12] & 8;
  for (int x = 0; x < W; x++) {
    u8 a = A[x], b = B[x], q = S[x], c = s.reg[7] & 63; int m = sh && !((a | b) & 64) ? 1 : 0; bool ao = a & 15, bo = b & 15, so = q & 15; if (sh && so && (q & 0x3E) == 0x3E) { bool top = (q & 64) || !((ao && (a & 64)) || (bo && (b & 64))); if (top) { if ((q & 63) == 0x3E) m = m == 1 ? 0 : 2; else m = 1; } so = false; }
    if (so && (q & 64)) { c = q & 63; m = 0; } else if (ao && (a & 64)) c = a & 63; else if (bo && (b & 64)) c = b & 63; else if (so) { c = q & 63; if (sh && (q & 15) == 14) m = 0; } else if (ao) c = a & 63; else if (bo) c = b & 63; out[x] = pal[m][s.cram[c]]; }
  if (s.reg[0] & 32) std::fill(out, out + 8, pal[0][bd]);
}

// ---------------------------------------------------------------- time, in master clocks: 7 for each 68000 cycle, 15 for each Z80 cycle, 3420 for each line
void MegaDrive::run68(s64 t) { while (s.t68 < t) { cpu.cyc = 0; cpu.step(); int c = cpu.cyc; cpu.cyc = 0; s.t68 += c * 7; } }
void MegaDrive::runZ(s64 t) { if (s.busReq || s.zReset) { if (s.tz < t) s.tz = t; return; } while (s.tz < t) { z.cyc = 0; z.s.irq = s.zirq; z.step(); int c = z.cyc; z.cyc = 0; s.tz += c * 15; } }
void MegaDrive::sound(s64 t) {
  while (s.ts < t) { if (s.ts >= tpsg) { pv = psg.tick() * 7 / 4; tpsg += 240; } if (s.ts >= s.tym) { ym.sample(yl, yr); s.tym += 1008; } s64 e = std::min(t, std::min(tpsg, s.tym)); double d = (double)(e - s.ts); s.ts = e; if (muted) continue; acL += (yl + pv) * d; acR += (yr + pv) * d; acN += d; sph += d;
    if (sph >= spp) { sph -= spp; if (sph >= spp) sph = 0; double x = acL / acN, y = acR / acN; acL = acR = acN = 0; double k = std::min(.65, .65 * 48000 / rate); lpL += (x - lpL) * k; lpR += (y - lpR) * k; hpL += (lpL - hpL) * .001; hpR += (lpR - hpR) * .001; audio.push_back((s16)std::max(-32000.0, std::min(32000.0, (lpL - hpL) * 1.0))); audio.push_back((s16)std::max(-32000.0, std::min(32000.0, (lpR - hpR) * 1.0))); } }
}
void MegaDrive::runFrame() {
  int h = height(), W = 320; if (tpsg < s.ts - 240 || tpsg > s.ts + 240) tpsg = s.ts; for (s.line = 0; s.line < lines(); s.line++) {
    s64 b = (s64)s.line * 3420; if (s.line == 0) { h = height(); W = H40 ? 320 : 256; if (s.reg[12] & 2) s.field ^= 1; else s.field = 0; }
    if (s.line == h) { run68(b + 788); runZ(b + 788); s.vint = 1; s.zirq = 1; irqs(); } else if (s.line == h + 1) { runZ(b + 788); s.zirq = 0; }
    if (s.line < h) { run68(b + 120); int w = H40 ? 320 : 256; if (w == W) render(s.line); else { render(s.line); u32* o = back + s.line * w; u32 t[320]; std::copy(o, o + w, t); for (int x = 0; x < W; x++) back[s.line * W + x] = t[x * w / W]; } }
    run68(b + 2560); if (s.line < h) { if (s.hintCnt-- == 0) { s.hintCnt = s.reg[10]; s.hint = 1; irqs(); } } else s.hintCnt = s.reg[10];
    run68(b + 3420); runZ(b + 3420); }
  s64 f = (s64)lines() * 3420; sound(f); s.t68 -= f; s.tz -= f; s.ts -= f; s.tym -= f; tpsg -= f; s.frame++; s.line = 0; fw = W; fh = h; std::copy(back, back + W * h, front);
}
std::unique_ptr<Core> makeMegaDrive() { return std::make_unique<MegaDrive>(); }
