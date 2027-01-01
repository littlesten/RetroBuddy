// What our PlayStation core writes in a game's log: messages the game prints, program faults, and a snapshot of what the console is doing.
#include "ps1.h"
void Ps1::setLog(std::function<void(const std::string&)> f) {
  logTo = std::move(f); ttyLine.clear(); faults = 0; if (!logTo) { tty = nullptr; return; }
  tty = [this](char c) { if (c == '\n' || ttyLine.size() > 200) { if (!ttyLine.empty()) logTo("Game says: " + ttyLine); ttyLine.clear(); } if (c >= 32) ttyLine += c; };
}
void Ps1::faultNote(u32 code, u32 pc) {
  static const char* N[13] = {"", "", "", "", "bad read address", "bad write address", "nothing to run at this address", "bad data address", "", "break instruction", "unknown instruction", "missing coprocessor", "sum too large"};
  if (++faults > 40) return; logTo(fmt("Program fault: %s, at %08X, address %08X, return address %08X", code < 13 ? N[code] : "?", pc, s->cpu.bada, s->cpu.r[31])); note(2, {(int)code});
}
u32 Ps1::peek(u32 a) { u32 p = a & 0x1FFFFFFC; if (p < 0x800000) return ramW(p); if (p >= 0x1F800000 && p < 0x1F800400) { u32 v; memcpy(&v, s->scratch + (p & 0x3FC), 4); return v; } if (p >= 0x1FC00000 && p < 0x1FC80000) { u32 v; memcpy(&v, &bios[p & 0x7FFFC], 4); return v; } return 0; }
std::string Ps1::report() {
  const Ps1State& S = *s; const P1Cpu& c = S.cpu; const P1Gpu& g = S.gpu; const P1Cd& d = S.cd; std::string o; auto add = [&](const std::string& t) { o += t + "\n"; };
  auto code = [&](u32 a, int before, int n) { a = (a & ~3u) - before * 4; for (int i = 0; i < n; i += 8) { std::string l = fmt("  %08X:", a + i * 4); for (int k = 0; k < 8; k++) l += fmt(" %08X", peek(a + (i + k) * 4)); add(l); } };
  add(fmt("-- snapshot: %.2f s of console time, frame %u, disc %u, region %c", S.cyc / 33868800.0, S.frame, S.discNo + 1, region));
  add(fmt("cpu pc %08X next %08X sr %08X cause %08X epc %08X badaddr %08X hi %08X lo %08X", c.pc, c.npc, c.sr, c.cause, c.epc, c.bada, c.hi, c.lo));
  for (int i = 0; i < 32; i += 8) { std::string l = fmt("r%-2d", i); for (int k = 0; k < 8; k++) l += fmt(" %08X", c.r[i + k]); add(l); }
  add(fmt("irq stat %04X mask %04X  dma pcr %08X icr %08X", S.istat, S.imask, S.dpcr, S.dicr)); for (int i = 0; i < 7; i++) if (S.dma[i].chcr & 0x1000000) add(fmt("dma %d running: address %06X blocks %08X control %08X", i, S.dma[i].madr, S.dma[i].bcr, S.dma[i].chcr));
  for (int i = 0; i < 3; i++) add(fmt("timer %d count %04X mode %04X target %04X", i, S.tim[i].cnt, S.tim[i].mode, S.tim[i].target));
  add(fmt("gpu stat %08X display %s start %05X x %06X y %05X draw %05X-%05X mode %d words %u of %u", gpuStat(), g.dispOff ? "OFF" : "on", g.dispStart, g.hr, g.vr, g.areaTL, g.areaBR, g.mode, g.n, g.need));
  add(fmt("disc stat %02X mode %02X irq %d enabled %02X waiting %d command %02X busy %d reading %d playing %d seeking %d at sector %d target %d filter %d/%d sectors read %u data %u/%u", cdStat(), d.mode, d.irq, d.ie, d.qn, d.cmd, d.cmdBusy, d.reading, d.playing, d.seekThen, d.lba, d.setloc, d.file, d.chan, sectors, d.dataPos, d.dataLen));
  add(fmt("film status %08X left %u blocks out %u  sound control %04X status %04X irq address %04X", mdecStat(), S.mdec.left, S.mdec.outN, S.spu.reg[0xD5], spuR(0x1F801DAE), S.spu.reg[0xD2]));
  add(fmt("pad command %02X analogue %d config %d buttons %05X  port control %04X irq %d  card command %02X step %d", S.pad[0].cmd, S.pad[0].analog, S.pad[0].cfg, S.pad[0].keys, S.sio.ctrl, S.sio.irq, S.card[0].cmd, S.card[0].step));
  { std::string l = "running at (last frames):"; u32 seen[64]; int n = 0; for (u32 i = 0; i < std::min(frameN, 64u); i++) { u32 a = framePc[(frameN - 1 - i) & 63]; bool had = false; for (int k = 0; k < n; k++) had |= seen[k] == a; if (!had) { seen[n++] = a; l += fmt(" %08X", a); } } add(l);
    add("code being run:"); code(c.pc, 24, 64); u32 done[3]; int m = 0; done[m++] = c.pc; for (int i = 0; i < n && m < 3; i++) { bool near_ = false; for (int k = 0; k < m; k++) near_ |= std::abs((s32)(seen[i] - done[k])) < 160; if (!near_ && (seen[i] & 0x1FFFFFFF) >= 0x10000 && (seen[i] & 0x1FFFFFFF) < 0x200000) { done[m++] = seen[i]; add("and:"); code(seen[i], 24, 64); } } }
  add("called from:"); code(c.r[31], 16, 32); if ((c.epc & 0x1FFFFFFF) < 0x200000 && c.epc) { add("last interrupted at:"); code(c.epc, 16, 32); } add("stack:"); code(c.r[29], 0, 64);
  { add("chain of calls:"); int n = 0; u32 was = 0; for (u32 k = 0; k < 512 && n < 6; k++) { u32 v = peek(c.r[29] + k * 4), q = v & 0x1FFFFFFF; if ((v & 3) || q < 0x10000 || q >= 0x200000 || v < 0x80000000 || v == was) continue; u32 op = peek(v - 8); if (op >> 26 != 3 && !(op >> 26 == 0 && (op & 63) == 9)) continue; was = v; n++; add(fmt(" back to %08X", v)); code(v, 12, 24); } }
  { add("memory the program is pointing at:"); u32 seen = 0; for (int i = 1; i < 31; i++) { u32 v = c.r[i], q = v & 0x1FFFFFFF; if (i == 29 || q < 0x1000 || q >= 0x200000 || (v >> 28 != 8 && v >> 28 != 10) || v == seen) continue; seen = v; std::string l = fmt("  r%d %08X:", i, v); for (int k = 0; k < 6; k++) l += fmt(" %08X", peek(v + k * 4)); add(l); } }
  add("last disc commands (time, what, from where):"); u32 a = noteN > 96 ? noteN - 96 : 0; for (u32 i = a; i < noteN; i++) { const Note& q = notes[i % 96]; double t = q.t / 33868800.0; if (q.kind == 0) add(fmt("  %9.4f command %02X  %02X %02X %02X (%d given) mode %02X sector %d pc %08X", t, q.a[0], q.a[1], q.a[2], q.a[3], q.a[4], q.a[5], q.lba, q.pc)); else if (q.kind == 1) add(fmt("  %9.4f   answer %d: %02X %02X %02X", t, q.a[0], q.a[1], q.a[2], q.a[3])); else add(fmt("  %9.4f fault %d", t, q.a[0])); }
  add("-- end of snapshot"); o.pop_back(); return o;
}
