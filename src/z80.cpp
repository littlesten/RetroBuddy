#include "z80.h"
#include <cstring>
enum { S = 128, Z = 64, Y = 32, H = 16, X = 8, P = 4, N = 2, C = 1 };
static inline u8 par(u8 v) { return __builtin_parity(v) ? 0 : P; } static inline u8 szx(u8 v) { return (v & (S | Y | X)) | (v ? 0 : Z); }
void Z80::reset() { memset(&s, 0, sizeof s); s.a = s.f = 0xFF; s.sp = 0xFFFF; }
u16 Z80::pr(int i, int x) { switch (i) { case 0: return s.b << 8 | s.c; case 1: return s.d << 8 | s.e; case 2: return x == 1 ? s.ix : x == 2 ? s.iy : HL(); default: return s.sp; } }
void Z80::spr(int i, int x, u16 v) { switch (i) { case 0: s.b = v >> 8; s.c = v; break; case 1: s.d = v >> 8; s.e = v; break; case 2: if (x == 1) s.ix = v; else if (x == 2) s.iy = v; else { s.h = v >> 8; s.l = v; } break; default: s.sp = v; } }
u8 Z80::g(int i, int x) { switch (i) { case 0: return s.b; case 1: return s.c; case 2: return s.d; case 3: return s.e; case 4: return x ? pr(2, x) >> 8 : s.h; case 5: return x ? pr(2, x) : s.l; default: return s.a; } }
void Z80::p(int i, int x, u8 v) { switch (i) { case 0: s.b = v; break; case 1: s.c = v; break; case 2: s.d = v; break; case 3: s.e = v; break; case 4: if (x) spr(2, x, (pr(2, x) & 255) | v << 8); else s.h = v; break; case 5: if (x) spr(2, x, (pr(2, x) & 0xFF00) | v); else s.l = v; break; default: s.a = v; } }
bool Z80::cc(int i) { static const u8 m[] = {Z, C, P, S}; return !!(s.f & m[i >> 1]) == (i & 1); }
void Z80::alu(int k, u8 v) {
  int a = s.a, c = s.f & 1, r; switch (k) { case 0: c = 0; [[fallthrough]]; case 1: r = a + v + c; F(szx(r) | ((a ^ v ^ r) & H) | ((~(a ^ v) & (a ^ r) & 128) >> 5) | (r >> 8 & 1)); s.a = r; break; case 2: case 7: c = 0; [[fallthrough]]; case 3: r = a - v - c; F((k == 7 ? ((r & 128) | ((r & 255) ? 0 : Z) | (v & (X | Y))) : szx(r)) | ((a ^ v ^ r) & H) | (((a ^ v) & (a ^ r) & 128) >> 5) | N | (r >> 8 & 1)); if (k != 7) s.a = r; break;
    case 4: s.a &= v; F(szx(s.a) | H | par(s.a)); break; case 5: s.a ^= v; F(szx(s.a) | par(s.a)); break; default: s.a |= v; F(szx(s.a) | par(s.a)); }
}
u8 Z80::inc(u8 v) { u8 r = v + 1; F((s.f & C) | szx(r) | ((r & 15) ? 0 : H) | (r == 128 ? P : 0)); return r; } u8 Z80::dec(u8 v) { u8 r = v - 1; F((s.f & C) | szx(r) | N | ((r & 15) == 15 ? H : 0) | (r == 127 ? P : 0)); return r; }
u8 Z80::rot(int k, u8 v) { u8 c = 0; switch (k) { case 0: c = v >> 7; v = v << 1 | c; break; case 1: c = v & 1; v = v >> 1 | c << 7; break; case 2: c = v >> 7; v = v << 1 | (s.f & 1); break; case 3: c = v & 1; v = v >> 1 | s.f << 7; break; case 4: c = v >> 7; v <<= 1; break; case 5: c = v & 1; v = v >> 1 | (v & 128); break; case 6: c = v >> 7; v = v << 1 | 1; break; default: c = v & 1; v >>= 1; } F(szx(v) | par(v) | c); return v; }
u16 Z80::addw(u16 a, u16 b) { u32 r = a + b; s.wz = a + 1; F((s.f & (S | Z | P)) | (r >> 8 & (X | Y)) | ((a ^ b ^ r) >> 8 & H) | r >> 16); cyc += 7; return r; }
u16 Z80::idx(int x) { if (!x) return HL(); s8 d = im8(); return s.wz = pr(2, x) + d; }
void Z80::step() {
  if (s.ei) { s.ei = 0; } else if (s.irq && s.iff1) { s.iff1 = s.iff2 = 0; if (s.halted) { s.halted = 0; s.pc++; } s.r = (s.r & 128) | ((s.r + 1) & 127); cyc += 7; push(s.pc); if (s.im == 2) { u16 v = s.i << 8 | 0xFF; u8 l = R(v); s.pc = l | R(v + 1) << 8; } else s.pc = 0x38; s.wz = s.pc; s.q = 0; return; }
  u8 o = op(); int x = 0; while (o == 0xDD || o == 0xFD) { x = o == 0xDD ? 1 : 2; o = op(); } u8 pq = s.q; s.q = !x && (o == 0x37 || o == 0x3F) ? pq : 0; if (o == 0xCB) cb(x); else if (o == 0xED) ed(); else main(o, x);
}
void Z80::cb(int x) {
  u16 a = 0; u8 o; if (x) { a = idx(x); o = im8(); cyc += 2; } else o = op(); int k = o >> 3 & 7, r = o & 7; u8 v; bool m = x || r == 6; if (m) { if (!x) a = HL(); v = R(a); cyc++; } else v = g(r, 0);
  if (o >> 6 == 1) { u8 b = v >> k & 1; F((s.f & C) | H | (b ? 0 : Z | P) | (k == 7 && b ? S : 0) | ((m ? s.wz >> 8 : v) & (X | Y))); return; } if (o < 64) v = rot(k, v); else if (o >> 6 == 2) v &= ~(1 << k); else v |= 1 << k; if (m) { W(a, v); if (x && r != 6) p(r, 0, v); } else p(r, 0, v);
}
void Z80::ed() {
  u8 o = op(); int y = o >> 3 & 7, z = o & 7, q = y >> 1; if (o >= 0x40 && o < 0x80) switch (z) {
    case 0: { u16 b = pr(0, 0); cyc += 4; u8 v = in(b); s.wz = b + 1; if (y != 6) p(y, 0, v); F((s.f & C) | szx(v) | par(v)); return; } case 1: cyc += 4; out(pr(0, 0), y == 6 ? 0 : g(y, 0)); s.wz = pr(0, 0) + 1; return;
    case 2: { u16 a = HL(), b = pr(q, 0); int c = s.f & 1; s.wz = a + 1; u32 r; if (y & 1) { r = a + b + c; F((r >> 8 & (S | X | Y)) | ((r & 0xFFFF) ? 0 : Z) | ((a ^ b ^ r) >> 8 & H) | ((~(a ^ b) & (a ^ r) & 0x8000) >> 13) | (r >> 16 & 1)); } else { r = a - b - c; F((r >> 8 & (S | X | Y)) | ((r & 0xFFFF) ? 0 : Z) | ((a ^ b ^ r) >> 8 & H) | (((a ^ b) & (a ^ r) & 0x8000) >> 13) | N | (r >> 16 & 1)); } spr(2, 0, r); cyc += 7; return; }
    case 3: { u16 a = im16(); s.wz = a + 1; if (y & 1) { u8 l = R(a); spr(q, 0, l | R(a + 1) << 8); } else { u16 v = pr(q, 0); W(a, v); W(a + 1, v >> 8); } return; } case 4: { u8 v = s.a; s.a = 0; alu(2, v); return; } case 5: s.pc = s.wz = pop(); s.iff1 = s.iff2; return; case 6: { static const u8 I[] = {0, 0, 1, 2, 0, 0, 1, 2}; s.im = I[y]; return; }
    case 7: switch (y) { case 0: s.i = s.a; cyc++; return; case 1: s.r = s.a; cyc++; return; case 2: case 3: s.a = y == 2 ? s.i : s.r; cyc++; F((s.f & C) | szx(s.a) | (s.iff2 ? P : 0)); return; case 4: case 5: { u16 a = HL(); u8 v = R(a); s.wz = a + 1; cyc += 4; if (y == 4) { W(a, s.a << 4 | v >> 4); s.a = (s.a & 0xF0) | (v & 15); } else { W(a, v << 4 | (s.a & 15)); s.a = (s.a & 0xF0) | v >> 4; } F((s.f & C) | szx(s.a) | par(s.a)); return; } default: return; } }
  if (o >= 0xA0 && o < 0xC0 && z < 4) {
    int d = y & 1 ? -1 : 1; bool rep = y >= 6; u16 h = HL(), bc = pr(0, 0); switch (z) {
      case 0: { u8 v = R(h); u16 de = pr(1, 0); W(de, v); cyc += 2; spr(2, 0, h + d); spr(1, 0, de + d); spr(0, 0, --bc); u8 n = v + s.a; F((s.f & (S | Z | C)) | (bc ? P : 0) | (n & X) | (n & 2 ? Y : 0)); if (rep && bc) { s.pc -= 2; s.wz = s.pc + 1; cyc += 5; F((s.f & ~(X | Y)) | (s.pc >> 8 & (X | Y))); } return; }
      case 1: { u8 v = R(h), r = s.a - v; cyc += 5; spr(2, 0, h + d); spr(0, 0, --bc); s.wz += d; u8 hf = (s.a ^ v ^ r) & H, n = r - (hf ? 1 : 0); F((s.f & C) | (r & S) | (r ? 0 : Z) | hf | (bc ? P : 0) | N | (n & X) | (n & 2 ? Y : 0)); if (rep && bc && r) { s.pc -= 2; s.wz = s.pc + 1; cyc += 5; F((s.f & ~(X | Y)) | (s.pc >> 8 & (X | Y))); } return; }
      default: { u8 v; u16 k; cyc++; if (z == 2) { cyc += 4; v = in(bc); s.wz = bc + d; s.b--; W(h, v); spr(2, 0, h + d); k = v + ((s.c + d) & 255); } else { v = R(h); s.b--; cyc += 4; out(pr(0, 0), v); s.wz = pr(0, 0) + d; spr(2, 0, h + d); k = v + s.l; }
        u8 fl = szx(s.b) | (v & 128 ? N : 0) | (k > 255 ? H | C : 0) | par((k & 7) ^ s.b); if (rep && s.b) { s.pc -= 2; s.wz = s.pc + 1; cyc += 5; fl = (fl & ~(X | Y)) | (s.pc >> 8 & (X | Y)); if (fl & C) { fl &= ~H; if (v & 128) { fl ^= par((s.b - 1) & 7) ^ P; if (!(s.b & 15)) fl |= H; } else { fl ^= par((s.b + 1) & 7) ^ P; if ((s.b & 15) == 15) fl |= H; } } else fl ^= par(s.b & 7) ^ P; } F(fl); return; } } }
}
void Z80::main(u8 o, int x) {
  int k = o >> 6, y = o >> 3 & 7, z = o & 7, q = y >> 1;
  if (k == 1) { if (o == 0x76) { s.halted = 1; s.pc--; return; } if (y == 6) { u16 a = idx(x); if (x) cyc += 5; W(a, g(z, 0)); return; } if (z == 6) { u16 a = idx(x); if (x) cyc += 5; p(y, 0, R(a)); return; } p(y, x, g(z, x)); return; }
  if (k == 2) { if (z == 6) { u16 a = idx(x); if (x) cyc += 5; alu(y, R(a)); } else alu(y, g(z, x)); return; }
  if (k == 0) switch (z) {
    case 0: switch (y) { case 0: return; case 1: std::swap(s.a, s.a2); std::swap(s.f, s.f2); return; case 2: { cyc++; s8 d = im8(); if (--s.b) { s.pc += d; s.wz = s.pc; cyc += 5; } return; } case 3: { s8 d = im8(); s.pc += d; s.wz = s.pc; cyc += 5; return; } default: { s8 d = im8(); if (cc(y - 4)) { s.pc += d; s.wz = s.pc; cyc += 5; } return; } }
    case 1: if (y & 1) spr(2, x, addw(pr(2, x), pr(q, x))); else spr(q, x, im16()); return;
    case 2: switch (y) { case 0: case 2: { u16 a = pr(q, 0); W(a, s.a); s.wz = ((a + 1) & 255) | s.a << 8; return; } case 1: case 3: { u16 a = pr(q, 0); s.a = R(a); s.wz = a + 1; return; } case 4: { u16 a = im16(), v = pr(2, x); W(a, v); W(a + 1, v >> 8); s.wz = a + 1; return; } case 5: { u16 a = im16(); u8 l = R(a); spr(2, x, l | R(a + 1) << 8); s.wz = a + 1; return; } case 6: { u16 a = im16(); W(a, s.a); s.wz = ((a + 1) & 255) | s.a << 8; return; } default: { u16 a = im16(); s.a = R(a); s.wz = a + 1; return; } }
    case 3: spr(q, x, pr(q, x) + (y & 1 ? -1 : 1)); cyc += 2; return;
    case 4: case 5: if (y == 6) { u16 a = idx(x); if (x) cyc += 5; u8 v = R(a); cyc++; W(a, z == 4 ? inc(v) : dec(v)); } else p(y, x, z == 4 ? inc(g(y, x)) : dec(g(y, x))); return;
    case 6: if (y == 6) { u16 a = idx(x); u8 v = im8(); if (x) cyc += 2; W(a, v); } else p(y, x, im8()); return;
    case 7: switch (y) { case 0: case 1: case 2: case 3: { u8 f = s.f & (S | Z | P), c, a = s.a; if (y == 0) { c = a >> 7; a = a << 1 | c; } else if (y == 1) { c = a & 1; a = a >> 1 | c << 7; } else if (y == 2) { c = a >> 7; a = a << 1 | (s.f & 1); } else { c = a & 1; a = a >> 1 | s.f << 7; } s.a = a; F(f | (a & (X | Y)) | c); return; }
        case 4: { u8 a = s.a, d = 0, c = s.f & C; if ((s.f & H) || (a & 15) > 9) d = 6; if (c || a > 0x99) { d |= 0x60; c = 1; } u8 r = s.f & N ? a - d : a + d; F(szx(r) | par(r) | ((a ^ r) & H) | (s.f & N) | c); s.a = r; return; }
        case 5: s.a = ~s.a; F((s.f & (S | Z | P | C)) | H | N | (s.a & (X | Y))); return; case 6: F((s.f & (S | Z | P)) | (((s.q ^ s.f) | s.a) & (X | Y)) | C); return; default: F((s.f & (S | Z | P)) | (((s.q ^ s.f) | s.a) & (X | Y)) | (s.f & C ? H : C)); return; } }
  switch (z) {
    case 0: cyc++; if (cc(y)) s.pc = s.wz = pop(); return; case 1: if (!(y & 1)) { u16 v = pop(); if (q == 3) { s.a = v >> 8; s.f = v; } else spr(q, x, v); return; } switch (q) { case 0: s.pc = s.wz = pop(); return; case 1: std::swap(s.b, s.b2); std::swap(s.c, s.c2); std::swap(s.d, s.d2); std::swap(s.e, s.e2); std::swap(s.h, s.h2); std::swap(s.l, s.l2); return; case 2: s.pc = pr(2, x); return; default: s.sp = pr(2, x); cyc += 2; return; }
    case 2: { u16 a = im16(); s.wz = a; if (cc(y)) s.pc = a; return; }
    case 3: switch (y) { case 0: s.pc = s.wz = im16(); return; case 2: { u8 n = im8(); cyc += 4; out(s.a << 8 | n, s.a); s.wz = s.a << 8 | ((n + 1) & 255); return; } case 3: { u8 n = im8(); u16 a = s.a << 8 | n; cyc += 4; s.a = in(a); s.wz = a + 1; return; } case 4: { u16 v = R(s.sp); v |= R(s.sp + 1) << 8; u16 t = pr(2, x); cyc++; W(s.sp + 1, t >> 8); W(s.sp, t); cyc += 2; spr(2, x, v); s.wz = v; return; } case 5: std::swap(s.d, s.h); std::swap(s.e, s.l); return; case 6: s.iff1 = s.iff2 = 0; return; case 7: s.iff1 = s.iff2 = 1; s.ei = 1; return; } return;
    case 4: { u16 a = im16(); s.wz = a; if (cc(y)) { cyc++; push(s.pc); s.pc = a; } return; } case 5: if (!(y & 1)) { cyc++; push(q == 3 ? s.a << 8 | s.f : pr(q, x)); return; } { u16 a = im16(); s.wz = a; cyc++; push(s.pc); s.pc = a; return; } case 6: alu(y, im8()); return; default: cyc++; push(s.pc); s.pc = s.wz = y * 8; return; }
}
