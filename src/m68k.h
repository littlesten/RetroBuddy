// 68000 processor, as used by the Mega Drive.
#pragma once
#include "core.h"
struct M68kState { u32 d[8], a[8], osp, pc; u16 sr; u8 stopped, irq; u32 pad; };   // osp: the stack pointer not in use
class M68k {
public:
  M68kState s; int cyc = 0; virtual ~M68k() {}
  void reset(); void step();            // one instruction (or interrupt); adds to cyc
protected:
  virtual u16 r16(u32 a) = 0; virtual u8 r8(u32 a) = 0; virtual void w16(u32 a, u16 v) = 0; virtual void w8(u32 a, u8 v) = 0; virtual void irqAck(int level) = 0; virtual void busReset() {} virtual void tasWrite(u32 a, u8 v) { w8(a, v); }
private:
  u16 rw(u32 a) { cyc += 4; return r16(a & 0xFFFFFE); } u8 rb(u32 a) { cyc += 4; return r8(a & 0xFFFFFF); } u32 rl(u32 a) { u32 h = rw(a); return h << 16 | rw(a + 2); } void ww(u32 a, u16 v) { cyc += 4; w16(a & 0xFFFFFE, v); } void wb(u32 a, u8 v) { cyc += 4; w8(a & 0xFFFFFF, v); } void wl(u32 a, u32 v) { ww(a, v >> 16); ww(a + 2, v); }
  u16 im() { u16 v = rw(s.pc); s.pc += 2; return v; } u32 iml() { u32 h = im(); return h << 16 | im(); }
  u32 rd(u32 a, int z) { return z == 0 ? rb(a) : z == 1 ? rw(a) : rl(a); } void wr(u32 a, u32 v, int z) { if (z == 0) wb(a, v); else if (z == 1) ww(a, v); else wl(a, v); }
  u32 ea(int m, int r, int z); u32 idx(u32 b); u32 get(int m, int r, int z); void put(int m, int r, int z, u32 v); u32 last = 0; void setReg(int r, int z, u32 v) { if (z == 0) s.d[r] = (s.d[r] & ~255u) | (v & 255); else if (z == 1) s.d[r] = (s.d[r] & ~0xFFFFu) | (v & 0xFFFF); else s.d[r] = v; }
  void push32(u32 v) { s.a[7] -= 4; wl(s.a[7], v); } void setSr(u16 v); void trap(int vec, int extra); bool cc(int c) const; u32 add(u32 a, u32 b, int z, int x, bool keepZ); u32 sub(u32 a, u32 b, int z, int x, bool keepZ, bool cmp = false); void logic(u32 v, int z); void shiftOp(int type, bool left, u32& v, int n, int z); u8 bcd(u8 a, u8 b, bool subt);
  void op0(u16 op); void op4(u16 op); void op5(u16 op); void mvm(u16 op); void line8(u16 op, bool isAnd);
};
