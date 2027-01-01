// Z80 processor: the Mega Drive's sound processor.
#pragma once
#include "core.h"
struct Z80State { u8 a, f, b, c, d, e, h, l, a2, f2, b2, c2, d2, e2, h2, l2, i, r, im, iff1, iff2, ei, halted, irq, q, pad[3]; u16 ix, iy, sp, pc, wz; };
class Z80 {
public:
  Z80State s; int cyc = 0; virtual ~Z80() {} void reset(); void step();
protected:
  virtual u8 rd(u16 a) = 0; virtual void wr(u16 a, u8 v) = 0; virtual u8 in(u16 p) { return 0xFF; } virtual void out(u16 p, u8 v) {}
private:
  u8 R(u16 a) { cyc += 3; return rd(a); } void W(u16 a, u8 v) { cyc += 3; wr(a, v); } u8 im8() { return R(s.pc++); } u16 im16() { u8 l = im8(); return l | im8() << 8; } u8 op() { s.r = (s.r & 128) | ((s.r + 1) & 127); cyc += 4; return rd(s.pc++); }
  void push(u16 v) { W(--s.sp, v >> 8); W(--s.sp, v); } u16 pop() { u8 l = R(s.sp++); return l | R(s.sp++) << 8; } u16 HL() { return s.h << 8 | s.l; } u16 pr(int i, int x); void spr(int i, int x, u16 v); u8 g(int i, int x); void p(int i, int x, u8 v); void alu(int k, u8 v); u8 inc(u8 v); u8 dec(u8 v); u8 rot(int k, u8 v); bool cc(int i); u16 addw(u16 a, u16 b); void main(u8 o, int x); void cb(int x); void ed(); u16 idx(int x);
  void F(u8 v) { s.f = v; s.q = v; }
};
