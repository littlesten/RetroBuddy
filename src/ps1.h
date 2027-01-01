// PlayStation core, written for RetroBuddy from the public hardware documentation (psx-spx).
#pragma once
#include "core.h"
#include "disc.h"
#include <cstddef>
#include <cstring>
#include <functional>
#include <algorithm>
enum { EV_LINE, EV_HBL, EV_TIM, EV_DMA, EV_CDCMD, EV_CD2, EV_CDREAD, EV_CDIRQ, EV_SIO, EV_ACK, EV_MDEC, EV_N };
enum { IRQ_VBL, IRQ_GPU, IRQ_CD, IRQ_DMA, IRQ_T0, IRQ_T1, IRQ_T2, IRQ_SIO0, IRQ_SIO1, IRQ_SPU, IRQ_PIO };
const s64 NEVER = (s64)1 << 60;
struct P1Cpu { u32 r[32], hi, lo, pc, npc, sr, cause, epc, bada, tar, c0[16], dr, dv, bd, bt, cacheCtl, brPc; s64 mdEnd, gteEnd; u32 itag[256], icode[1024]; };
struct P1Gte { s16 v[4][3]; u8 rgbc[4]; u16 otz; s16 ir[4]; s16 sxy[3][2]; u16 sz[4]; u8 rgb[4][4]; s32 mac[4]; u32 lzcs, lzcr; s16 rt[3][3], lm[3][3], cm[3][3]; s32 tr[3], bk[3], fc[3], ofx, ofy; u16 h; s16 dqa; s32 dqb; s16 zsf3, zsf4; u32 flag; };
struct P1Gpu {
  u32 stat, buf[16], n, need, readLatch, readFirst, tw, areaTL, areaBR, offs, dispStart, hr, vr; s64 busy; u8 cmd, mode, allow2m, polyShade; u8 maskSet, maskChk, rectX, rectY, field, vbl, hbl, seen; u16 clut[256]; u32 clutKey;
  u16 tx, ty, tw_, th, cx, cy; u32 polyC, polyV; u8 polyHave, polyColour, dispOff, pad0; s32 line, x0, y0, x1, y1, ox, oy; u32 vfrac; s64 lineAt; u16 disp1, disp2; s32 baseX, baseY, movedFor; };
struct P1Voice { u32 cur, count, loopAddr; s16 hist[2], samp[31]; u8 pos, flags, loopSet, phase; s16 out; s32 env; u32 envCnt; s32 volL, volR; u32 swL, swR; u8 pend, pad1[3]; };
struct P1Spu { u16 reg[0x200]; P1Voice v[24]; u32 kon, koff, endx, tsa, revCur, capPos, noiseT; s32 mvL, mvR; u32 msL, msR; s16 noise; u16 stat; u8 irq, half; s16 revIn[2][64], revOut[2][64]; u32 revPos; s64 at; u16 fifo[32]; u32 fifoN; };
struct P1Cd {
  u8 idx, ie, irq, stat, mode, file, chan, cmd, cmdBusy, reading, playing, muted, setlocPend, par[16], parN, res[16], resN, resPos, vol[4], volNew[4], cmd2, seekThen, adpMute, headValid, sector0;
  u8 q[4][20]; u8 qn; s32 lba, setloc, seekTo; u8 head[8]; u32 dataPos, dataLen, dataOff; u8 want; u8 sec[2352], buf[2352]; u8 secNew, xaPlaying, lastTrack, wantAuto, bfrd, pad2; s16 xaHist[4]; u32 xaRate; u32 xaPhase; s16 xaPrev[2][4]; s16 fifo[16384][2]; u32 fr, fw; s16 peak; u8 lid, spin; s32 track; s64 visAt, motorAt, skipAt, playAt; u32 nread; s32 skipN; s8 skip; u8 spd, hush, failErr, flip, pad3[3]; };
struct P1Mdec { u32 cmd, left, cnt; u8 mode, sgn, b15, depth, enIn, enOut, stage, held; u8 qy[64], qc[64]; s16 scale[64]; u32 tablePos; s16 blk[6][64]; s32 blkNo, k, qs; u32 out[128], outN, outAt, mbPos; u32 inq[32], inN; u16 buf[64]; u32 bufPos; };
struct P1Dma { u32 madr, bcr, chcr; };
struct P1Tim { u32 cnt, mode, target; u8 done, pad[3]; u32 frac, hold, pad2; s64 at; };
struct P1Pad { u8 sel, step, cmd, cfg, analog, locked, rumble[2], map[6], arg; u32 keys; u8 ax[4]; };
struct P1Card { u8 step, cmd, flag, sum, last; u16 addr, pos; u8 buf[128]; };
struct P1Sio { u16 mode, ctrl, baud; u8 rx, rxHave, tx, busy, dev, ackLvl, irq, port, ackNext, txHave, txNext, txOn, rxq[8]; };
struct Ps1State {
  s64 cyc, evAt, ev[EV_N]; u32 istat, imask, memctl[9], ramSize, dpcr, dicr; P1Cpu cpu; P1Gte gte; P1Gpu gpu; P1Spu spu; P1Cd cd; P1Mdec mdec; P1Dma dma[7]; P1Tim tim[3]; P1Sio sio; P1Pad pad[2]; P1Card card[2]; u32 llAddr, frame, booted, discNo; s64 dmaAt[7]; u8 dmaFin[8]; u32 mdecPart, mdecIn; u8 scratch[1024];
  u8 ram[0x200000]; u16 vram[512][1024]; u8 sram[0x80000];
};
class Ps1 : public Core {
public:
  Ps1(const std::string& biosDir = ""); bool load(const std::vector<u8>& exe, std::string& err) override; bool loadFile(const std::string& path, std::string& err) override; bool setBios(const std::vector<u8>& b); void reset() override; void runFrame() override;
  void setKeys(u32 m) override; void setSticks(const s16* v) override; void setSampleRate(double hz) override { rate = hz; }
  size_t stateSize() const override { return sizeof(Ps1State) + 4; } void saveState(u8* p) const override; void loadState(const u8* p) override; void setOptions(const CoreOptions&) override; const u32* picture(int& w, int& h) const override { w = fw; h = fh; return front.data(); } double aspect() const override { return 4.0 / 3; } double fps() const override;
  std::vector<u8> saveData() const override { return cards[0]; } void loadSave(const std::vector<u8>& d) override; bool big() const override { return true; } void loadSave2(const std::vector<u8>& d); std::vector<MemRegion> memory() override; 
  int discs() const override { return std::max(1, (int)discNames.size()); } int disc() const override { return (int)s->discNo; } bool setDisc(int n) override;
  std::unique_ptr<Ps1State> s; std::function<void(char)> tty; bool fastBoot = true, slot2 = false; char region = 'A';      // slot2: a second memory card, for tests. The app only keeps the first, so games are told the other slot is empty
  std::vector<u8> bios;
  bool insert(const std::string& path) { std::string e; bool ok = dsk.open(upath(path), e); cdReset(); return ok; }      // tests: a disc in the drive next to a loaded program
  int waiting() const override; std::string report() override; void setLog(std::function<void(const std::string&)> f) override;
  void writeVram(const char* f) const; u32 peek(u32 a);
private:
  // notes for the log: not part of the console, so never saved
  struct Note { s64 t; u32 pc; s32 lba; u8 kind, a[6], n; }; Note notes[96] = {}; u32 noteN = 0, framePc[64] = {}, frameN = 0, sectors = 0; std::function<void(const std::string&)> logTo; std::string ttyLine; int faults = 0;
  void note(u8 kind, std::initializer_list<int> v) { Note& q = notes[noteN++ % 96]; q = {s->cyc, s->cpu.pc, s->cd.lba, kind, {}, 0}; for (int x : v) if (q.n < 6) q.a[q.n++] = (u8)x; } void faultNote(u32 code, u32 pc);
  bool shown = false; int blankN = 0, quietN = 0; u32 sectorsWas = 0; s64 discAt = 0; void lookOut(size_t from);      // whether there's anything to see or hear. Not part of the console either
  std::vector<u8> exe; Disc dsk; std::vector<std::string> discNames; std::vector<u8> cards[2]; std::vector<u32> front; int fw = 320, fh = 240; double rate = 48000, rsPos = 0; s16 rsH[2][4] = {}; CoreOptions opt; std::string biosDir; bool frameDone = false, fault = false; 
  s64 vclk() const { return s->gpu.stat >> 20 & 1 ? 53203425 : 53693175; }
  // processor and bus
  void run(); void events(); void at(int e, s64 when) { s->ev[e] = when; if (when < s->evAt) s->evAt = when; } void kick() { s->evAt = s->cyc; } void irq(int n) { s->istat |= 1u << n; irqLine(); } void irqLine() { bool on = s->istat & s->imask; u32 c = s->cpu.cause; s->cpu.cause = on ? c | 0x400 : c & ~0x400u; if (on) kick(); }
  u32 ready[1024];      // which address each word of the instruction cache was last fetched for, to find it quickly. 1 for none; worked out again after loading a state
  void exception(u32 code, u32 pc, u32 ce = 0); void enter(u32 pc, u32 npc) { s->cpu.pc = pc; s->cpu.npc = npc; } u32 slowR(u32 a, int size); void slowW(u32 a, u32 v, int size); u32 ioR(u32 a, int size); void ioW(u32 a, u32 v, int size); u32 fetchMiss(u32 pc); void loadExe(); void bootHook();
  void gteOp(u32 op); u32 gteR(int r); void gteW(int r, u32 v); void gteCtl(int r, u32 v); u32 gteCtlR(int r);
  // timers, dma, controller port
  void timSync(int i); void timAdd(int i, u32 n); void timNext(); void timIrq(int i); u32 dotDiv() const; bool timGate(int i) const;
  void dmaStart(int c); void dmaGo(); void dmaEnd(int c); void dmaW(u32 a, u32 v); u32 dmaR(u32 a); void dmaGpu(); void dmaMdec(); void dmaBlock(int c); void dmaBad() { if (!(s->dicr & 0x8000)) { s->dicr |= 0x8000; if (!(s->dicr >> 31)) { s->dicr |= 0x80000000u; irq(IRQ_DMA); } } } u32& ramW(u32 a) { return *(u32*)(s->ram + (a & 0x1FFFFC)); }
  u32 sioR(u32 a); void sioW(u32 a, u16 v); void sioStart(); u8 padByte(int p, u8 in, bool& ack); u8 cardByte(int p, u8 in, bool& ack); void sioEvent(); u32 padKeys = 0; u8 axes[4] = {128, 128, 128, 128};
  // graphics
  void gp0(u32 v); void gp1(u32 v); u32 gpuRead(); u32 gpuStat(); void gpuReset(); void draw(); void lineEvent(); void hblEnd(); void present(); void poly(); void rect(); void lineSeg(u32 c0, u32 v0, u32 c1, u32 v1); void tri(const struct GVert* a, const GVert* b, const GVert* c, u32 cmd); void fill(); void copyVV(); void setTpage(u32 v); void loadClut(u32 c); void cost(s64 c) { s64& b = s->gpu.busy; b = std::max(b, s->cyc) + c; } bool skipLine(int y) const; void vramPut(u16 v); int lines() const { return s->gpu.stat >> 20 & 1 ? ((s->gpu.stat >> 22 & 1) ? 313 - s->gpu.field : 314) : ((s->gpu.stat >> 22 & 1) ? 263 - s->gpu.field : 263); }
  // sound
  void spuSync(); void spuStep(); u16 spuR(u32 a); void spuW(u32 a, u16 v); void spuReset(); void voiceBlock(int i); void spuIrq(u32 a) { if ((s->spu.reg[0xD5] & 0x8040) == 0x8040 && a >> 3 == s->spu.reg[0xD2] && !s->spu.irq) { s->spu.irq = 1; s->spu.stat |= 64; irq(IRQ_SPU); } } void reverb(s32 inL, s32 inR, s32& oL, s32& oR); void emit(s16 l, s16 r); void spuPut(u16 v);
  // disc drive
  u32 cdR(u32 a); void cdW(u32 a, u8 v); void cdCmd(); void cdSecond(); void cdSector(); void cdReset(); void cdQueue(u8 type, std::initializer_list<int> r); void cdDeliver(); void cdSeek(int then); void cdFail(u8 e, s64 t); void cdErr(u8 st, u8 e); void xaSector(const u8* d); void cdPush(s16 l, s16 r) { auto& c = s->cd; if (((c.fw + 1) & 16383) == c.fr) return; if (c.fr == c.fw) c.playAt = s->cyc + 300 * 768;      /* a short wait, so that the next sector always arrives before this one runs out */
     c.fifo[c.fw][0] = l; c.fifo[c.fw][1] = r; c.fw = (c.fw + 1) & 16383; } u8 cdByte(); u8 cdStat() const; void cdStop(); void useBios(); bool hurry() const { return opt.quick && !(s->cd.mode & 0x40); } void subq(int lba, u8* q);
  // video decoder
  void mdecW(u32 v); void mdecCtl(u32 v); u32 mdecStat(); void mdecHalf(u16 h); void mdecCmd(u32 v); void mdecRun(); void mdecPush(); s32 mdecPlace() const; void idct(s16* b); bool mdecWants() const; u32 mdecPop();
};
bool ps1Region(const std::string& path, char& region);
