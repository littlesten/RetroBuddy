#include "m68k.h"
#define X_ (s.sr >> 4 & 1)
static const u32 MASK[] = {0xFF, 0xFFFF, 0xFFFFFFFF}, MSB[] = {0x80, 0x8000, 0x80000000}; static const int BY[] = {1, 2, 4};
static inline u32 sx(u32 v, int z) { return z == 0 ? (u32)(s32)(s8)v : z == 1 ? (u32)(s32)(s16)v : v; }
#define FL(x, n, z, v, c) (s.sr = (s.sr & 0xFFE0) | (x) << 4 | (n) << 3 | (z) << 2 | (v) << 1 | (c))
void M68k::setSr(u16 v) { v &= 0xA71F; if ((v ^ s.sr) & 0x2000) std::swap(s.a[7], s.osp); s.sr = v; }
void M68k::reset() { s = M68kState(); s.sr = 0x2700; s.a[7] = rl(0); s.pc = rl(4); cyc = 0; }
void M68k::trap(int vec, int extra) { u16 o = s.sr; setSr((s.sr | 0x2000) & 0x7FFF); push32(s.pc); s.a[7] -= 2; ww(s.a[7], o); s.pc = rl(vec * 4); cyc += extra; }
bool M68k::cc(int c) const { bool C = s.sr & 1, V = s.sr & 2, Z = s.sr & 4, N = s.sr & 8; switch (c) { case 0: return true; case 1: return false; case 2: return !C && !Z; case 3: return C || Z; case 4: return !C; case 5: return C; case 6: return !Z; case 7: return Z; case 8: return !V; case 9: return V; case 10: return !N; case 11: return N; case 12: return N == V; case 13: return N != V; case 14: return N == V && !Z; default: return Z || N != V; } }
u32 M68k::idx(u32 b) { u16 e = im(); u32 r = e & 0x8000 ? s.a[e >> 12 & 7] : s.d[e >> 12 & 7]; if (!(e & 0x800)) r = sx(r, 1); cyc += 2; return b + r + (s32)(s8)e; }
u32 M68k::ea(int m, int r, int z) {
  int n = z == 0 && r == 7 ? 2 : BY[z]; switch (m) { case 2: return s.a[r]; case 3: { u32 a = s.a[r]; s.a[r] += n; return a; } case 4: cyc += 2; return s.a[r] -= n; case 5: { u32 b = s.a[r]; return b + (s32)(s16)im(); } case 6: return idx(s.a[r]);
    default: switch (r) { case 0: return (s32)(s16)im(); case 1: return iml(); case 2: { u32 p = s.pc; return p + (s32)(s16)im(); } case 3: return idx(s.pc); default: { u32 p = s.pc; s.pc += z == 2 ? 4 : 2; return z == 0 ? p + 1 : p; } } }
}
u32 M68k::get(int m, int r, int z) { if (m == 0) return s.d[r] & MASK[z]; if (m == 1) return s.a[r] & MASK[z]; last = ea(m, r, z); return rd(last, z); }
void M68k::put(int m, int r, int z, u32 v) { if (m == 0) setReg(r, z, v); else wr(last, v & MASK[z], z); }
u32 M68k::add(u32 a, u32 b, int z, int x, bool k) { u64 t = (u64)a + b + x; u32 r = t & MASK[z], m = MSB[z]; bool c = t > MASK[z]; bool Z = r == 0; if (k) Z = Z && (s.sr & 4); FL(c, !!(r & m), Z, !!(~(a ^ b) & (a ^ r) & m), c); return r; }
u32 M68k::sub(u32 a, u32 b, int z, int x, bool k, bool cmp) { u32 r = (a - b - x) & MASK[z], m = MSB[z]; bool c = (u64)b + x > a, Z = r == 0; if (k) Z = Z && (s.sr & 4); int X = cmp ? X_ : c; FL(X, !!(r & m), Z, !!((a ^ b) & (a ^ r) & m), c); return r; }
void M68k::logic(u32 v, int z) { v &= MASK[z]; FL(X_, !!(v & MSB[z]), v == 0, 0, 0); }
u8 M68k::bcd(u8 a, u8 b, bool sb) {      // decimal arithmetic, including what real chips do with digits above 9
  int x = X_, k, r, c, v, t; bool z = s.sr & 4; if (!sb) { t = a + b + x; int bc = ((a & b) | (~t & a) | (~t & b)) & 0x88, dc = (((t + 0x66) ^ t) & 0x110) >> 1; k = (bc | dc) - ((bc | dc) >> 2); r = t + k; c = (bc | (t & ~r)) >> 7 & 1; v = (~t & r) >> 7 & 1; }
  else { t = a - b - x; int bc = ((~a & b) | (t & ~a) | (t & b)) & 0x88; k = bc - (bc >> 2); r = t - k; c = (bc | (~t & r)) >> 7 & 1; v = (t & ~r) >> 7 & 1; } r &= 255; FL(c, r >> 7, z && !r, v, c); return r;
}
void M68k::shiftOp(int t, bool L, u32& v, int n, int z) {      // 0 arithmetic, 1 logical, 2 rotate through X, 3 rotate
  u32 m = MSB[z], k = MASK[z]; v &= k; int x = X_, c = 0, o = 0; u32 b = v; if (!n) { if (t == 2) c = x; } else for (int i = 0; i < n; i++) {
    if (L) { c = !!(v & m); u32 r = v << 1; if (t == 2) { r |= x; x = c; } else if (t == 3) r |= c; else x = c; v = r & k; if (t == 0 && !!(v & m) != c) o = 1; } else { c = v & 1; u32 r = v >> 1; if (t == 0) r |= v & m; if (t == 2) { if (x) r |= m; x = c; } else if (t == 3) { if (c) r |= m; } else x = c; v = r; } } (void)b;
  FL(x, !!(v & m), v == 0, o, c);
}
void M68k::op0(u16 op) {
  int m = op >> 3 & 7, r = op & 7, z = op >> 6 & 3, k = op >> 9 & 7;
  if (op & 0x100) {
    if (m == 1) { u32 a = s.a[r] + (s32)(s16)im(); if (op & 0x80) { u32 v = s.d[k]; int n = op & 0x40 ? 4 : 2; for (int i = 0; i < n; i++) wb(a + i * 2, v >> (n - 1 - i) * 8); } else { int n = op & 0x40 ? 4 : 2; u32 v = 0; for (int i = 0; i < n; i++) v = v << 8 | rb(a + i * 2); setReg(k, n == 4 ? 2 : 1, v); } return; }
    u32 b = s.d[k]; if (m == 0) { b &= 31; u32 q = 1u << b; s.sr = (s.sr & ~4) | (s.d[r] & q ? 0 : 4); if (z == 0) cyc += 2; else if (z == 1) { s.d[r] ^= q; cyc += b < 16 ? 2 : 4; } else if (z == 2) { s.d[r] &= ~q; cyc += b < 16 ? 4 : 6; } else { s.d[r] |= q; cyc += b < 16 ? 2 : 4; } } else { b &= 7; u8 v = get(m, r, 0); s.sr = (s.sr & ~4) | (v >> b & 1 ? 0 : 4); if (m == 7 && r == 4) cyc += 2; if (z == 1) put(m, r, 0, v ^ 1 << b); else if (z == 2) put(m, r, 0, v & ~(1 << b)); else if (z == 3) put(m, r, 0, v | 1 << b); } return;
  }
  if (k == 4) { u32 b = im(); if (m == 0) { b &= 31; u32 q = 1u << b; s.sr = (s.sr & ~4) | (s.d[r] & q ? 0 : 4); if (z == 0) cyc += 2; else if (z == 1) { s.d[r] ^= q; cyc += b < 16 ? 2 : 4; } else if (z == 2) { s.d[r] &= ~q; cyc += b < 16 ? 4 : 6; } else { s.d[r] |= q; cyc += b < 16 ? 2 : 4; } } else { b &= 7; u8 v = get(m, r, 0); s.sr = (s.sr & ~4) | (v >> b & 1 ? 0 : 4); if (z == 1) put(m, r, 0, v ^ 1 << b); else if (z == 2) put(m, r, 0, v & ~(1 << b)); else if (z == 3) put(m, r, 0, v | 1 << b); } return; }
  if (z == 3 || k == 7) { s.pc -= 2; trap(4, 10); return; }
  if (m == 7 && r == 4) { u16 v = im(); if (z && !(s.sr & 0x2000)) { s.pc -= 4; cyc -= 4; trap(8, 10); return; } u16 q = z ? 0xFFFF : 0xFF; cyc += 12; if (k == 0) setSr(s.sr | (v & q)); else if (k == 1) setSr(s.sr & (v | (u16)~q)); else setSr(s.sr ^ (v & q)); return; }
  u32 v = z == 2 ? iml() : im() & MASK[z], d = get(m, r, z); bool dn = m == 0 && z == 2;
  switch (k) { case 0: d |= v; logic(d, z); break; case 1: d &= v; logic(d, z); break; case 2: d = sub(d, v, z, 0, false); break; case 3: d = add(d, v, z, 0, false); break; case 5: d ^= v; logic(d, z); break; case 6: sub(d, v, z, 0, false, true); if (dn) cyc += 2; return; } if (dn) cyc += 4; put(m, r, z, d);
}
void M68k::mvm(u16 op) {
  int m = op >> 3 & 7, r = op & 7, z = op & 0x40 ? 2 : 1, n = BY[z]; u16 l = im(); auto reg = [&](int i) -> u32& { return i < 8 ? s.d[i] : s.a[i - 8]; };
  if (op & 0x400) { u32 a = m == 3 ? s.a[r] : ea(m, r, z); for (int i = 0; i < 16; i++) if (l >> i & 1) { u32 v = rd(a, z); reg(i) = sx(v, z); a += n; } cyc += 4; r16(a & 0xFFFFFE); if (m == 3) s.a[r] = a; }
  else if (m == 4) { u32 a = s.a[r], b = a; for (int i = 0; i < 16; i++) if (l >> i & 1) { a -= n; u32 v = 15 - i == 8 + r ? b : reg(15 - i); if (z == 2) { ww(a + 2, v); ww(a, v >> 16); } else ww(a, v); } s.a[r] = a; }
  else { u32 a = ea(m, r, z); for (int i = 0; i < 16; i++) if (l >> i & 1) { wr(a, reg(i), z); a += n; } }
}
void M68k::op4(u16 op) {
  int m = op >> 3 & 7, r = op & 7, z = op >> 6 & 3, k = op >> 9 & 7;
  if (op & 0x100) {
    if (z == 3) { if (m == 0) { goto ill; } u32 a = ea(m, r, 2); if (m == 6 || (m == 7 && r == 3)) cyc += 2; s.a[k] = a; return; }
    if (z == 2) { s16 v = get(m, r, 1), d = s.d[k]; cyc += 6; bool n = d < 0; if (d < 0 || d > v) { s.sr = (s.sr & 0xFFF0) | (n && !(d > v) ? 8 : 0) | (d < 0 ? 8 : 0); if (!(d < 0)) s.sr &= ~8; trap(6, n && d <= v ? 10 : 8); return; } s.sr = (s.sr & 0xFFF0) | (d < 0 ? 8 : 0); return; } goto ill;
  }
  switch (op >> 8 & 15) {
    case 0: if (z == 3) { if (m == 0) { setReg(r, 1, s.sr); cyc += 2; } else { get(m, r, 1); put(m, r, 1, s.sr); } return; } { u32 v = sub(0, get(m, r, z), z, X_, true); if (m == 0 && z == 2) cyc += 2; put(m, r, z, v); return; }
    case 2: if (z == 3) goto ill; { get(m, r, z); if (m == 0 && z == 2) cyc += 2; put(m, r, z, 0); FL(X_, 0, 1, 0, 0); return; }
    case 4: if (z == 3) { u16 v = get(m, r, 1); cyc += 8; setSr((s.sr & 0xFF00) | (v & 0xFF)); return; } { u32 v = sub(0, get(m, r, z), z, 0, false); if (m == 0 && z == 2) cyc += 2; put(m, r, z, v); return; }
    case 6: if (z == 3) { if (!(s.sr & 0x2000)) { s.pc -= 2; trap(8, 10); return; } u16 v = get(m, r, 1); cyc += 8; setSr(v); return; } { u32 v = ~get(m, r, z); logic(v, z); if (m == 0 && z == 2) cyc += 2; put(m, r, z, v); return; }
    case 8:
      if (z == 0) { u8 v = get(m, r, 0); u8 t = bcd(0, v, true); if (m == 0) cyc += 2; put(m, r, 0, t); return; }
      if (z == 1) { if (m == 0) { s.d[r] = s.d[r] >> 16 | s.d[r] << 16; logic(s.d[r], 2); return; } if (m == 1) goto ill; u32 a = ea(m, r, 2); if (m == 6 || (m == 7 && r == 3)) cyc += 2; push32(a); return; }
      if (m == 0) { if (z == 2) setReg(r, 1, (s32)(s8)s.d[r]); else s.d[r] = (s32)(s16)s.d[r]; logic(s.d[r], z - 1); return; } mvm(op); return;
    case 10: if (z == 3) { if (op == 0x4AFC) goto ill; if (m == 0) { logic(s.d[r], 0); s.d[r] |= 0x80; return; } u8 v = get(m, r, 0); logic(v, 0); cyc += 2 + 4; tasWrite(last & 0xFFFFFF, v | 0x80); return; } logic(get(m, r, z), z); return;
    case 12: if (z < 2) goto ill; mvm(op); return;
    case 14:
      if (z == 1) switch (op >> 3 & 7) {
        case 0: case 1: trap(32 + (op & 15), 10); return; case 2: { u32 o = s.a[r]; push32(o); s.a[r] = s.a[7]; s.a[7] += (s32)(s16)im(); return; } case 3: { s.a[7] = s.a[r]; u32 v = rl(s.a[7]); s.a[7] += 4; s.a[r] = v; return; }
        case 4: case 5: if (!(s.sr & 0x2000)) { s.pc -= 2; trap(8, 10); return; } if (op & 8) s.a[r] = s.osp; else s.osp = s.a[r]; return;
        case 6: { bool su = s.sr & 0x2000; switch (r) { case 0: if (!su) { s.pc -= 2; trap(8, 10); return; } cyc += 128; busReset(); return; case 1: return; case 2: { if (!su) { s.pc -= 2; trap(8, 10); return; } u16 v = im(); cyc -= 4; setSr(v); s.stopped = 1; return; }
            case 3: { if (!su) { s.pc -= 2; trap(8, 10); return; } u16 v = rw(s.a[7]); s.a[7] += 2; s.pc = rl(s.a[7]); s.a[7] += 4; setSr(v); cyc += 4; return; } case 5: s.pc = rl(s.a[7]); s.a[7] += 4; cyc += 4; return; case 6: if (s.sr & 2) trap(7, 10); return; case 7: { u16 v = rw(s.a[7]); s.a[7] += 2; s.pc = rl(s.a[7]); s.a[7] += 4; setSr((s.sr & 0xFF00) | (v & 31)); cyc += 4; return; } } goto ill; }
        default: goto ill; }
      if (z >= 2 && m >= 2) { u32 a = ea(m, r, 2); cyc += m == 2 ? 4 : m == 5 || (m == 7 && (r == 0 || r == 2)) ? 2 : m == 7 && r == 1 ? 0 : 4; if (z == 2) push32(s.pc); s.pc = a; return; } goto ill;
  }
ill: s.pc -= 2; trap(4, 10);
}
void M68k::op5(u16 op) {
  int m = op >> 3 & 7, r = op & 7, z = op >> 6 & 3, k = op >> 9 & 7; if (z == 3) { int c = op >> 8 & 15; if (m == 1) { u32 b = s.pc; s16 d = im(); if (cc(c)) { cyc += 4; return; } u16 n = s.d[r] - 1; setReg(r, 1, n); if (n != 0xFFFF) { s.pc = b + d; cyc += 2; } else cyc += 6; return; } if (m == 0) { bool t = cc(c); setReg(r, 0, t ? 255 : 0); if (t) cyc += 2; return; } get(m, r, 0); put(m, r, 0, cc(c) ? 255 : 0); return; }
  u32 q = k ? k : 8; if (m == 1) { s.a[r] += op & 0x100 ? -q : q; cyc += 4; return; } u32 d = get(m, r, z); d = op & 0x100 ? sub(d, q, z, 0, false) : add(d, q, z, 0, false); if (m == 0 && z == 2) cyc += 4; put(m, r, z, d);
}
void M68k::line8(u16 op, bool A) {
  int m = op >> 3 & 7, r = op & 7, z = op >> 6 & 3, k = op >> 9 & 7;
  if (z == 3) {
    u16 v = get(m, r, 1); if (A) { u32 res; int n = 0; if (op & 0x100) { res = (s32)(s16)v * (s32)(s16)s.d[k]; u32 t = v << 1; for (int i = 0; i < 16; i++) n += (t >> i & 1) != (t >> (i + 1) & 1); } else { res = (u32)v * (s.d[k] & 0xFFFF); n = __builtin_popcount(v); } s.d[k] = res; logic(res, 2); cyc += 34 + 2 * n; return; }
    if (!v) { s.sr &= 0xFFF0; if (!(op & 0x100)) { if (s.d[k] >> 31) s.sr |= 8; if (!(s.d[k] >> 16)) s.sr |= 4; } else s.sr |= 4; trap(5, 14); return; } u32 d = s.d[k];
    if (op & 0x100) {
      s32 sd = d, sv = (s16)v; u32 ad = sd < 0 ? 0u - d : d, av = sv < 0 ? -sv : sv; int c = 6 + (sd < 0); if ((ad >> 16) >= av) { cyc += (c + 2) * 2 - 4; s.sr = (s.sr & 0xFFF0) | 8 | 2; return; } u32 aq = ad / av; c += 55; if (sv >= 0) { if (sd >= 0) c--; else c++; } u16 t = aq; for (int i = 0; i < 15; i++) { if (!(t & 0x8000)) c++; t <<= 1; } cyc += c * 2 - 4; s64 q = (s64)sd / sv; s32 rm = (s64)sd % sv; if (q > 32767 || q < -32768) { s.sr = (s.sr & 0xFFF0) | 8 | 2; return; } s.d[k] = (u32)(u16)rm << 16 | (u16)q; logic((u16)q, 1); return; }
    if ((d >> 16) >= v) { cyc += 6; s.sr = (s.sr & 0xFFF0) | 8 | 2; return; } u32 h = (u32)v << 16, t = d; int c = 38; for (int i = 0; i < 15; i++) { u32 o = t; t <<= 1; if ((s32)o < 0) t -= h; else { c += 2; if (t >= h) { t -= h; c--; } } } cyc += c * 2 - 4; s.d[k] = (d % v) << 16 | d / v; logic(d / v, 1); return;
  }
  if ((op & 0x100) && m < 2) {
    if (z == 0) { if (m) { cyc += 2; s.a[r] -= r == 7 ? 2 : 1; u8 a = rb(s.a[r]); s.a[k] -= k == 7 ? 2 : 1; u8 b = rb(s.a[k]); wb(s.a[k], bcd(b, a, !A)); } else { setReg(k, 0, bcd(s.d[k], s.d[r], !A)); cyc += 2; } return; }
    if (A) { cyc += 2; if (z == 1) { if (m == 0) std::swap(s.d[k], s.d[r]); else std::swap(s.a[k], s.a[r]); } else std::swap(s.d[k], s.a[r]); return; } s.pc -= 2; trap(4, 10); return; }
  u32 d = get(m, r, z); if (op & 0x100) { d = A ? d & s.d[k] : d | s.d[k]; logic(d, z); put(m, r, z, d); } else { d = A ? d & s.d[k] : d | s.d[k]; logic(d, z); setReg(k, z, d); if (z == 2) cyc += m < 2 || (m == 7 && r == 4) ? 4 : 2; }
}
void M68k::step() {
  int lv = s.irq; if (lv && (lv == 7 || lv > (s.sr >> 8 & 7))) { s.stopped = 0; u16 o = s.sr; setSr((s.sr & 0x78FF) | 0x2000 | lv << 8); push32(s.pc); s.a[7] -= 2; ww(s.a[7], o); irqAck(lv); s.pc = rl((24 + lv) * 4); cyc += 24; return; }
  if (s.stopped) { cyc += 4; return; }
  u16 op = im(); int m = op >> 3 & 7, r = op & 7, z = op >> 6 & 3, k = op >> 9 & 7;
  switch (op >> 12) {
    case 0: op0(op); return;
    case 1: case 2: case 3: { int q = op >> 12 == 1 ? 0 : op >> 12 == 3 ? 1 : 2, dm = z | (op >> 6 & 4); dm = op >> 6 & 7; u32 v = get(m, r, q); if (dm == 1) { s.a[k] = sx(v, q); return; } logic(v, q); if (dm == 0) { setReg(k, q, v); return; } u32 a = ea(dm, k, q); if (dm == 4) { cyc -= 2; if (q == 2) { ww(a + 2, v); ww(a, v >> 16); return; } } wr(a, v, q); return; }
    case 4: op4(op); return; case 5: op5(op); return;
    case 6: { u32 b = s.pc; int c = op >> 8 & 15; s32 d = (s8)op; bool w = !(op & 255); if (w) d = (s16)im(); if (c == 1) { cyc += w ? 2 : 6; push32(s.pc); s.pc = b + d; return; } if (cc(c)) { s.pc = b + d; cyc += w ? 2 : 6; } else cyc += 4; return; }
    case 7: if (op & 0x100) break; s.d[k] = (s32)(s8)op; logic(s.d[k], 2); return;
    case 8: line8(op, false); return; case 12: line8(op, true); return;
    case 9: case 13: {
      bool A = op >> 12 == 13; if (z == 3) { int q = op & 0x100 ? 2 : 1; u32 v = sx(get(m, r, q), q); s.a[k] += A ? v : -v; cyc += q == 1 || m < 2 || (m == 7 && r == 4) ? 4 : 2; return; }
      if ((op & 0x100) && m < 2) { if (m == 0) { setReg(k, z, A ? add(s.d[k] & MASK[z], s.d[r] & MASK[z], z, X_, true) : sub(s.d[k] & MASK[z], s.d[r] & MASK[z], z, X_, true)); if (z == 2) cyc += 4; } else { u32 a = ea(4, r, z), v = rd(a, z), b = ea(4, k, z); cyc -= 2; u32 d = rd(b, z); wr(b, A ? add(d, v, z, X_, true) : sub(d, v, z, X_, true), z); } return; }
      u32 v = get(m, r, z); if (op & 0x100) put(m, r, z, A ? add(v, s.d[k] & MASK[z], z, 0, false) : sub(v, s.d[k] & MASK[z], z, 0, false)); else { setReg(k, z, A ? add(s.d[k] & MASK[z], v, z, 0, false) : sub(s.d[k] & MASK[z], v, z, 0, false)); if (z == 2) cyc += m < 2 || (m == 7 && r == 4) ? 4 : 2; } return; }
    case 11: {
      if (z == 3) { int q = op & 0x100 ? 2 : 1; u32 v = sx(get(m, r, q), q); sub(s.a[k], v, 2, 0, false, true); cyc += 2; return; } if (!(op & 0x100)) { sub(s.d[k] & MASK[z], get(m, r, z), z, 0, false, true); if (z == 2) cyc += 2; return; }
      if (m == 1) { u32 v = rd(ea(3, r, z), z), d = rd(ea(3, k, z), z); sub(d, v, z, 0, false, true); return; } u32 d = get(m, r, z) ^ s.d[k]; logic(d, z); if (m == 0 && z == 2) cyc += 4; put(m, r, z, d); return; }
    case 14: { if (z == 3) { if (op & 0x800) break; u32 v = get(m, r, 1); shiftOp(op >> 9 & 3, op & 0x100, v, 1, 1); put(m, r, 1, v); return; } int n = op & 0x20 ? s.d[k] & 63 : k ? k : 8; u32 v = s.d[r]; shiftOp(op >> 3 & 3, op & 0x100, v, n, z); setReg(r, z, v); cyc += (z == 2 ? 4 : 2) + 2 * n; return; }
    case 10: s.pc -= 2; trap(10, 10); return; case 15: s.pc -= 2; trap(11, 10); return;
  }
  s.pc -= 2; trap(4, 10);
}
