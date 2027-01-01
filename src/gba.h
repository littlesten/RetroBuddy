// Game Boy Advance core. No BIOS file is needed: its functions are carried out directly.
#pragma once
#include "core.h"
enum GbaSave : u8 { GS_NONE, GS_SRAM, GS_FLASH64, GS_FLASH128, GS_EEPROM };
struct GbaDma { u32 src, dst, cnt, isrc, idst; u16 icnt, ctl; u8 on; };
struct GbaTimer { u16 reload, ctl; u32 count; s32 sub; };
struct GbaPsg { u8 on, dac, lenOn, vol, volInit, envDir, envPer, envCnt, duty, pos, narrow, swPer, swNeg, swShift, swCnt, swOn, sample, pad; u16 len, freq, shadow, lfsr; s32 timer; };
struct GbaState {
  u32 r[16], cpsr, spsr, bank[6][3], fiqHi[5], usrHi[5];   // bank: sp, lr, spsr for usr, fiq, irq, svc, abt, und
  u8 halted, inWait, seq, ime, haltStop, fifoN[2]; u16 waitMask, ie, iff, waitcnt; u32 biosLatch, openBus, prefetch, pipe[2], dmaLatch;
  u16 io[0x200]; u32 intMem;
  s32 lineCyc, evLeft; u8 vcount, hbl, frameDone, keysHi; u16 keys; s32 bgx[2], bgy[2]; u64 cycles;
  GbaDma dma[4]; GbaTimer tm[4]; s8 fifo[2][32]; u8 fifoR[2]; s8 dsample[2];
  GbaPsg ch[4]; u8 apuOn, fsStep, wave[2][16], waveBank, waveSize; s32 fsCnt;
  u8 saveType, flState, flBank, flId, eeBits, eeState; u8 eeOut; u16 eePos; u32 eeAddr; u64 eeBuf; u16 eeLen;
  u8 gpioDat, gpioDir, gpioOn, rtcState, rtcCmd, rtcPos, rtcCtl, rtcOutN; u8 rtcBuf[8]; s64 rtcOffset;
  u8 ewram[0x40000], iwram[0x8000], pal[0x400], vram[0x18000], oam[0x400];
  u8 save[0x20000];      // last, so states only store what the cartridge has
};
class Gba : public Core {
public:
  Gba(); bool load(const std::vector<u8>&, std::string&) override; void reset() override; void runFrame() override; void setKeys(u32) override; void setSampleRate(double hz) override { spp = 16777216.0 / hz; }
  size_t stateSize() const override { return offsetof(GbaState, save) + saveSize; } void saveState(u8*) const override; void loadState(const u8*) override; void setOptions(const CoreOptions&) override;
  const u32* picture(int& w, int& h) const override { w = 240; h = 160; return front; } double aspect() const override { return 1.5; } double fps() const override { return 16777216.0 / 280896; }
  std::vector<u8> saveData() const override; void loadSave(const std::vector<u8>&) override; std::vector<MemRegion> memory() override;
  GbaState s; u32 saveSize = 0; std::vector<u8> rom; u32 romMask = 0; bool hasRtc = false;
private:
  u32 front[240 * 160], back[240 * 160], lut[32768]; u32 bios[0x60]; int look = -1; double spp = 16777216.0 / 48000, sph = 0, acL = 0, acR = 0, acN = 0, hpL = 0, hpR = 0;
  int cyc = 0; bool busy = false, branched = false, irqLine = false; u8 wsN[16], wsS[16]; int prefOn = 0;
  // processor
  void run(); void arm(u32 op); void thumb(u16 op); void setMode(u32 m); static int bankOf(u32 m); void setCpsr(u32 v); bool cond(u32 c) const; void flush(); void irq(); void swi(int n); void swiCpuSet(bool fast); void lz77(bool wide); void huff(); void rl(bool wide); void bitUnpack(); void diff(int n);
  u32 shift(int type, u32 v, u32 n, bool imm, u32& c); u32 alu(int op, u32 a, u32 b, bool S, u32 c); void nz(u32 v) { s.cpsr = (s.cpsr & 0x3FFFFFFF) | (v & 0x80000000) | (v ? 0 : 0x40000000); }
  // memory
  u32 rd32(u32 a, bool q = false); u32 rd16(u32 a, bool q = false); u32 rd8(u32 a); void wr32(u32 a, u32 v, bool q = false); void wr16(u32 a, u32 v, bool q = false); void wr8(u32 a, u32 v); u32 fetch16(u32 a, bool q); u32 fetch32(u32 a, bool q); void waits(); void cost(u32 a, int bytes, bool q); u16 romHalf(u32 a);
  u16 io16(u32 a); void ioW(u32 a, u16 v, u16 mask); u8 saveRead(u32 a); void saveWrite(u32 a, u8 v); u16 eeRead(); void eeWrite(u16 v); u16 gpioRead(u32 a); void gpioWrite(u32 a, u16 v); void rtcClock(); void rtcFill();
  // everything that runs beside the processor
  void sync(); void line(); void timers(int n); void overflow(int i); void dmaRun(int i); void dmaTrig(int when); void dmaCtl(int i, u16 v); void fifoPush(int i, u32 v); void raise(int b) { s.iff |= 1 << b; irqLine = s.ime && (s.ie & s.iff); }
  void apu(int n); void apuSeq(); void apuW(u32 a, u16 v, u16 m); void trig(int i); void apuOut(int n);
  void draw(); void bgText(int n, u16* o); void bgAff(int n, u16* o, int mode); void objs(u16* o, u8* at); u16 ioR(u32 a) const { return s.io[a >> 1]; }
};
