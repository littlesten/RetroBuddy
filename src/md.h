// Mega Drive core.
#pragma once
#include "m68k.h"
#include "z80.h"
#include "mdsound.h"
struct MdState {
  M68kState cpu; Z80State z; YmState ym; PsgState psg; s64 t68, tz, ts, tym; u32 frame; s32 line;
  u8 busReq, zReset, bankN; u16 bank; u8 ioData[3], ioCtl[3], thCnt[2]; s64 thAt[2]; u32 keys; u8 sramOn, map[8];
  u8 reg[32]; u16 addr, code, ctl1; u8 pend, vint, hint, fillWait, dmaBusy, sprOver, sprHit, field, zirq, latched, hintCnt; u16 hvLatch, lastW; u32 pad;
  u8 vram[0x10000]; u16 cram[64], vsram[64]; u8 ram[0x10000], zram[0x2000];
  u8 sram[0x10000];      // last
};
class MegaDrive : public Core {
public:
  MegaDrive(); bool load(const std::vector<u8>&, std::string&) override; void reset() override; void runFrame() override; void setKeys(u32 m) override { if ((m & 3) == 3) m &= ~3u; if ((m & 12) == 12) m &= ~12u; s.keys = m; } void setSampleRate(double hz) override { spp = mclk() / hz; rate = hz; }
  size_t stateSize() const override { return offsetof(MdState, sram) + sramSize; } void saveState(u8*) const override; void loadState(const u8*) override; void setOptions(const CoreOptions&) override; const u32* picture(int& w, int& h) const override { w = fw; h = fh; return front; } double aspect() const override { return 4.0 / 3; } double fps() const override { return mclk() / (3420.0 * lines()); }
  std::vector<u8> saveData() const override; void loadSave(const std::vector<u8>&) override; std::vector<MemRegion> memory() override; MdState s; std::vector<u8> rom;
private:
  struct Cpu : M68k { MegaDrive* m; u16 r16(u32 a) override { return m->rd16(a); } u8 r8(u32 a) override { return m->rd8(a); } void w16(u32 a, u16 v) override { m->wr16(a, v); } void w8(u32 a, u8 v) override { m->wr8(a, v); } void irqAck(int l) override; void busReset() override; void tasWrite(u32 a, u8 v) override { if (a >= 0xE00000) (void)0; } } cpu;
  struct Snd : Z80 { MegaDrive* m; u8 rd(u16 a) override { return m->zrd(a); } void wr(u16 a, u8 v) override { m->zwr(a, v); } } z; Ym2612 ym; Psg psg;
  u32 front[320 * 240], back[320 * 240]; int fw = 320, fh = 224; u32 pal[3][512]; int look = -1, region = 0; bool pal50 = false, japan = false; u32 sramA = 0, sramB = 0, sramSize = 0; bool sramOdd = false; double spp = 53693175.0 / 48000, rate = 48000, sph = 0, acL = 0, acR = 0, acN = 0, lpL = 0, lpR = 0, hpL = 0, hpR = 0; int yl = 0, yr = 0, pv = 0; s64 tpsg = 0;
  double mclk() const { return pal50 ? 53203424.0 : 53693175.0; } int lines() const { return pal50 ? 313 : 262; } s64 now() const { return s.t68 + cpu.cyc * 7; }
  u16 rd16(u32 a); u8 rd8(u32 a); void wr16(u32 a, u16 v); void wr8(u32 a, u8 v); u16 romW(u32 a); u8 zrd(u16 a); void zwr(u16 a, u8 v); u8 ioR(u32 a); void ioW(u32 a, u8 v); u8 padR(int p); u8 sramRd(u32 a); void sramWr(u32 a, u8 v); void setRegion();
  void run68(s64 t); void runZ(s64 t); void sound(s64 t); void irqs(); u16 vdpR(u32 a); void vdpW(u32 a, u16 v); void ctlW(u16 v); void dataW(u16 v); u16 status(); u16 hv(); void dma68(); void dmaFill(u16 v); void dmaCopy(); void memW(u16 v); void render(int l); void plane(int which, int l, u8* o); void window(int l, int x0, int x1, u8* o); void sprites(int l, u8* o); void tile(u16 e, int row, u8* o, int n); bool blank() const { return s.line >= height() || !(s.reg[1] & 64); } int height() const { return s.reg[1] & 8 ? 240 : 224; }
};
