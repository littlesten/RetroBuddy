// ARM7TDMI processor and the BIOS functions games call, carried out directly.
#include "gba.h"
#include <cmath>
#include <cstring>
static inline u32 ror(u32 v, u32 n) { n &= 31; return n ? v >> n | v << (32 - n) : v; }
#define R s.r
#define T_ (s.cpsr & 0x20)
int Gba::bankOf(u32 m) { switch (m & 31) { case 0x11: return 1; case 0x12: return 2; case 0x13: return 3; case 0x17: return 4; case 0x1B: return 5; default: return 0; } }
void Gba::setMode(u32 m) {
  int o = bankOf(s.cpsr), n = bankOf(m); if (o != n) {
    s.bank[o][0] = R[13]; s.bank[o][1] = R[14]; s.bank[o][2] = s.spsr;
    if (o == 1) for (int i = 0; i < 5; i++) { s.fiqHi[i] = R[8 + i]; R[8 + i] = s.usrHi[i]; } if (n == 1) for (int i = 0; i < 5; i++) { s.usrHi[i] = R[8 + i]; R[8 + i] = s.fiqHi[i]; }
    R[13] = s.bank[n][0]; R[14] = s.bank[n][1]; s.spsr = s.bank[n][2];
  }
  s.cpsr = (s.cpsr & ~31u) | (m & 31) | 16;
}
void Gba::setCpsr(u32 v) { setMode(v); s.cpsr = v | 16; }
bool Gba::cond(u32 c) const {
  bool n = s.cpsr >> 31, z = s.cpsr >> 30 & 1, k = s.cpsr >> 29 & 1, v = s.cpsr >> 28 & 1;
  switch (c) { case 0: return z; case 1: return !z; case 2: return k; case 3: return !k; case 4: return n; case 5: return !n; case 6: return v; case 7: return !v; case 8: return k && !z; case 9: return !k || z; case 10: return n == v; case 11: return n != v; case 12: return !z && n == v; case 13: return z || n != v; case 14: return true; default: return false; }
}
void Gba::flush() { s.seq = 0; s.prefetch = 0; if (T_) { u32 a = R[15] &= ~1u; s.pipe[0] = fetch16(a, false); s.pipe[1] = fetch16(a + 2, true); R[15] = a + 4; } else { u32 a = R[15] &= ~3u; s.pipe[0] = fetch32(a, false); s.pipe[1] = fetch32(a + 4, true); R[15] = a + 8; } s.seq = 1; branched = true; }
void Gba::irq() { u32 lr = T_ ? R[15] : R[15] - 4, c = s.cpsr; setMode(0x12); s.spsr = c; R[14] = lr; s.cpsr = (s.cpsr & ~0x20u) | 0x80; R[15] = 0x18; flush(); }
void Gba::run() {
  while (!s.frameDone) {
    if (cyc >= s.evLeft) { sync(); continue; }
    if (s.halted) { if (s.ie & s.iff) s.halted = 0; else { cyc = s.evLeft; continue; } }
    if (irqLine && !(s.cpsr & 0x80)) irq();
    branched = false;
    u32 op = s.pipe[0]; s.pipe[0] = s.pipe[1]; if (T_) { s.pipe[1] = fetch16(R[15], true); thumb(op); if (!branched) R[15] += 2; }
    else { s.pipe[1] = fetch32(R[15], true); if (op >> 28 == 14 || cond(op >> 28)) arm(op); if (!branched) R[15] += 4; }
  }
}
// c goes in as the current carry and comes out as the shifter's
u32 Gba::shift(int t, u32 v, u32 n, bool imm, u32& c) {
  if (imm && !n) { if (t == 0) return v; if (t == 3) { u32 o = v & 1; v = v >> 1 | c << 31; c = o; return v; } n = 32; } if (!n) return v;
  switch (t) {
    case 0: if (n < 32) { c = v >> (32 - n) & 1; return v << n; } c = n == 32 ? v & 1 : 0; return 0;
    case 1: if (n < 32) { c = v >> (n - 1) & 1; return v >> n; } c = n == 32 ? v >> 31 : 0; return 0;
    case 2: if (n < 32) { c = v >> (n - 1) & 1; return (s32)v >> n; } c = v >> 31; return (s32)v >> 31;
    default: n &= 31; if (!n) { c = v >> 31; return v; } c = v >> (n - 1) & 1; return ror(v, n);
  }
}
u32 Gba::alu(int op, u32 a, u32 b, bool S, u32 sc) {
  u32 k = s.cpsr >> 29 & 1, r = 0, c = sc, v = s.cpsr >> 28 & 1; bool logic = false; auto add = [&](u32 x, u32 y, u32 i) { u64 t = (u64)x + y + i; r = (u32)t; c = t >> 32; v = (~(x ^ y) & (x ^ r)) >> 31; };
  switch (op) { case 0: case 8: r = a & b; logic = true; break; case 1: case 9: r = a ^ b; logic = true; break; case 2: case 10: add(a, ~b, 1); break; case 3: add(b, ~a, 1); break; case 4: case 11: add(a, b, 0); break; case 5: add(a, b, k); break; case 6: add(a, ~b, k); break; case 7: add(b, ~a, k); break; case 12: r = a | b; logic = true; break; case 13: r = b; logic = true; break; case 14: r = a & ~b; logic = true; break; case 15: r = ~b; logic = true; break; }
  (void)logic; if (S) s.cpsr = (s.cpsr & 0x0FFFFFFF) | (r & 0x80000000) | (r ? 0 : 0x40000000) | c << 29 | v << 28; return r;
}
static int mulCyc(u32 v, bool sgn) { if (sgn && (s32)v < 0) v = ~v; return !(v >> 8) ? 1 : !(v >> 16) ? 2 : !(v >> 24) ? 3 : 4; }
void Gba::arm(u32 op) {
  u32 rn = op >> 16 & 15, rd = op >> 12 & 15, rm = op & 15, C = s.cpsr >> 29 & 1; auto idle = [&](int n) { cost(0, 0, true); cyc += n - 0; if (prefOn) s.prefetch += n; };
  switch (op >> 25 & 7) {
    case 0:
      if ((op & 0x0FFFFFF0) == 0x012FFF10) { u32 a = R[rm]; s.cpsr = (s.cpsr & ~0x20u) | (a & 1) << 5; R[15] = a; flush(); return; }
      if ((op & 0x90) == 0x90) {
        int k = op >> 5 & 3;
        if (!k) {
          if (!(op & 0x01000000)) {
            u32 rs = R[op >> 8 & 15]; bool S = op >> 20 & 1;
            if (!(op & 0x00800000)) { u32 r = R[rm] * rs; idle(mulCyc(rs, true) + (op >> 21 & 1)); if (op >> 21 & 1) r += R[rd]; R[rn] = r; if (S) nz(r); }
            else { u64 r = op >> 22 & 1 ? (u64)((s64)(s32)R[rm] * (s32)rs) : (u64)R[rm] * rs; idle(mulCyc(rs, op >> 22 & 1) + 1 + (op >> 21 & 1)); if (op >> 21 & 1) r += (u64)R[rn] << 32 | R[rd]; R[rd] = (u32)r; R[rn] = r >> 32; if (S) s.cpsr = (s.cpsr & 0x3FFFFFFF) | (r >> 63 ? 0x80000000 : 0) | (r ? 0 : 0x40000000); }
          } else { u32 a = R[rn], v = R[rm]; if (op >> 22 & 1) { u32 t = rd8(a); wr8(a, v); R[rd] = t; } else { u32 t = ror(rd32(a), (a & 3) * 8); wr32(a, v); R[rd] = t; } idle(1); if (rd == 15) flush(); }
          return;
        }
        u32 o = op >> 22 & 1 ? (op >> 4 & 0xF0) | rm : R[rm], a = R[rn]; bool P = op >> 24 & 1, U = op >> 23 & 1, W = op >> 21 & 1, L = op >> 20 & 1; u32 e = U ? a + o : a - o; u32 ad = P ? e : a;
        if (L) { u32 v; if (k == 1) v = ror(rd16(ad), (ad & 1) * 8); else if (k == 2) v = (s32)(s8)rd8(ad); else v = ad & 1 ? (s32)(s8)rd8(ad) : (s32)(s16)rd16(ad); idle(1); if (!P || W) R[rn] = e; R[rd] = v; if (rd == 15) flush(); }
        else { if (k == 1) wr16(ad, R[rd] + (rd == 15 ? 4 : 0)); if (!P || W) { R[rn] = e; if (rn == 15) flush(); } }
        return;
      }
      if ((op & 0x01900000) == 0x01000000) {      // status register moves
        if (op & 0x00200000) { u32 v = R[rm], m = (op >> 16 & 1 ? 0xFFu : 0) | (op >> 19 & 1 ? 0xFF000000u : 0); if (op & 0x00400000) { if (bankOf(s.cpsr)) s.spsr = (s.spsr & ~m) | (v & m); } else { if ((s.cpsr & 31) == 16) m &= 0xFF000000; m &= ~0x20u; setCpsr((s.cpsr & ~m) | (v & m)); } }
        else R[rd] = op & 0x00400000 ? (bankOf(s.cpsr) ? s.spsr : s.cpsr) : s.cpsr;
        return;
      }
      [[fallthrough]];
    case 1: {
      if ((op & 0x03B00000) == 0x03200000) { u32 v = ror(op & 255, (op >> 8 & 15) * 2), m = (op >> 16 & 1 ? 0xFFu : 0) | (op >> 19 & 1 ? 0xFF000000u : 0); if (op & 0x00400000) { if (bankOf(s.cpsr)) s.spsr = (s.spsr & ~m) | (v & m); } else { if ((s.cpsr & 31) == 16) m &= 0xFF000000; m &= ~0x20u; setCpsr((s.cpsr & ~m) | (v & m)); } return; }
      u32 b, c = C, a = R[rn]; if (op >> 25 & 1) { int n = (op >> 8 & 15) * 2; b = ror(op & 255, n); if (n) c = b >> 31; }
      else if (op & 16) { u32 v = R[rm] + (rm == 15 ? 4 : 0); if (rn == 15) a += 4; b = shift(op >> 5 & 3, v, R[op >> 8 & 15] & 255, false, c); idle(1); } else b = shift(op >> 5 & 3, R[rm], op >> 7 & 31, true, c);
      int o = op >> 21 & 15; bool S = op >> 20 & 1; u32 r = alu(o, a, b, S && rd != 15, c); if (S && rd == 15) { u32 sp = s.spsr; bool has = bankOf(s.cpsr); if (has) setCpsr(sp); else if ((o & 12) == 8) alu(o, a, b, true, c); if (has) irqLine = s.ime && (s.ie & s.iff); }
      if ((o & 12) != 8) { R[rd] = r; if (rd == 15) flush(); } return; }
    case 2: case 3: {
      if ((op & 0x02000010) == 0x02000010) return;      // undefined
      u32 c = C, o = op >> 25 & 1 ? shift(op >> 5 & 3, R[rm], op >> 7 & 31, true, c) : op & 0xFFF, a = R[rn]; bool P = op >> 24 & 1, U = op >> 23 & 1, B = op >> 22 & 1, W = op >> 21 & 1; u32 e = U ? a + o : a - o, ad = P ? e : a;
      if (op >> 20 & 1) { u32 v = B ? rd8(ad) : ror(rd32(ad), (ad & 3) * 8); idle(1); if (!P || W) R[rn] = e; R[rd] = v; if (rd == 15) flush(); }
      else { u32 v = R[rd] + (rd == 15 ? 4 : 0); if (B) wr8(ad, v); else wr32(ad, v); if (!P || W) { R[rn] = e; if (rn == 15) flush(); } }
      return; }
    case 4: {
      u32 l = op & 0xFFFF, a = R[rn]; bool P = op >> 24 & 1, U = op >> 23 & 1, S = op >> 22 & 1, W = op >> 21 & 1, L = op >> 20 & 1; int n = __builtin_popcount(l); bool none = !l; if (none) { l = 0x8000; n = 16; }
      u32 lo = U ? a : a - n * 4, e = U ? a + n * 4 : lo; if (P == U) lo += 4; bool user = S && !(L && (l & 0x8000)); u32 m = s.cpsr; if (user) setMode(0x1F); bool first = true, q = false; bool baseIn = l >> rn & 1;
      if (L) { if (W) { if (user) { setCpsr(m); R[rn] = e; setMode(0x1F); } else R[rn] = e; } for (int i = 0; i < 16; i++) if (l >> i & 1) { R[i] = rd32(lo, q); q = true; lo += 4; } idle(1); if (user) setCpsr(m); if (l & 0x8000) { if (S) { if (bankOf(s.cpsr)) setCpsr(s.spsr); irqLine = s.ime && (s.ie & s.iff); } flush(); } }
      else { for (int i = 0; i < 16; i++) if (l >> i & 1) { u32 v = R[i] + (i == 15 ? 4 : 0); if (W && baseIn && i == (int)rn && !first) v = e; wr32(lo, v, q); q = true; lo += 4; first = false; } if (user) setCpsr(m); if (W) R[rn] = e; }
      return; }
    case 5: { u32 t = (s32)(op << 8) >> 6; if (op >> 24 & 1) R[14] = R[15] - 4; R[15] += t; flush(); return; }
    case 6: return;
    case 7: if (op >> 24 & 1) swi(op >> 16 & 255); return;
  }
}
void Gba::thumb(u16 op) {
  int d = op & 7, n = op >> 3 & 7; auto idle = [&](int k) { cyc += k; if (prefOn) s.prefetch += k; }; u32 C = s.cpsr >> 29 & 1;
  switch (op >> 12) {
    case 0: case 1: {
      int k = op >> 11 & 3; if (k < 3) { u32 c = C, r = shift(k, R[n], op >> 6 & 31, true, c); R[d] = r; nz(r); s.cpsr = (s.cpsr & ~0x20000000u) | c << 29; }
      else { u32 b = op & 0x400 ? op >> 6 & 7 : R[op >> 6 & 7]; R[d] = alu(op & 0x200 ? 2 : 4, R[n], b, true, C); } return; }
    case 2: case 3: { int r = op >> 8 & 7; u32 b = op & 255; switch (op >> 11 & 3) { case 0: R[r] = alu(13, 0, b, true, C); break; case 1: alu(10, R[r], b, true, C); break; case 2: R[r] = alu(4, R[r], b, true, C); break; default: R[r] = alu(2, R[r], b, true, C); } return; }
    case 4:
      if (op & 0x800) { u32 a = (R[15] & ~2u) + (op & 255) * 4; R[op >> 8 & 7] = rd32(a); idle(1); return; }
      if (op & 0x400) {
        int h = (op >> 4 & 8) | d, m = op >> 3 & 15; switch (op >> 8 & 3) { case 0: R[h] += R[m]; if (h == 15) flush(); break; case 1: alu(10, R[h], R[m], true, C); break; case 2: R[h] = R[m]; if (h == 15) flush(); break; default: { u32 a = R[m]; s.cpsr = (s.cpsr & ~0x20u) | (a & 1) << 5; R[15] = a; flush(); } } return; }
      { u32 a = R[d], b = R[n]; switch (op >> 6 & 15) {
        case 0: R[d] = alu(0, a, b, true, C); break; case 1: R[d] = alu(1, a, b, true, C); break;
        case 2: case 3: case 4: case 7: { int k = (op >> 6 & 15) == 7 ? 3 : (op >> 6 & 15) - 2; u32 c = C, r = shift(k, a, b & 255, false, c); idle(1); R[d] = r; nz(r); s.cpsr = (s.cpsr & ~0x20000000u) | c << 29; break; }
        case 5: R[d] = alu(5, a, b, true, C); break; case 6: R[d] = alu(6, a, b, true, C); break; case 8: alu(8, a, b, true, C); break; case 9: R[d] = alu(3, b, 0, true, C); break; case 10: alu(10, a, b, true, C); break; case 11: alu(11, a, b, true, C); break;
        case 12: R[d] = alu(12, a, b, true, C); break; case 13: idle(mulCyc(a, true)); R[d] = a * b; nz(R[d]); break; case 14: R[d] = alu(14, a, b, true, C); break; default: R[d] = alu(15, 0, b, true, C); } return; }
    case 5: {
      u32 a = R[n] + R[op >> 6 & 7]; switch (op >> 9 & 7) { case 0: wr32(a, R[d]); break; case 1: wr16(a, R[d]); break; case 2: wr8(a, R[d]); break; case 3: R[d] = (s32)(s8)rd8(a); idle(1); break; case 4: R[d] = ror(rd32(a), (a & 3) * 8); idle(1); break; case 5: R[d] = ror(rd16(a), (a & 1) * 8); idle(1); break; case 6: R[d] = rd8(a); idle(1); break; default: R[d] = a & 1 ? (s32)(s8)rd8(a) : (s32)(s16)rd16(a); idle(1); } return; }
    case 6: { u32 a = R[n] + (op >> 6 & 31) * 4; if (op & 0x800) { R[d] = ror(rd32(a), (a & 3) * 8); idle(1); } else wr32(a, R[d]); return; }
    case 7: { u32 a = R[n] + (op >> 6 & 31); if (op & 0x800) { R[d] = rd8(a); idle(1); } else wr8(a, R[d]); return; }
    case 8: { u32 a = R[n] + (op >> 6 & 31) * 2; if (op & 0x800) { R[d] = ror(rd16(a), (a & 1) * 8); idle(1); } else wr16(a, R[d]); return; }
    case 9: { u32 a = R[13] + (op & 255) * 4; int r = op >> 8 & 7; if (op & 0x800) { R[r] = ror(rd32(a), (a & 3) * 8); idle(1); } else wr32(a, R[r]); return; }
    case 10: R[op >> 8 & 7] = (op & 0x800 ? R[13] : R[15] & ~2u) + (op & 255) * 4; return;
    case 11: {
      if ((op & 0xF00) == 0) { u32 o = (op & 127) * 4; R[13] += op & 128 ? -o : o; return; } if ((op & 0x600) != 0x400) return; u32 l = op & 255; bool x = op & 0x100, q = false;
      if (op & 0x800) { u32 a = R[13]; if (!l && !x) { R[15] = rd32(a); R[13] += 0x40; flush(); return; } for (int i = 0; i < 8; i++) if (l >> i & 1) { R[i] = rd32(a, q); q = true; a += 4; } if (x) { R[15] = rd32(a, q); a += 4; } R[13] = a; idle(1); if (x) flush(); }
      else { if (!l && !x) { R[13] -= 0x40; wr32(R[13], R[15] + 2); return; } u32 a = R[13] - (__builtin_popcount(l) + x) * 4; R[13] = a; for (int i = 0; i < 8; i++) if (l >> i & 1) { wr32(a, R[i], q); q = true; a += 4; } if (x) wr32(a, R[14], q); } return; }
    case 12: {
      int r = op >> 8 & 7; u32 l = op & 255, a = R[r]; bool q = false; if (!l) { if (op & 0x800) { R[15] = rd32(a); R[r] = a + 0x40; flush(); } else { wr32(a, R[15] + 2); R[r] = a + 0x40; } return; }
      u32 e = a + __builtin_popcount(l) * 4; if (op & 0x800) { for (int i = 0; i < 8; i++) if (l >> i & 1) { u32 v = rd32(a, q); R[i] = v; q = true; a += 4; } idle(1); if (!(l >> r & 1)) R[r] = e; }
      else { bool first = true; for (int i = 0; i < 8; i++) if (l >> i & 1) { wr32(a, i == r && !first ? e : R[i], q); q = true; first = false; a += 4; } R[r] = e; } return; }
    case 13: { int c = op >> 8 & 15; if (c == 15) { swi(op & 255); return; } if (c != 14 && cond(c)) { R[15] += (s32)(s8)op * 2; flush(); } return; }
    case 14: if (!(op & 0x800)) { R[15] += (s32)((u32)op << 21) >> 20; flush(); } return;
    default: if (!(op & 0x800)) R[14] = R[15] + ((s32)((u32)op << 21) >> 9); else { u32 t = R[14] + (op & 0x7FF) * 2; R[14] = (R[15] - 2) | 1; R[15] = t; flush(); } return;
  }
}
// ---------------------------------------------------------------- BIOS functions
static s32 bdiv(s32 a, s32 b) { return b ? (b == -1 ? (s32)(0u - (u32)a) : a / b) : (a < 0 ? -1 : 1); }
static u32 isqrt(u32 v) { u32 r = 0, b = 1u << 30; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return r; }
static s32 atan1(s32 i) { s32 a = -(i * i >> 14), b = (0xA9 * a >> 14) + 0x390; b = (b * a >> 14) + 0x91C; b = (b * a >> 14) + 0xFB6; b = (b * a >> 14) + 0x16AA; b = (b * a >> 14) + 0x2081; b = (b * a >> 14) + 0x3651; b = (b * a >> 14) + 0xA2F9; return i * b >> 16; }
static u16 atan2_(s32 x, s32 y) {
  if (!y) return x >= 0 ? 0 : 0x8000; if (!x) return y >= 0 ? 0x4000 : 0xC000;
  if (y >= 0) { if (x >= 0) { if (x >= y) return atan1((y << 14) / x); } else if (-x >= y) return atan1((y << 14) / x) + 0x8000; return 0x4000 - atan1((x << 14) / y); }
  if (x <= 0) { if (-x > -y) return atan1((y << 14) / x) + 0x8000; } else if (x >= -y) return atan1((y << 14) / x) + 0x10000; return 0xC000 - atan1((x << 14) / y);
}
void Gba::swiCpuSet(bool fast) {
  u32 a = R[0], b = R[1], c = R[2], n = c & 0x1FFFFF; bool fill = c >> 24 & 1, w = fast || (c >> 26 & 1); if (fast) n = (n + 7) & ~7u; if (!(a >> 25) && a < 0x02000000) return;
  if (w) { a &= ~3u; b &= ~3u; u32 v = fill ? rd32(a) : 0; while (n--) { if (!fill) { v = rd32(a, true); a += 4; } wr32(b, v, true); b += 4; if (cyc >= s.evLeft) sync(); } } else { a &= ~1u; b &= ~1u; u32 v = fill ? rd16(a) : 0; while (n--) { if (!fill) { v = rd16(a, true); a += 2; } wr16(b, v, true); b += 2; if (cyc >= s.evLeft) sync(); } }
}
namespace { struct Out { bool wide; u32 d; u16 h = 0; bool half = false; }; }
#define PUT(o, v) do { u8 q_ = (v); if (!(o).wide) wr8((o).d, q_); else if (!(o).half) (o).h = q_; else wr16((o).d & ~1u, (o).h | q_ << 8); (o).half = !(o).half; (o).d++; } while (0)
void Gba::lz77(bool w) {
  u32 a = R[0], h = rd32(a & ~3u), n = h >> 8; a += 4; Out o{w, R[1]}; std::vector<u8> b; b.reserve(n);
  while (b.size() < n) { u8 f = rd8(a++); for (int i = 0; i < 8 && b.size() < n; i++, f <<= 1) if (f & 128) { u32 x = rd8(a) << 8 | rd8(a + 1); a += 2; u32 k = (x >> 12) + 3, dp = (x & 0xFFF) + 1; while (k-- && b.size() < n) { u8 v = b.size() >= dp ? b[b.size() - dp] : rd8(R[1] + b.size() - dp); b.push_back(v); PUT(o, v); } } else { u8 v = rd8(a++); b.push_back(v); PUT(o, v); } if (cyc >= s.evLeft) sync(); }
}
void Gba::rl(bool w) { u32 a = R[0], n = rd32(a & ~3u) >> 8; a += 4; Out o{w, R[1]}; while (n) { u8 f = rd8(a++); u32 k = (f & 127) + (f & 128 ? 3 : 1); if (f & 128) { u8 v = rd8(a++); while (k-- && n) { PUT(o, v); n--; } } else while (k-- && n) { u8 v = rd8(a++); PUT(o, v); n--; } } if (w && o.half) wr16(o.d & ~1u, o.h); }
void Gba::huff() {
  u32 a = R[0] & ~3u, h = rd32(a), n = h >> 8, bits = h & 15, tree = a + 4, root = tree + 1, src = tree + (rd8(tree) + 1) * 2, d = R[1], node = root, w = 0; int k = 0; if (bits != 4 && bits != 8) return;
  while (n) { u32 v = rd32(src); src += 4; for (int i = 31; i >= 0 && n; i--) { u8 x = rd8(node); int b = v >> i & 1; node = (node & ~1u) + (x & 63) * 2 + 2 + b; if (x & (b ? 64 : 128)) { w |= (rd8(node) & ((1 << bits) - 1)) << k; k += bits; node = root; if (k == 32) { wr32(d, w); d += 4; w = 0; k = 0; n = n > 4 ? n - 4 : 0; } } } if (cyc >= s.evLeft) sync(); }
}
void Gba::bitUnpack() { u32 a = R[0], d = R[1] & ~3u, p = R[2], n = rd16(p), sb = rd8(p + 2), db = rd8(p + 3), of = rd32(p + 4), w = 0; int k = 0; if (!sb || !db) return; while (n--) { u8 v = rd8(a++); for (u32 i = 0; i < 8; i += sb) { u32 x = v >> i & ((1 << sb) - 1); if (x || of >> 31) x += of & 0x7FFFFFFF; w |= x << k; k += db; if (k >= 32) { wr32(d, w); d += 4; w = 0; k = 0; } } } }
void Gba::diff(int m) { u32 a = R[0], n = rd32(a & ~3u) >> 8, d = R[1]; a += 4; if (m == 0x18) { u16 v = 0; for (; n >= 2; n -= 2) { v += rd16(a); a += 2; wr16(d, v); d += 2; } } else { Out o{m == 0x17, d}; u8 v = 0; while (n--) { v += rd8(a++); PUT(o, v); } } }
void Gba::swi(int n) {
  cyc += 30; s.biosLatch = 0xE3A02004;
  switch (n) {
    case 0x00: { u8 f = s.iwram[0x7FFA]; memset(s.iwram + 0x7E00, 0, 0x200); setMode(0x13); R[13] = 0x03007FE0; R[14] = 0; s.spsr = 0; setMode(0x12); R[13] = 0x03007FA0; R[14] = 0; s.spsr = 0; setMode(0x1F); R[13] = 0x03007F00; for (int i = 0; i < 13; i++) R[i] = 0; s.cpsr = 0x1F; R[14] = R[15] = f ? 0x02000000 : 0x08000000; flush(); break; }
    case 0x01: { u32 f = R[0]; if (f & 1) memset(s.ewram, 0, sizeof s.ewram); if (f & 2) memset(s.iwram, 0, 0x7E00); if (f & 4) memset(s.pal, 0, sizeof s.pal); if (f & 8) memset(s.vram, 0, sizeof s.vram); if (f & 16) memset(s.oam, 0, sizeof s.oam); if (f & 128) { for (u32 a = 0; a < 0x60; a += 2) if (a != 4 && a != 6) ioW(a, a == 0 ? 0x80 : 0, 0xFFFF); for (int i = 0; i < 4; i++) { ioW(0xB0 + i * 12 + 10, 0, 0xFFFF); ioW(0x102 + i * 4, 0, 0xFFFF); } ioW(0x20, 0x100, 0xFFFF); ioW(0x26, 0x100, 0xFFFF); ioW(0x30, 0x100, 0xFFFF); ioW(0x36, 0x100, 0xFFFF); } if (f & 64) { ioW(0x84, 0, 0xFFFF); ioW(0x84, 0x80, 0xFFFF); ioW(0x88, 0x200, 0xFFFF); } break; }
    case 0x02: s.halted = 1; break; case 0x03: s.halted = 1; break;
    case 0x05: R[0] = 1; R[1] = 1; [[fallthrough]];
    case 0x04: {      // wait for an interrupt: this instruction is simply run again each time one has been handled
      u16* fl = (u16*)&s.iwram[0x7FF8]; if (!s.inWait) { s.waitMask = R[1]; s.inWait = 1; if (R[0]) *fl &= ~s.waitMask; ioW(0x208, 1, 0xFFFF); s.cpsr &= ~0x80u; }
      if (*fl & s.waitMask) { *fl &= ~s.waitMask; s.inWait = 0; R[0] = 0; } else { s.halted = 1; R[15] -= T_ ? 4 : 8; int c = cyc; flush(); cyc = c; } break; }
    case 0x06: case 0x07: { s32 a = R[n == 6 ? 0 : 1], b = R[n == 6 ? 1 : 0], q = bdiv(a, b); R[0] = q; R[1] = b ? (u32)a - (u32)q * (u32)b : (u32)a; R[3] = q < 0 ? 0u - (u32)q : q; cyc += 40; break; }
    case 0x08: R[0] = isqrt(R[0]); cyc += 60; break; case 0x09: R[0] = atan1((s32)R[0]); break; case 0x0A: R[0] = atan2_((s16)R[0], (s16)R[1]); R[3] = 0x170; break;
    case 0x0B: swiCpuSet(false); break; case 0x0C: swiCpuSet(true); break; case 0x0D: R[0] = 0xBAAE187F; break;
    case 0x0E: { u32 a = R[0], d = R[1], c = R[2]; while (c--) { double ox = (s32)rd32(a) / 256.0, oy = (s32)rd32(a + 4) / 256.0, cx = (s16)rd16(a + 8), cy = (s16)rd16(a + 10), sx = (s16)rd16(a + 12) / 256.0, sy = (s16)rd16(a + 14) / 256.0, t = (rd16(a + 16) >> 8) / 128.0 * 3.14159265358979323846; a += 20; double A = cos(t) * sx, B = sin(t) * sx, Cc = sin(t) * sy, D = cos(t) * sy; wr16(d, (s32)(A * 256)); wr16(d + 2, (s32)(-B * 256)); wr16(d + 4, (s32)(Cc * 256)); wr16(d + 6, (s32)(D * 256)); wr32(d + 8, (s32)((ox - (A * cx - B * cy)) * 256)); wr32(d + 12, (s32)((oy - (Cc * cx + D * cy)) * 256)); d += 16; } break; }
    case 0x0F: { u32 a = R[0], d = R[1], c = R[2], o = R[3]; while (c--) { double sx = (s16)rd16(a) / 256.0, sy = (s16)rd16(a + 2) / 256.0, t = (rd16(a + 4) >> 8) / 128.0 * 3.14159265358979323846; a += 8; wr16(d, (s32)(cos(t) * sx * 256)); wr16(d + o, (s32)(-sin(t) * sx * 256)); wr16(d + o * 2, (s32)(sin(t) * sy * 256)); wr16(d + o * 3, (s32)(cos(t) * sy * 256)); d += o * 4; } break; }
    case 0x10: bitUnpack(); break; case 0x11: lz77(false); break; case 0x12: lz77(true); break; case 0x13: huff(); break; case 0x14: rl(false); break; case 0x15: rl(true); break; case 0x16: case 0x17: case 0x18: diff(n); break;
    case 0x19: ioW(0x88, (ioR(0x88) & 0xFC00) | (R[0] ? 0x200 : 0), 0xFFFF); break;
    case 0x1F: R[0] = (u32)(rd32(R[0] + 4) / pow(2.0, (180 - (s32)(R[1] & 255) - (s32)(R[2] & 255) / 256.0) / 12.0)); break;
    case 0x25: R[0] = 1; break;
  }
}
