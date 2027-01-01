// Mega Drive sound chips: YM2612 (FM) and SN76489 (PSG).
#pragma once
#include "core.h"
struct YmOp { u8 dt, mul, tl, ks, ar, am, dr, sr, sl, rr, ssg, state, key, inv; u16 level; u32 phase; s16 out, prev; };      // state: 0 attack 1 decay 2 sustain 3 release
struct YmCh { YmOp op[4]; u16 fnum; u8 block, alg, fb, ams, pms, pan, latch; };
struct YmState { YmCh ch[6]; u16 fn3[3]; u8 bl3[3], la3; u8 mode, status, dacOn, dac, lfoOn, lfoFreq, lfoCnt, addr[2], egDiv, tbSub, busyPad; u16 lfoDiv, ta, tb; s32 taC, tbC; u32 egCnt; };
class Ym2612 { public: YmState s; void reset(); void write(int port, u8 v); u8 read() const { return s.status; } void sample(int& l, int& r); private: void reg(int p, u8 a, u8 v); void key(YmOp& o, bool on); void eg(YmOp& o, int kc); };
struct PsgState { u16 tone[4], cnt[4], lfsr; u8 vol[4], pol[4], latch, noise; };
class Psg { public: PsgState s; void reset(); void write(u8 v); int tick(); };      // tick: every 16 PSG clocks
