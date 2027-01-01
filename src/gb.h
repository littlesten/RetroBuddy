// Game Boy / Game Boy Color core. No boot ROM or other Nintendo code is needed.
#pragma once
#include "core.h"
enum Mapper : u8 { MAP_NONE, MAP_MBC1, MAP_MBC2, MAP_MBC3, MAP_MBC5 };

struct Channel {
  u8 on, dac, lenOn, vol, volInit, envDir, envPer, envCnt, duty, pos, narrow, sweepPer, sweepNeg, sweepShift, sweepCnt, sweepOn, sweepUsedNeg, sample;
  u16 len, freq, shadow, lfsr;
  int32_t timer;
};
// Everything that makes up the machine's state. Plain data, so a save state is a memory copy.
struct GbState {
  u8 a, f, b, c, d, e, h, l; u16 sp, pc;
  u8 ime, imeDelay, halted, haltBug, dbl, key1, ie, iflag, locked;
  u8 joySel, keys, sb, sc; int32_t serialCnt;
  u16 div; u8 tima, tma, tac, timaReload;
  u8 lcdc, stat, scy, scx, ly, lyc, dmaReg, bgp, obp0, obp1, wy, wx, mode, statLine, winLine, winTrig, winUsed, lyRead, frameSkip, hbEarly;
  int32_t dot, mode3Len, drawX;
  u8 sprCount, spr[10];
  u8 vbk, svbk, bcps, ocps, opri, rp, bgpal[64], obpal[64];
  u8 dmaOn, dmaPos, dmaDelay, hdmaOn, hdmaLen, hdmaHalt; u16 dmaSrc, hdmaSrc, hdmaDst;
  Channel ch[4]; u8 apuOn, nr50, nr51, fsStep, apuReg[0x30], wave[16];
  u8 ramEn, mbcMode, ramBank; u16 romBank;
  u8 rtc[5], rtcLatched[5], rtcLatchPrev; u32 rtcSub;
  u32 frameDots; u64 cycles;
  u8 vram[0x4000], wram[0x8000], oam[0xA0], hram[0x7F];
  u8 cram[0x20000];          // last, so states only store the part the cartridge has
};


class GB {
public:
  bool load(const std::vector<u8>& data, std::string& err);
  void reset();
  void runFrame();
  void setKeys(u8 mask);                 // bit = GbKey, 1 = pressed
  void setSampleRate(double hz) { spp = 4194304.0 / hz; }
  size_t stateSize() const { return offsetof(GbState, cram) + ramSize; }
  void saveState(u8* p) const; void loadState(const u8* p);
  void buildColours();
  u8 peek(u16 a);                        // read without side effects on time
  // battery
  bool hasBattery = false, hasRtc = false, sramDirty = false;
  void rtcAdvance(u64 seconds);
  // info
  bool cgb = false; std::string title; u32 ramSize = 0; Mapper mapper = MAP_NONE;
  GbState s;
  std::vector<u8> rom;
  std::vector<RomPatch> patches;
  u32 front[160 * 144];                  // finished picture, 0xAARRGGBB
  std::vector<s16> audio;                // stereo samples made since last cleared
  u32 dmgPal[12];                        // BG, OBJ0, OBJ1 x 4 shades
  bool colourCorrect = true;
  bool muted = false;                    // skip sound output (rewind preview)
  std::string serial;                    // text sent over the link port (test programs)
  bool hitLdBB = false;                  // test programs signal completion this way
private:
  u32 back[160 * 144]; u8 lineIdx[160], linePri[160]; u32 lut[32768];
  double spp = 4194304.0 / 48000, sphase = 0; double accL = 0, accR = 0; double accN = 0; double hpL = 0, hpR = 0;
  bool frameDrawn = false; u32 romMask = 0;
  u8 read(u16 a); void write(u16 a, u8 v); u8 ioRead(u8 r); void ioWrite(u8 r, u8 v);
  void cartWrite(u16 a, u8 v);
  void tick(); u8 rd(u16 a) { tick(); return read(a); } void wr(u16 a, u8 v) { tick(); write(a, v); }
  u8 imm() { return rd(s.pc++); } u16 imm16() { u8 l = imm(); return l | imm() << 8; }
  void step(); void exec(u8 op); void cb();
  void push(u16 v); u16 pop();
  u8 getR(int i); void setR(int i, u8 v); void alu(int op, u8 v); bool cond(int i);
  void timerTick(); void divWrite(u16 v); void ppuTick(int n); void updStat(); void scanOam(); void drawTo(int x); void lcdOff(); void hdmaBlock();
  void apuTick(int n); void apuSeq(); void apuWrite(u8 r, u8 v); u8 apuRead(u8 r); void trigger(int i); int sweepCalc(); void clockLen(int i);
  u8* cramPtr(u16 a);
};
