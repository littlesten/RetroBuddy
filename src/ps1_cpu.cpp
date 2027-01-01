// The PlayStation's main processor (an R3000A) and everything on its bus: memory, interrupts, exceptions and the instruction cache.
#include "ps1.h"
enum { X_INT = 0, X_ADEL = 4, X_ADES, X_IBE, X_DBE, X_SYS, X_BP, X_RI, X_CPU, X_OV };
void Ps1::exception(u32 code, u32 pc, u32 ce) {
  if (logTo && code != 0 && code != 8) faultNote(code, pc);
  P1Cpu& c = s->cpu; c.sr = (c.sr & ~63u) | (c.sr << 2 & 63); c.cause = (c.cause & 0xFF00) | code << 2 | ce << 28; c.epc = pc; if (c.bd) { c.epc = c.brPc; c.cause |= 0x80000000u | (c.bt ? 0x40000000u : 0); c.tar = c.npc; if (c.bt) c.tar = c.pc; }
  u32 v = c.sr & 0x400000 ? 0xBFC00180 : 0x80000080; c.pc = v; c.npc = v + 4; c.bd = c.bt = 0; s->cyc += 2;
}
u32 Ps1::fetchMiss(u32 pc) {      // uncached code, or a line of the instruction cache being filled
  if (pc == 0x80030000 && !s->booted) { bootHook(); return 0; }      // the start-up screen would begin here: go straight to the game
  if ((pc >= 0x20000000 && pc < 0x80000000) || pc >= 0xC0000000) { fault = true; return 0; } u32 a = pc & 0x1FFFFFFF; P1Cpu& c = s->cpu; const u32* m; int w; if (a < 0x800000) { m = (const u32*)(s->ram + (a & 0x1FFFFC)); w = 1; } else if (a >= 0x1FC00000 && a < 0x1FC80000) { m = (const u32*)(bios.data() + (a & 0x7FFFC)); w = 24; }
  else if ((a >= 0x1F800000 && a < 0x1F800400) || a >= 0x20000000) { fault = true; return 0; } else { u32 v; if ((a >= 0x1F801080 && a < 0x1F801100) || (a >= 0x1F801C00 && a < 0x1F802000)) v = ioR(a, 4); else if (a >= 0x1F000000 && a < 0x1F800000) v = ~0u; else { fault = true; return 0; } s->cyc += 4; return v; }
  if (pc >> 29 == 5 || !(c.cacheCtl & 0x800)) { s->cyc += w == 1 ? 4 : w; return *m; }
  u32 i = pc >> 4 & 255, k = pc >> 2 & 3, tag = pc & 0x1FFFF000; if ((c.itag[i] & 0x1FFFF000) != tag) { c.itag[i] = tag; for (u32 j = 0; j < 4; j++) ready[i * 4 + j] = 1; } u32 to = c.cacheCtl & 0x100 || k >= 2 ? 4 : k ? 4 : 2; s->cyc += w == 1 ? 3 + (to - k) : w * (to - k); for (u32 j = k; j < to; j++) { ready[i * 4 + j] = 1; c.icode[i * 4 + j] = m[j - k]; c.itag[i] |= 1u << j; } return *m;
}
u32 Ps1::slowR(u32 a0, int size) {
  u32 a = a0 & 0x1FFFFFFF; auto part = [&](const u8* p) -> u32 { if (size == 4) return *(const u32*)p; if (size == 2) return *(const u16*)p; return *p; };
  if (a0 >= 0xC0000000) { if ((a0 & ~3u) == 0xFFFE0130) return s->cpu.cacheCtl >> (a0 & 3) * 8; fault = true; return 0; }
  if (__builtin_expect(s->cpu.sr & 0x10000, 0) && (s->cpu.cacheCtl & 0x800)) { u32 i = a >> 4 & 255, t = s->cpu.itag[i]; if (s->cpu.cacheCtl & 4) return (t & 15) | ((t ^ a) & 0x1FFFF000 ? 0 : 16); return s->cpu.icode[a >> 2 & 1023] >> (a & 3) * 8; }
  if (a < 0x800000) { s->cyc += 4; return part(s->ram + (a & 0x1FFFFF)); }
  if (a >= 0x1F800000 && a < 0x1F800400) { if (a0 >> 29 == 5) { fault = true; return 0; } return part(s->scratch + (a & 0x3FF)); }
  if (a >= 0x1F801000 && a < 0x1F802000) return ioR(a, size);
  if (a >= 0x1FC00000 && a < 0x1FC80000) { s->cyc += size * 6; return part(bios.data() + (a & 0x7FFFF)); }
  if (a >= 0x1F000000 && a < 0x1F800000) { s->cyc += size * 6; return size == 4 ? ~0u : size == 2 ? 0xFFFF : 0xFF; }
  if (a >= 0x1F802000 && a < 0x1F804000) { s->cyc += size == 1 ? 10 : size == 2 ? 25 : 55; if ((a & ~3u) == 0x1F802080) return 0x58534350 >> (a & 3) * 8; return size == 4 ? ~0u : size == 2 ? 0xFFFF : 0xFF; }
  if (a >= 0x1FA00000 && a < 0x1FC00000) { s->cyc += size + 5; return size == 4 ? ~0u : size == 2 ? 0xFFFF : 0xFF; }
  fault = true; return 0;
}
void Ps1::slowW(u32 a0, u32 v, int size) {
  u32 a = a0 & 0x1FFFFFFF; auto part = [&](u8* p) { if (size == 4) *(u32*)p = v; else if (size == 2) *(u16*)p = (u16)v; else *p = (u8)v; };
  if (a0 >= 0xC0000000) { if ((a0 & ~3u) == 0xFFFE0130) s->cpu.cacheCtl = v << (a0 & 3) * 8; else fault = true; return; }
  if (s->cpu.sr & 0x10000) {      // cache isolated: writes land in the instruction cache instead of memory. That's how programs empty it.
    u32 i = a >> 4 & 255; if (!(s->cpu.cacheCtl & 0x800)) return; for (u32 j = 0; j < 4; j++) ready[i * 4 + j] = 1; if (s->cpu.cacheCtl & 4) s->cpu.itag[i] = (a & 0x1FFFF000) | (v & 15); else { u32& w = s->cpu.icode[a >> 2 & 1023]; u32 k = (a & 3) * 8, m = size == 4 ? ~0u : (size == 2 ? 0xFFFFu : 0xFFu) << k; w = (w & ~m) | (v << k & m); } return;
  }
  if (a < 0x800000) { part(s->ram + (a & 0x1FFFFF)); return; } if (a >= 0x1F800000 && a < 0x1F800400) { if (a0 >> 29 == 5) { fault = true; return; } part(s->scratch + (a & 0x3FF)); return; }
  if (a >= 0x1F801000 && a < 0x1F802000) { ioW(a, v, size); return; } if (a >= 0x1F802000 && a < 0x1F804000) { if (tty && (a == 0x1F802023 || a == 0x1F802080)) tty((char)v); return; }
  if ((a >= 0x1FC00000 && a < 0x1FC80000) || (a >= 0x1F000000 && a < 0x1F800000) || (a >= 0x1FA00000 && a < 0x1FC00000)) return; fault = true;
}
void Ps1::run() {
  P1Cpu& c = s->cpu; Ps1State& S = *s; u32* const R = c.r; u8* const ram = S.ram;
  // these five change on nearly every instruction, so they're kept in registers and put back whenever other code might look at them
  s64 cyc = S.cyc; u32 pc = c.pc, npc = c.npc, dr = c.dr, dv = c.dv;
#define OUT { S.cyc = cyc; c.pc = pc; c.npc = npc; c.dr = dr; c.dv = dv; }
#define BACK { cyc = S.cyc; pc = c.pc; npc = c.npc; }
#define CALL(x) { OUT x; BACK }
#define RS (op >> 21 & 31)
#define RT (op >> 16 & 31)
#define RD (op >> 11 & 31)
#define SA (op >> 6 & 31)
#define SIMM ((u32)(s32)(s16)op)
#define UIMM (op & 0xFFFF)
#define SET(n, v) { u32 n_ = (n), v_ = (v); R[n_] = v_; if (pr == n_) pr = 0; }
#define LOAD(n, v) { u32 n_ = (n), v_ = (v); if (pr == n_) pr = 0; dr = n_; dv = v_; }
#define TRAP(code) { R[pr] = pv; R[0] = 0; dr = 0; CALL(exception(code, cur)) continue; }
#define FAULT(code) if (__builtin_expect(fault, 0)) { fault = false; TRAP(code) }
#define BADA(code, a) { c.bada = a; TRAP(code) }
#define BRANCH(cond) { bool t_ = (cond); c.bd = 1; c.brPc = cur; c.bt = t_; if (t_) npc = pc + (SIMM << 2); goto done; }
#define RAMOK(a) (((a) & 0x1FFFFFFF) < 0x800000 && (a) < 0xC0000000)
  for (;;) {
    if (__builtin_expect(cyc >= S.evAt, 0)) {
      OUT events(); BACK if (frameDone) return;
      if ((c.cause & c.sr & 0xFF00) && (c.sr & 1)) { // a GTE command about to run still runs, and the handler skips it on the way back
        if (!(pc & 3) && RAMOK(pc)) { u32 o = *(u32*)(ram + (pc & 0x1FFFFC)); if (o >> 25 == 0x25 && (c.sr & 0x40000000)) CALL(gteOp(o)) }
        R[dr] = dv; R[0] = 0; dr = 0; CALL(exception(X_INT, pc)) continue; }
    }
    u32 cur = pc, op, pr = dr, pv = dv; dr = 0;
        { u32 k = cur >> 2 & 1023; if (__builtin_expect(ready[k] == cur, 1)) op = c.icode[k]; else {
        if (__builtin_expect((cur & 0x1FFFFFEF) == 0xA0, 0) && tty && R[9] == ((cur & 0x10) ? 0x3Du : 0x3Cu)) tty((char)R[4]);
        if (cur & 3) BADA(X_ADEL, cur) u32 i = k >> 2; if (!((c.itag[i] ^ cur) & 0x1FFFF000) && (c.itag[i] >> (k & 3) & 1) && cur < 0xA0000000) { op = c.icode[k]; if ((cur & 0x1FFFFFEF) != 0xA0) ready[k] = cur; } else { CALL(op = fetchMiss(cur)) FAULT(X_IBE) } } }
    cyc++; pc = npc; npc += 4;
    switch (op >> 26) {
    case 0: switch (op & 63) {
      case 0: SET(RD, R[RT] << SA) break;
      case 2: SET(RD, R[RT] >> SA) break;
      case 3: SET(RD, (s32)R[RT] >> SA) break;
      case 4: SET(RD, R[RT] << (R[RS] & 31)) break;
      case 6: SET(RD, R[RT] >> (R[RS] & 31)) break;
      case 7: SET(RD, (s32)R[RT] >> (R[RS] & 31)) break;
      case 8: { u32 t = R[RS]; npc = t; c.bd = c.bt = 1; c.brPc = cur; goto done; }
      case 9: { u32 t = R[RS]; SET(RD, npc) npc = t; c.bd = c.bt = 1; c.brPc = cur; goto done; }
      case 12: TRAP(X_SYS)
      case 13: TRAP(X_BP)
      case 16: if (cyc < c.mdEnd) cyc = c.mdEnd; SET(RD, c.hi) break;
      case 17: c.hi = R[RS]; break;
      case 18: if (cyc < c.mdEnd) cyc = c.mdEnd; SET(RD, c.lo) break;
      case 19: c.lo = R[RS]; break;
      case 24: { s32 a = (s32)R[RS]; s64 v = (s64)a * (s32)R[RT]; c.lo = (u32)v; c.hi = (u32)(v >> 32); u32 m = a < 0 ? ~(u32)a : (u32)a; c.mdEnd = cyc + (m < 0x800 ? 6 : m < 0x100000 ? 9 : 13); break; }
      case 25: { u32 m = R[RS]; u64 v = (u64)m * R[RT]; c.lo = (u32)v; c.hi = (u32)(v >> 32); c.mdEnd = cyc + (m < 0x800 ? 6 : m < 0x100000 ? 9 : 13); break; }
      case 26: { s32 n = (s32)R[RS], d = (s32)R[RT]; if (!d) { c.lo = n < 0 ? 1 : ~0u; c.hi = (u32)n; } else if (n == INT32_MIN && d == -1) { c.lo = 0x80000000u; c.hi = 0; } else { c.lo = (u32)(n / d); c.hi = (u32)(n % d); } c.mdEnd = cyc + 36; break; }
      case 27: { u32 n = R[RS], d = R[RT]; if (!d) { c.lo = ~0u; c.hi = n; } else { c.lo = n / d; c.hi = n % d; } c.mdEnd = cyc + 36; break; }
      case 32: { u32 a = R[RS], b = R[RT], v = a + b; if (~(a ^ b) & (a ^ v) & 0x80000000u) TRAP(X_OV) SET(RD, v) break; }
      case 33: SET(RD, R[RS] + R[RT]) break;
      case 34: { u32 a = R[RS], b = R[RT], v = a - b; if ((a ^ b) & (a ^ v) & 0x80000000u) TRAP(X_OV) SET(RD, v) break; }
      case 35: SET(RD, R[RS] - R[RT]) break;
      case 36: SET(RD, R[RS] & R[RT]) break;
      case 37: SET(RD, R[RS] | R[RT]) break;
      case 38: SET(RD, R[RS] ^ R[RT]) break;
      case 39: SET(RD, ~(R[RS] | R[RT])) break;
      case 42: SET(RD, (s32)R[RS] < (s32)R[RT]) break;
      case 43: SET(RD, R[RS] < R[RT]) break;
      default: TRAP(X_RI)
      } break;
    case 1: { s32 v = (s32)R[RS]; bool ge = RT & 1; if ((RT & 0x1E) == 0x10) SET(31, npc) BRANCH((v < 0) != ge) }
    case 2: npc = (pc & 0xF0000000) | (op << 6 >> 4); c.bd = c.bt = 1; c.brPc = cur; goto done;
    case 3: SET(31, npc) npc = (pc & 0xF0000000) | (op << 6 >> 4); c.bd = c.bt = 1; c.brPc = cur; goto done;
    case 4: BRANCH(R[RS] == R[RT])
    case 5: BRANCH(R[RS] != R[RT])
    case 6: BRANCH((s32)R[RS] <= 0)
    case 7: BRANCH((s32)R[RS] > 0)
    case 8: { u32 a = R[RS], b = SIMM, v = a + b; if (~(a ^ b) & (a ^ v) & 0x80000000u) TRAP(X_OV) SET(RT, v) break; }
    case 9: SET(RT, R[RS] + SIMM) break;
    case 10: SET(RT, (s32)R[RS] < (s32)SIMM) break;
    case 11: SET(RT, R[RS] < SIMM) break;
    case 12: SET(RT, R[RS] & UIMM) break;
    case 13: SET(RT, R[RS] | UIMM) break;
    case 14: SET(RT, R[RS] ^ UIMM) break;
    case 15: SET(RT, op << 16) break;
    case 16: {      // system control
      if (!(c.sr & 0x10000000) && (c.sr & 2)) { R[pr] = pv; R[0] = 0; CALL(exception(X_CPU, cur, 0)) continue; }
      if (op & 0x2000000) { if ((op & 63) == 16) { c.sr = (c.sr & ~15u) | (c.sr >> 2 & 15); CALL(kick()) } else if ((op & 63) == 1 || (op & 63) == 2 || (op & 63) == 6 || (op & 63) == 8) TRAP(X_RI) break; }
      switch (RS) {
      case 0: { u32 v; switch (RD) { case 3: v = c.c0[3]; break; case 5: v = c.c0[5]; break; case 6: v = c.tar; break; case 7: v = c.c0[7]; break; case 8: v = c.bada; break; case 9: v = c.c0[9]; break; case 11: v = c.c0[11]; break; case 12: v = c.sr; break; case 13: v = c.cause; break; case 14: v = c.epc; break; case 15: v = 2; break; case 0: case 1: case 2: case 4: case 10: TRAP(X_RI) default: v = 0; } LOAD(RT, v) break; }
      case 4: { u32 v = R[RT]; switch (RD) { case 3: case 5: case 9: case 11: c.c0[RD] = v; break; case 7: c.c0[7] = v & 0xFF80F03F; break; case 12: c.sr = v & 0xF04FFF3F; CALL(kick()) break; case 13: c.cause = (c.cause & ~0x300u) | (v & 0x300); CALL(kick()) break; } break; }
      case 2: case 6: break;
      case 8: if (!(c.sr & 0x10000000)) { R[pr] = pv; R[0] = 0; CALL(exception(X_CPU, cur, 0)) continue; } BRANCH(!(RT & 1))
      default: TRAP(X_RI) } break; }
    case 17: case 19: if (!(c.sr >> (op >> 26 & 3) & 0x10000000)) { R[pr] = pv; R[0] = 0; CALL(exception(X_CPU, cur, op >> 26 & 3)) continue; } if (!(op & 0x2000000) && RS == 8) BRANCH(!(RT & 1)) break;
    case 18: {
      if (!(c.sr & 0x40000000)) { R[pr] = pv; R[0] = 0; CALL(exception(X_CPU, cur, 2)) continue; } if (cyc < c.gteEnd) cyc = c.gteEnd;
      if (op & 0x2000000) { CALL(gteOp(op)) break; }
      switch (RS) { case 0: LOAD(RT, gteR(RD)) break; case 2: LOAD(RT, gteCtlR(RD)) break; case 4: gteW(RD, R[RT]); break; case 6: gteCtl(RD, R[RT]); break; case 8: BRANCH(RT & 1 ? false : true) } break; }
    case 32: { u32 a = R[RS] + SIMM, v; if (__builtin_expect(RAMOK(a) && !(c.sr & 0x10000), 1)) { v = ram[a & 0x1FFFFF]; cyc += 4; } else { CALL(v = slowR(a, 1)) FAULT(X_DBE) } LOAD(RT, (u32)(s32)(s8)v) break; }
    case 36: { u32 a = R[RS] + SIMM, v; if (__builtin_expect(RAMOK(a) && !(c.sr & 0x10000), 1)) { v = ram[a & 0x1FFFFF]; cyc += 4; } else { CALL(v = slowR(a, 1)) FAULT(X_DBE) } LOAD(RT, v & 255) break; }
    case 33: { u32 a = R[RS] + SIMM, v; if (a & 1) BADA(X_ADEL, a) if (__builtin_expect(RAMOK(a) && !(c.sr & 0x10000), 1)) { v = *(u16*)(ram + (a & 0x1FFFFF)); cyc += 4; } else { CALL(v = slowR(a, 2)) FAULT(X_DBE) } LOAD(RT, (u32)(s32)(s16)v) break; }
    case 37: { u32 a = R[RS] + SIMM, v; if (a & 1) BADA(X_ADEL, a) if (__builtin_expect(RAMOK(a) && !(c.sr & 0x10000), 1)) { v = *(u16*)(ram + (a & 0x1FFFFF)); cyc += 4; } else { CALL(v = slowR(a, 2)) FAULT(X_DBE) } LOAD(RT, v & 0xFFFF) break; }
    case 35: { u32 a = R[RS] + SIMM, v; if (a & 3) BADA(X_ADEL, a) if (__builtin_expect(RAMOK(a) && !(c.sr & 0x10000), 1)) { v = *(u32*)(ram + (a & 0x1FFFFF)); cyc += 4; } else { CALL(v = slowR(a, 4)) FAULT(X_DBE) } LOAD(RT, v) break; }
    case 34: { u32 a = R[RS] + SIMM, m, o = pr == RT ? pv : R[RT]; CALL(m = slowR(a & ~3u, 4)) FAULT(X_DBE) u32 k = (a & 3) * 8; LOAD(RT, (o & (0x00FFFFFFu >> k)) | m << (24 - k)) break; }
    case 38: { u32 a = R[RS] + SIMM, m, o = pr == RT ? pv : R[RT]; CALL(m = slowR(a & ~3u, 4)) FAULT(X_DBE) u32 k = (a & 3) * 8; LOAD(RT, (o & (k ? ~0u << (32 - k) : 0)) | m >> k) break; }
    case 40: { u32 a = R[RS] + SIMM; if (__builtin_expect(RAMOK(a) && !(c.sr & 0x10000), 1)) ram[a & 0x1FFFFF] = (u8)R[RT]; else { CALL(slowW(a, R[RT], 1)) FAULT(X_DBE) } break; }
    case 41: { u32 a = R[RS] + SIMM; if (a & 1) BADA(X_ADES, a) if (__builtin_expect(RAMOK(a) && !(c.sr & 0x10000), 1)) *(u16*)(ram + (a & 0x1FFFFF)) = (u16)R[RT]; else { CALL(slowW(a, R[RT], 2)) FAULT(X_DBE) } break; }
    case 43: { u32 a = R[RS] + SIMM; if (a & 3) BADA(X_ADES, a) if (__builtin_expect(RAMOK(a) && !(c.sr & 0x10000), 1)) *(u32*)(ram + (a & 0x1FFFFF)) = R[RT]; else { CALL(slowW(a, R[RT], 4)) FAULT(X_DBE) } break; }
    case 42: { u32 a = R[RS] + SIMM, k = (a & 3) * 8, v = R[RT]; if (c.sr & 0x10000) break; if (RAMOK(a)) { u32& m = ramW(a); m = (m & (k == 24 ? 0 : 0xFFFFFF00u << k)) | v >> (24 - k); } else { u32 m; CALL(m = slowR(a & ~3u, 4)) FAULT(X_DBE) CALL(slowW(a & ~3u, (m & (k == 24 ? 0 : 0xFFFFFF00u << k)) | v >> (24 - k), 4)) FAULT(X_DBE) } break; }
    case 46: { u32 a = R[RS] + SIMM, k = (a & 3) * 8, v = R[RT]; if (c.sr & 0x10000) break; if (RAMOK(a)) { u32& m = ramW(a); m = (m & (k ? ~0u >> (32 - k) : 0)) | v << k; } else { u32 m; CALL(m = slowR(a & ~3u, 4)) FAULT(X_DBE) slowW(a & ~3u, (m & (k ? ~0u >> (32 - k) : 0)) | v << k, 4); FAULT(X_DBE) } break; }
    case 48: case 49: case 51: case 56: case 57: case 59: { u32 z = op >> 26 & 3; if (!(c.sr >> z & 0x10000000) && !(z == 0 && !(c.sr & 2))) { R[pr] = pv; R[0] = 0; CALL(exception(X_CPU, cur, z)) continue; } u32 a = R[RS] + SIMM; if (a & 3) BADA(op >> 29 == 7 ? X_ADES : X_ADEL, a) if (op >> 29 == 7) CALL(slowW(a, z ? 0 : R[RT], 4)) else CALL(slowR(a, 4)) FAULT(X_DBE) break; }
    case 50: { if (!(c.sr & 0x40000000)) { R[pr] = pv; R[0] = 0; CALL(exception(X_CPU, cur, 2)) continue; } u32 a = R[RS] + SIMM; if (a & 3) BADA(X_ADEL, a) if (cyc < c.gteEnd) cyc = c.gteEnd; u32 v; CALL(v = slowR(a, 4)) FAULT(X_DBE) gteW(RT, v); break; }
    case 58: { if (!(c.sr & 0x40000000)) { R[pr] = pv; R[0] = 0; CALL(exception(X_CPU, cur, 2)) continue; } u32 a = R[RS] + SIMM; if (a & 3) BADA(X_ADES, a) if (cyc < c.gteEnd) cyc = c.gteEnd; CALL(slowW(a, gteR(RT), 4)) FAULT(X_DBE) break; }
    default: TRAP(X_RI)
    }
    c.bd = c.bt = 0;
  done:
    R[pr] = pv; R[0] = 0;
  }
}
