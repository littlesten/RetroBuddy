// PlayStation: ties the parts together. Timers, DMA, the controller and memory card port, starting programs and drawing the finished picture.
#include "ps1.h"
#include "miniz.h"
#include <cmath>
extern const unsigned char openBiosZ[]; extern const unsigned openBiosZSize;
static void formatCard(std::vector<u8>& c) {
  c.assign(0x20000, 0); auto sum = [&](int f) { u8 x = 0; for (int i = 0; i < 127; i++) x ^= c[f * 128 + i]; c[f * 128 + 127] = x; }; c[0] = 'M'; c[1] = 'C'; sum(0);
  for (int i = 1; i < 16; i++) { c[i * 128] = 0xA0; c[i * 128 + 8] = c[i * 128 + 9] = 0xFF; sum(i); } for (int i = 16; i < 36; i++) { memset(&c[i * 128], 0xFF, 4); c[i * 128 + 8] = c[i * 128 + 9] = 0xFF; sum(i); } memcpy(&c[63 * 128], &c[0], 128);
}
Ps1::Ps1(const std::string& dir) : s(new Ps1State), biosDir(dir) { for (auto& c : cards) formatCard(c); front.assign(640 * 512, 0xFF000000u); useBios(); reset(); }
bool Ps1::setBios(const std::vector<u8>& b) { if (b.size() != 0x80000) return false; bios = b; reset(); return true; }
void Ps1::useBios() {      // the user's own when they ask for it and it's there, otherwise the free one built in
  fastBoot = true; if (opt.bios && !biosDir.empty()) { const char* n = region == 'E' ? "scph5502.bin" : region == 'I' ? "scph5500.bin" : "scph5501.bin"; std::error_code e; for (fs::directory_iterator it(upath(biosDir), e), end; !e && it != end; it.increment(e)) { std::vector<u8> b; if (lower(pstr(it->path().filename())) == n && readFile(it->path(), b, 0x80000) && b.size() == 0x80000) { bios = b; fastBoot = false; return; } } }
  bios.assign(0x80000, 0); mz_ulong n = 0x80000; mz_uncompress(bios.data(), &n, openBiosZ, openBiosZSize);
}
bool Ps1::load(const std::vector<u8>& d, std::string& err) {
  if (d.size() < 0x800 || memcmp(d.data(), "PS-X EXE", 8)) { err = "This isn't a PlayStation program."; return false; } u32 to, n; memcpy(&to, &d[0x18], 4); memcpy(&n, &d[0x1C], 4); if ((to & 0x1FFFFFFF) < 0x8000 || (to & 0x1FFFFF) + (u64)n > 0x200000) { err = "This program is damaged."; return false; }
  exe = d; dsk = Disc(); discNames.clear(); region = 'A'; if (d.size() > 0x71 + 14) { std::string t((const char*)&d[0x4C], 60); if (t.find("Euro") != t.npos) region = 'E'; } title = "PlayStation program"; useBios(); reset(); return true;
}
bool Ps1::loadFile(const std::string& path, std::string& err) {
  std::string x = lower(pstr(upath(path).extension())); if (x == ".exe" || x == ".psexe" || x == ".ps-exe") { std::vector<u8> d; if (!readFile(upath(path), d)) { err = "The program couldn't be opened."; return false; } return load(d, err); }
  auto set = discSet(path); if (set.empty()) { err = "None of the discs in this list could be found."; return false; } int n = 0; for (size_t i = 0; i < set.size(); i++) if (set[i] == path) n = (int)i;
  Disc d; if (!d.open(upath(set[n]), err)) return false; dsk = d; discNames = set; exe.clear(); char r = dsk.region(); region = opt.region ? " EAI"[opt.region & 3] : r ? r : 'A'; title = pstr(upath(path).stem()); useBios(); reset(); s->discNo = (u32)n; return true;
}
bool Ps1::setDisc(int n) { if (n < 0 || n >= (int)discNames.size()) return false; Disc d; std::string e; if (!d.open(upath(discNames[n]), e)) return false; dsk = d; s->discNo = (u32)n; s->cd.lid = 2; s->cd.stat = 0x10; s->cd.reading = s->cd.playing = 0; at(EV_CDREAD, NEVER); at(EV_CD2, s->cyc + 33868800ll * 2); cdQueue(5, {0x11, 8}); return true; }
void Ps1::reset() {
  u32 dn = s->discNo; memset(s.get(), 0, sizeof(Ps1State)); s->discNo = dn < discNames.size() ? dn : 0; for (auto& e : s->ev) e = NEVER; for (auto& e : s->dmaAt) e = NEVER; s->dpcr = 0x07654321; s->cpu.pc = 0xBFC00000; s->cpu.npc = 0xBFC00004; s->cpu.sr = 0x400000; s->cpu.cacheCtl = 0x1E988; s->gte.lzcr = 32;
  static const u32 M[9] = {0x1F000000, 0x1F802000, 0x13243F, 0x3022, 0x13243F, 0x200931E1, 0x20843, 0x70777, 0x31125}; memcpy(s->memctl, M, sizeof M); s->ramSize = 0xB88; s->sio.baud = 0x88; gpuReset(); spuReset(); cdReset(); s->mdec.bufPos = 64; s->mdec.k = -1; at(EV_LINE, 0); for (auto& c : s->card) c.flag = 8; for (auto& q : s->pad) { memset(q.map, 0xFF, 6); memset(q.ax, 128, 4); } s->pad[0].analog = opt.analog != 0; std::fill(ready, ready + 1024, 1u); kick(); audio.clear(); shown = false; blankN = 8; quietN = 0; discAt = 0;
}
void Ps1::loadExe() {
  auto w = [&](int o) { u32 v; memcpy(&v, &exe[o], 4); return v; }; u32 pc = w(0x10), gp = w(0x14), to = w(0x18), n = w(0x1C), bz = w(0x28), bn = w(0x2C), sp = w(0x30) + w(0x34);
  n = (u32)std::min<size_t>(n, exe.size() - 0x800); memcpy(s->ram + (to & 0x1FFFFF), &exe[0x800], std::min<size_t>(n, 0x200000 - (to & 0x1FFFFF))); if (bn) { bz &= 0x1FFFFF; memset(s->ram + bz, 0, std::min<u32>(bn, 0x200000 - bz)); }
  P1Cpu& c = s->cpu; c.npc = pc; c.r[28] = gp; if (sp) c.r[29] = c.r[30] = sp; c.r[31] = 0; c.r[4] = 1; c.r[5] = 0;
}
void Ps1::bootHook() { s->booted = 1; if (!exe.empty()) loadExe(); else if (fastBoot) s->cpu.npc = s->cpu.r[31]; }
// ---- events
void Ps1::events() {
  Ps1State& S = *s;
  for (int guard = 0; guard < 64; guard++) {
    int k = -1; s64 b = S.cyc + 1; for (int i = 0; i < EV_N; i++) if (S.ev[i] < b) { b = S.ev[i]; k = i; } if (k < 0) break; S.ev[k] = NEVER;
    switch (k) { case EV_LINE: lineEvent(); break; case EV_HBL: hblEnd(); break; case EV_TIM: for (int i = 0; i < 3; i++) timSync(i); timNext(); break; case EV_DMA: dmaGo(); break; case EV_CDCMD: cdCmd(); break; case EV_CD2: cdSecond(); break; case EV_CDREAD: cdSector(); break; case EV_CDIRQ: cdDeliver(); break; case EV_SIO: sioEvent(); break;
      case EV_ACK: if (S.sio.ackLvl) S.sio.ackLvl = 0; else { S.sio.ackLvl = 1; at(EV_ACK, S.cyc + 100); if (S.sio.ctrl & 0x1000) { if (!S.sio.irq) irq(IRQ_SIO0); S.sio.irq = 1; } } break; case EV_MDEC: S.mdec.stage = 2; mdecRun(); dmaMdec(); break; }
  }
  S.evAt = NEVER; for (auto e : S.ev) S.evAt = std::min(S.evAt, e);
}
// ---- timers
u32 Ps1::dotDiv() const { static const u8 D[4] = {10, 8, 5, 4}; return s->gpu.stat >> 16 & 1 ? 7 : D[s->gpu.stat >> 17 & 3]; }
bool Ps1::timGate(int i) const { const P1Tim& t = s->tim[i]; if (!(t.mode & 1)) return true; u32 m = t.mode >> 1 & 3; if (i == 2) return m == 1 || m == 2; bool b = i ? s->gpu.vbl : s->gpu.hbl; return m == 0 ? !b : m == 1 ? true : m == 2 ? b : (t.done & 2); }
void Ps1::timIrq(int i) { P1Tim& t = s->tim[i]; if (!(t.mode & 64) && (t.done & 1)) return; t.done |= 1; if (t.mode & 128) { t.mode ^= 0x400; if (t.mode & 0x400) return; } irq(IRQ_T0 + i); }
void Ps1::timAdd(int i, u32 n) {
  P1Tim& t = s->tim[i]; while (n) {
    if (t.hold) { t.hold = 0; n--; if (!n) break; } if (t.cnt == t.target && (t.mode & 8) && t.target) { t.cnt = 0; n--; t.hold = 1; continue; } else if (t.cnt >= 0xFFFF) { t.cnt = 0; n--; if (!t.target) { t.mode |= 0x800; if (t.mode & 16) timIrq(i); } if (!n) break; }
    if (!t.target && (t.mode & 8)) { t.cnt = 0; t.mode |= 0x800; if (t.mode & 16) timIrq(i); return; }
    u32 lim = t.cnt < t.target ? t.target : 0xFFFF, k = std::min(n, lim - t.cnt); t.cnt += k; n -= k; if (!k) continue; if (t.cnt == t.target) { t.mode |= 0x800; if (t.mode & 16) timIrq(i); if ((t.mode & 8) && (i == 2 ? t.mode & 0x200 : t.mode & 0x100)) { t.cnt = 0; continue; } } if (t.cnt == 0xFFFF) { t.mode |= 0x1000; if (t.mode & 32) timIrq(i); }
  }
}
void Ps1::timSync(int i) {
  P1Tim& t = s->tim[i]; s64 d = s->cyc - t.at; if (d <= 0) return; t.at = s->cyc; if (!timGate(i)) return; u32 n;
  if (i == 0 && (t.mode & 0x100)) { u64 per = 33868800ull * dotDiv(), a = t.frac + (u64)d * (u64)vclk(); n = (u32)(a / per); t.frac = (u32)(a % per); } else if (i == 1 && (t.mode & 0x100)) return; else if (i == 2 && (t.mode & 0x200)) { u64 a = t.frac + (u64)d; n = (u32)(a >> 3); t.frac = a & 7; } else n = (u32)d;
  timAdd(i, n);
}
void Ps1::timNext() {
  s64 b = NEVER; for (int i = 0; i < 3; i++) { P1Tim& t = s->tim[i]; if (!(t.mode & 48) || (!(t.mode & 64) && (t.done & 1)) || !timGate(i) || (i == 1 && (t.mode & 0x100))) continue;
    u32 n = ~0u; if (t.mode & 16) { u32 z = t.cnt < t.target ? t.target - t.cnt : (t.mode & 8) && t.cnt == t.target ? t.target + 2 : 0x10000 - t.cnt + t.target; n = std::min(n, z + t.hold); } if ((t.mode & 32) && (!(t.mode & 8) || t.cnt > t.target || t.target == 0xFFFF)) n = std::min(n, t.cnt < 0xFFFF ? 0xFFFF - t.cnt : 0x10000u); if (n == ~0u) continue; if (!n) n = 1;
    s64 c = i == 0 && (t.mode & 0x100) ? (s64)(((u64)n * 33868800ull * dotDiv() - t.frac) / (u64)vclk()) + 1 : i == 2 && (t.mode & 0x200) ? (s64)n * 8 - t.frac : n; b = std::min(b, std::max(t.at, s->cyc) + c); }
  s->ev[EV_TIM] = NEVER; at(EV_TIM, b);
}
// ---- scanlines
void Ps1::lineEvent() {
  P1Gpu& g = s->gpu; bool pal = g.stat >> 20 & 1; u64 per = ((u64)(pal ? 6812 : 6825) * 33868800ull << 15) / (u64)vclk() + g.vfrac; g.vfrac = per & 0xFFFF; s64 t0 = g.lineAt; g.lineAt += (s64)(per >> 16); at(EV_LINE, g.lineAt);
  for (int i = 0; i < 3; i++) timSync(i); if (s->tim[0].mode & 0x100) s->tim[0].frac = 0; u32 x1 = g.hr & 0xFFF, x2 = g.hr >> 12 & 0xFFF; u32 vis = x2 > x1 ? std::min<u32>(x2 - x1, 3200) : 0; s64 hb = (s64)((3410 - vis) * 33868800ull / (u64)vclk()); g.hbl = 1; if (vis && x2 <= 3412) { at(EV_HBL, t0 + std::max<s64>(hb, 100)); if (s->tim[1].mode & 0x100 && timGate(1)) timAdd(1, 1); }
  P1Tim& t = s->tim[0]; if (t.mode & 1) { u32 m = t.mode >> 1 & 3; if (m == 1 || m == 2) { t.cnt = 0; } else if (m == 3) t.done |= 2; }
  int n = lines(); if (++g.line >= n) { g.line = 0; if (!g.seen) { frameDone = true; } g.seen = 0; }
  int y1 = g.vr & 1023, y2 = std::min<int>(g.vr >> 10 & 1023, n - 1); /* past the last line a real console would never signal the end of the picture; some homebrew relies on emulators doing so */ bool v = !(g.line >= y1 && g.line < y2); if (y1 >= y2) v = true;
  if (v && !g.vbl && g.line >= y1) { irq(IRQ_VBL); if (g.stat >> 22 & 1) { g.field ^= 1; } else g.field = 0; if (!g.seen) { frameDone = true; g.seen = 1; } }
  if (v != (bool)g.vbl) { g.vbl = v; P1Tim& q = s->tim[1]; if (v && (q.mode & 1)) { u32 m = q.mode >> 1 & 3; if (m == 1 || m == 2) q.cnt = 0; else if (m == 3) q.done |= 2; } }
  timNext(); spuSync(); if (frameDone) kick();
}
void Ps1::hblEnd() { timSync(0); s->gpu.hbl = 0; timNext(); }
double Ps1::fps() const { bool pal = s->gpu.stat >> 20 & 1, il = s->gpu.stat >> 22 & 1; return (double)vclk() / (pal ? 3406.0 * (il ? 312.5 : 314) : 3412.5 * (il ? 262.5 : 263)); }
void Ps1::runFrame() { frameDone = false; size_t from = audio.size(); kick(); run(); spuSync(); present(); lookOut(from); s->frame++; framePc[frameN++ & 63] = s->cpu.pc; }
void Ps1::lookOut(size_t from) {
  bool black = true; if (!s->gpu.dispOff) for (int y = fh / 32; y < fh && black; y += 5) { const u32* p = &front[(size_t)y * fw]; for (int x = y % 7; x < fw; x += 7) if (p[x] & 0xF8F8F8) { black = false; break; } }
  bool quiet = !muted; for (size_t i = from; i < audio.size() && quiet; i += 2) quiet = std::abs((int)audio[i]) < 24; quietN = quiet ? quietN + 1 : 0; if (black) blankN++; else { blankN = 0; shown = true; }
  if (sectors != sectorsWas || s->cd.seekThen || s->cd.cmdBusy || s->cd.reading) { sectorsWas = sectors; discAt = s->cyc; }
}
int Ps1::waiting() const {
  if (blankN < 8 || blankN > 5400) return READY; if (!shown) return STARTING;      // give up after a minute and a half: by then something has gone wrong, and it shouldn't be hidden
  return quietN >= 8 && (s->gpu.dispOff || s->cyc - discAt < 33868800) ? LOADING : READY;
}
void Ps1::present() {
  P1Gpu& g = s->gpu; bool pal = g.stat >> 20 & 1, il = (g.stat >> 19 & 1) && (g.stat >> 22 & 1), deep = g.stat >> 21 & 1; static const int W[4] = {256, 320, 512, 640}; int nom = g.stat >> 16 & 1 ? 368 : W[g.stat >> 17 & 3], div = (int)dotDiv();
  int x1 = g.hr & 0xFFF, x2 = g.hr >> 12 & 0xFFF, y1 = g.vr & 1023, y2 = g.vr >> 10 & 1023, dw = ((std::max(0, x2 - x1) / div) + 2) & ~3, dh = std::max(0, y2 - y1); int w = std::min(640, std::max(nom, dw <= nom + 24 ? dw : nom)), h = pal ? (dh > 264 ? 288 : dh > 244 ? 256 : 240) : 240;
  int cx = x1 / div + dw / 2, cy = y1 + dh / 2; if (std::abs(cx - g.baseX) > 40 || std::abs(cy - g.baseY) > 24 || !g.baseY) { g.baseX = cx; g.baseY = cy; g.movedFor = 0; } else if (cx != g.baseX || cy != g.baseY) { if (++g.movedFor > 90) { g.baseX = cx; g.baseY = cy; g.movedFor = 0; } } else g.movedFor = 0;
  int ox = w / 2 - dw / 2 + cx - g.baseX, oy = h / 2 - dh / 2 + cy - g.baseY, vs = il ? 2 : 1; fw = w; fh = h * vs; if (g.dispOff || dw < fw || dh * vs < fh || ox > 0 || oy > 0 || ox + dw < fw || oy + dh < h) std::fill(front.begin(), front.begin() + (size_t)fw * fh, 0xFF000000u); if (g.dispOff) return;
  int sx = g.dispStart & 1023, sy = g.dispStart >> 10 & 511; for (int y = 0; y < dh * vs; y++) {
    int ty = oy * vs + y; if (ty < 0 || ty >= fh) continue; const u16* r = s->vram[(sy + y) & 511]; int a = std::max(0, -ox), b = std::min(dw, fw - ox); if (a >= b) continue; u32* o = &front[(size_t)ty * fw + ox + a]; b -= a;
    if (deep) for (int x = 0; x < b; x++) { int k = sx * 2 + (x + a) * 3; auto by = [&](int k) { u16 q = r[(k >> 1) & 1023]; return (u32)(k & 1 ? q >> 8 : q & 255); }; o[x] = 0xFF000000u | by(k) << 16 | by(k + 1) << 8 | by(k + 2); }
    else { auto row = [](u32* o, const u16* q, int n) { for (int x = 0; x < n; x++) { u32 c = q[x], v = (c & 31) << 19 | (c & 0x3E0) << 6 | (c >> 7 & 0xF8); o[x] = 0xFF000000u | v | (v >> 5 & 0x070707); } }; int f = (sx + a) & 1023, n = std::min(b, 1024 - f); row(o, r + f, n); if (n < b) row(o + n, r, b - n); } }
}
// ---- DMA
static const int DMAEND = 1;
u32 Ps1::dmaR(u32 a) { u32 c = a >> 4 & 7; if (c == 7) return (a & 15) == 0 ? s->dpcr : (a & 15) == 4 ? s->dicr : (a & 15) == 8 ? 0x7FFAC68B : 0x00FFFFF7; P1Dma& d = s->dma[c]; switch (a & 15) { case 0: return d.madr; case 4: return d.bcr; default: return d.chcr; } }
void Ps1::dmaW(u32 a, u32 v) {
  u32 c = a >> 4 & 7; if (c == 7) { if ((a & 15) == 0) { u32 was = s->dpcr; s->dpcr = v; for (int i = 0; i < 7; i++) if ((v & ~was) >> (i * 4 + 3) & 1 && (s->dma[i].chcr >> 24 & 1)) dmaStart(i); } else if ((a & 15) == 4) { u32 was = s->dicr, f = was & 0x7F000000 & ~v; s->dicr = (v & 0xFF803F) | f; if ((s->dicr & 0x8000) || ((s->dicr >> 23 & 1) && f)) { s->dicr |= 0x80000000u; if (!(was >> 31)) irq(IRQ_DMA); } } return; }
  P1Dma& d = s->dma[c]; switch (a & 15) { case 0: d.madr = v & 0xFFFFFF; break; case 4: d.bcr = v; break; default: { d.chcr = c == 6 ? (v & 0x51000000) | 2 : v & 0x71770703; if (d.chcr >> 24 & 1) dmaStart((int)c); else { s->dmaAt[c] = NEVER; s->dmaFin[c] = 0; } } }
}
void Ps1::dmaEnd(int c) { s->dma[c].chcr &= ~0x11000000u; s->dmaFin[c] = 0; if (s->dicr >> (16 + c) & 1) { s->dicr |= 1u << (24 + c); if ((s->dicr >> 23 & 1) && !(s->dicr >> 31)) { s->dicr |= 0x80000000u; irq(IRQ_DMA); } } }
void Ps1::dmaBlock(int c) { if (!(s->dicr >> c & 1) || !(s->dicr >> (16 + c) & 1)) return; s->dicr |= 1u << (24 + c); if ((s->dicr >> 23 & 1) && !(s->dicr >> 31)) { s->dicr |= 0x80000000u; irq(IRQ_DMA); } }
void Ps1::dmaGo() {
  for (int c = 0; c < 7; c++) if (s->dmaAt[c] <= s->cyc) { s->dmaAt[c] = NEVER; if (s->dmaFin[c] == DMAEND) dmaEnd(c); else if (c == 2) dmaGpu(); else if (c < 2) dmaMdec(); }
  s64 b = NEVER; for (auto e : s->dmaAt) b = std::min(b, e); at(EV_DMA, b);
}
void Ps1::dmaStart(int c) {
  if (!(s->dpcr >> (c * 4 + 3) & 1)) return; P1Dma& d = s->dma[c]; u32 mode = d.chcr >> 9 & 3, bs = d.bcr & 0xFFFF, ba = d.bcr >> 16; if (!bs) bs = 0x10000; if (!ba) ba = 0x10000; u32 n = mode == 1 ? bs * ba : bs; int st = d.chcr & 2 ? -4 : 4; u32 a = d.madr & 0xFFFFFC; bool out = d.chcr & 1; s64 done = 0;
  auto fin = [&](s64 t) { s->dmaFin[c] = DMAEND; s->dmaAt[c] = s->cyc + std::max<s64>(1, t); at(EV_DMA, std::min(s->ev[EV_DMA], s->dmaAt[c])); };
  switch (c) {
  case 6: if (!(d.chcr >> 28 & 1)) return; d.chcr &= ~0x10000000u; for (u32 i = 0; i < n; i++, a -= 4) { a &= 0xFFFFFF; if (a < 0x800000) ramW(a) = i + 1 == n ? 0xFFFFFF : (a - 4) & (a ? 0x1FFFFC : 0xFFFFFC); else { dmaBad(); break; } } s->cyc += n + n / 16; dmaEnd(6); return;
  case 3: d.chcr &= ~0x10000000u; if (mode == 0) n = bs; for (u32 i = 0; i < n; i++, a += st) { u32 v = 0; for (int k = 0; k < 4; k++) v |= (u32)cdByte() << k * 8; if (!out && (a & 0xFFFFFF) < 0x800000) ramW(a) = v; } { u32 d5 = s->memctl[6], cd = s->memctl[8]; int by = (int)(d5 >> 4 & 15) + 2; if (d5 & 256) by += std::max(0, (int)(cd & 15) - 1); if (d5 & 1024) by += cd >> 8 & 15; by = std::max(by, (int)(cd >> 12 & 15) + 2); done = (s64)n * 4 * by; } s->cyc += done; dmaEnd(3); return;
  case 4: spuSync(); for (u32 i = 0; i < n; i++, a += st) if (out) { u32 v = ramW(a); spuPut((u16)v); spuPut((u16)(v >> 16)); } else { u32& q = s->spu.tsa; u32 v = 0; for (int k = 0; k < 2; k++) { spuIrq(q); v |= (u32)(s->sram[q] | s->sram[q + 1] << 8) << k * 16; q = (q + 2) & 0x7FFFE; } ramW(a) = v; }
    if (mode == 1) { d.madr = a & 0xFFFFFF; d.bcr &= 0xFFFF; } fin((s64)n * 4); return;
  case 2: s->llAddr = d.madr & 0xFFFFFF; s->dmaFin[2] = 0; s->dmaAt[2] = s->cyc + 8; at(EV_DMA, std::min(s->ev[EV_DMA], s->dmaAt[2])); return;
  case 0: case 1: s->dmaFin[c] = 0; (c ? s->mdecPart : s->mdecIn) = 0; s->dmaAt[c] = s->cyc + 8; at(EV_DMA, std::min(s->ev[EV_DMA], s->dmaAt[c])); return;
  default: fin(n * 20); }
}
void Ps1::dmaGpu() {      // feeds the graphics chip a little at a time, waiting while it's busy drawing
  P1Dma& d = s->dma[2]; if (!(d.chcr >> 24 & 1) || !(s->dpcr >> 11 & 1)) return; u32 mode = d.chcr >> 9 & 3; s64 t = 0; auto again = [&](s64 w) { s->dmaAt[2] = w; }; auto end = [&] { s->dmaFin[2] = DMAEND; s->dmaAt[2] = std::max(s->cyc + t, s->cyc + 1); }; P1Gpu& g = s->gpu;
  if (mode == 2) { for (;;) {
      u32 a = s->llAddr; if (a & 0x800000) { d.madr = a; if (a != 0xFFFFFF) dmaBad(); end(); return; }      // done once the last entry has been taken, though the chip may still be drawing it. A game may switch the channel off straight away
      if (g.busy > s->cyc + t + 200) { again(g.busy - 100); return; } if (t > 600) { again(s->cyc + t); return; }
      u32 h = ramW(a), n = h >> 24; for (u32 i = 1; i <= n; i++) gp0(ramW(a + i * 4)); s->llAddr = d.madr = h & 0xFFFFFF; t += 5 + (n ? n + 5 : 0); s->cyc += n; dmaBlock(2); } }
  u32 bs = d.bcr & 0xFFFF, ba = d.bcr >> 16; int st = d.chcr & 2 ? -4 : 4; if (!bs) bs = 0x10000; if (mode == 0) ba = 1; else if (!ba) ba = 0x10000;
  if (mode == 0) { u32 a = d.madr; for (u32 i = 0; i < bs; i++, a += st) if (d.chcr & 1) gp0(ramW(a)); else ramW(a) = gpuRead(); s->cyc += bs; t = 1; d.chcr &= ~0x10000000u; end(); return; }
  while (ba) { if (g.busy > s->cyc + t + 200) { again(g.busy - 100); d.bcr = (d.bcr & 0xFFFF) | ba << 16; return; } if (t > 1500) { again(s->cyc + t); d.bcr = (d.bcr & 0xFFFF) | ba << 16; return; } u32 a = d.madr; for (u32 i = 0; i < bs; i++, a += st) if (d.chcr & 1) gp0(ramW(a)); else ramW(a) = gpuRead(); d.madr = a & 0xFFFFFF; t += 9; s->cyc += bs; ba--; dmaBlock(2); }
  d.bcr &= 0xFFFF; end();
}
void Ps1::dmaMdec() {
  P1Mdec& m = s->mdec; P1Dma &i = s->dma[0], &o = s->dma[1]; bool again = true; s64 t = 0; auto on = [&](P1Dma& d, int c) { return (d.chcr >> 24 & 1) && (s->dpcr >> (c * 4 + 3) & 1) && !s->dmaFin[c]; }; auto left = [&](P1Dma& d) { return d.chcr >> 9 & 3 ? (u32)(d.bcr >> 16 ? d.bcr >> 16 : 0x10000) : 1u; };
  auto step = [&](P1Dma& d, int c) { u32 n = left(d) - 1; if (d.chcr >> 9 & 3) d.bcr = (d.bcr & 0xFFFF) | n << 16; if (!n) { s->dmaFin[c] = DMAEND; s->dmaAt[c] = s->cyc + t + 1; } };
  while (again) { again = false;
    while (on(o, 1) && m.enOut && m.outN) { u32 bs = o.bcr & 0xFFFF; if (!bs) bs = 0x10000; u32 a = o.madr, take = std::min(m.outN, bs - s->mdecPart); for (u32 q = 0; q < take; q++, a += 4) { u32 to = a + (u32)mdecPlace() * 4; ramW(to) = mdecPop(); } o.madr = a & 0xFFFFFF; t += take; s->mdecPart += take; if (s->mdecPart >= bs) { s->mdecPart = 0; step(o, 1); } again = true; }
    while (on(i, 0) && m.enIn && mdecWants()) { u32 bs = i.bcr & 0xFFFF; if (!bs) bs = 0x10000; u32 a = i.madr, take = std::min(std::min(32 - m.inN, m.left), bs - s->mdecIn); for (u32 q = 0; q < take; q++, a += 4) mdecW(ramW(a)); i.madr = a & 0xFFFFFF; t += take; s->mdecIn += take; if (s->mdecIn >= bs) { s->mdecIn = 0; step(i, 0); } again = true; }
  } s->cyc += t / 2; s64 b = NEVER; for (auto e : s->dmaAt) b = std::min(b, e); s->ev[EV_DMA] = NEVER; at(EV_DMA, b);
}
// ---- everything mapped at 1F801000
u32 Ps1::ioR(u32 a, int size) {
  u32 o = a & 0xFFF, v = 0, sh = (a & 3) * 8; s->cyc += 2;
  if (o < 0x24) { v = s->memctl[o >> 2]; if (o < 0x20 && o >= 8) v &= 0x2F1FFFFF; } else if (o >= 0x40 && o < 0x60) { v = sioR(a); if (size == 4) v |= sioR(a + 2) << 16; return v; } else if (o >= 0x60 && o < 0x64) v = s->ramSize; else if (o < 0x70) v = 0; else if (o < 0x74) v = s->istat; else if (o < 0x78) v = s->imask; else if (o >= 0x80 && o < 0x100) v = dmaR(a & ~3u);
  else if (o >= 0x100 && o < 0x130) { int i = o >> 4 & 3; P1Tim& t = s->tim[i]; timSync(i); switch (o & 12) { case 0: v = t.cnt; break; case 4: v = t.mode & 0x1FFF; if (!(o & 3)) t.mode &= ~0x1800u; break; case 8: v = t.target; } }
  else if (o >= 0x800 && o < 0x804) { s->cyc += size == 1 ? 5 : size * 6 - 1; bool step = s->memctl[6] >> 13 & 1; for (int i = 0; i < size; i++) v |= cdR(step ? a + i : a) << i * 8; return v; } else if (o >= 0x810 && o < 0x814) v = gpuRead(); else if (o >= 0x814 && o < 0x818) v = gpuStat(); else if (o >= 0x820 && o < 0x824) v = mdecPop(); else if (o >= 0x824 && o < 0x828) v = mdecStat();
  else if (o >= 0xC00) { spuSync(); s->cyc += size == 4 ? 36 : 15; v = spuR(a & ~1u); if (size == 4) v |= (u32)spuR(a + 2) << 16; if (size == 1 && (a & 1)) v >>= 8; return v; } else if (o >= 0x400) { v = ~0u; }
  return v >> sh;
}
void Ps1::ioW(u32 a, u32 v, int size) {
  u32 o = a & 0xFFF; if (o >= 0x800 && o < 0x804) { bool step = s->memctl[6] >> 13 & 1; for (int i = 0; i < size; i++) cdW(step ? a + i : a, (u8)(v >> i * 8)); return; } if (o >= 0xC00) { if (size == 1 && (a & 1)) return; spuSync(); spuW(a & ~1u, (u16)v); if (size == 4) spuW((a & ~1u) + 2, (u16)(v >> 16)); return; }
  if (o >= 0x40 && o < 0x60) { sioW(a & ~1u, (u16)v); if (size == 4 && (o & 15) >= 8) sioW((a & ~1u) + 2, (u16)(v >> 16)); return; } v <<= (a & 3) * 8; a &= ~3u; o &= ~3u;
  if (o < 0x24) { s->memctl[o >> 2] = o < 8 ? (v & 0xFFFFFF) | 0x1F000000 : v; return; } if (o == 0x60) { s->ramSize = v; return; } if (o == 0x70) { s->istat &= v; irqLine(); return; } if (o == 0x74) { s->imask = v & 0xFFFF07FF; irqLine(); return; } if (o >= 0x80 && o < 0x100) { dmaW(a, v); return; }
  if (o >= 0x100 && o < 0x130) { int i = o >> 4 & 3; P1Tim& t = s->tim[i]; for (int k = 0; k < 3; k++) timSync(k); switch (o & 12) { case 0: t.cnt = v & 0xFFFF; t.hold = 0; t.at = s->cyc + 2; break; case 4: t.mode = (v & 0x3FF) | 0x400 | (t.mode & 0x1800); t.cnt = 0; t.done = 0; t.frac = 0; t.hold = 0; t.at = s->cyc + 2; break; case 8: t.target = v & 0xFFFF; } timNext(); return; }
  if (o == 0x810) gp0(v); else if (o == 0x814) gp1(v); else if (o == 0x820) mdecW(v); else if (o == 0x824) mdecCtl(v);
}
// ---- controllers and memory cards
u32 Ps1::sioR(u32 a) {
  P1Sio& q = s->sio; if ((a & 0x7F) >= 0x50) return (a & 15) == 4 ? 5 : 0;
  switch (a & 15) { case 0: { u8 v = q.rxHave ? q.rxq[0] : 0xFF; if (q.rxHave) { q.rxHave--; memmove(q.rxq, q.rxq + 1, 7); } return v; } case 4: return (q.txHave ? 0u : 1u) | (q.rxHave ? 2 : 0) | (q.busy ? 0 : 4) | (q.ackLvl ? 128 : 0) | (q.irq ? 512 : 0) | (u32)q.baud << 11; case 8: return q.mode & 0x13F; case 10: return q.ctrl; case 14: return q.baud; default: return 0; }
}
void Ps1::sioStart() { P1Sio& q = s->sio; q.busy = 1; at(EV_SIO, s->cyc + std::max<int>(8, (q.baud & 0xFFFE)) * 8); }
void Ps1::sioW(u32 a, u16 v) {
  P1Sio& q = s->sio; if ((a & 0x7F) >= 0x50) return;
  switch (a & 15) { case 0: q.txHave = 1; q.txNext = (u8)v; q.txOn = q.ctrl & 1; if (!q.busy && q.txOn) { q.txHave = 0; q.tx = (u8)v; sioStart(); } break; case 8: q.mode = v & 0x13F; break;
    case 10: { u16 was = q.ctrl; q.ctrl = v & 0x3F2F; if (v & 16) { q.irq = 0; if (q.ackLvl && (q.ctrl & 0x1000)) { } } if (v & 64) { q.ctrl = 0; q.mode = 0; q.baud = 0; q.busy = q.irq = q.rxHave = q.txHave = 0; s->ev[EV_SIO] = NEVER; } if (!(q.ctrl & 2) || ((was ^ q.ctrl) & 0x2000)) { q.dev = 0; for (auto& p : s->pad) p.step = 0; for (auto& c : s->card) c.step = 0; if (!(q.ctrl & 2)) { s->ev[EV_ACK] = NEVER; q.ackLvl = 0; } } if ((q.ctrl & 1) && q.txHave && !q.busy) { q.txHave = 0; q.tx = q.txNext; sioStart(); } break; } case 14: q.baud = v; }
}
void Ps1::sioEvent() {
  P1Sio& q = s->sio; q.busy = 0; u8 r = 0xFF; bool ack = false; int p = q.ctrl >> 13 & 1; if (q.ctrl & 2) { if (!q.dev) { q.dev = q.tx == 1 ? 1 : q.tx == 0x81 ? 2 : 3; if (q.dev == 1) s->pad[p].step = 0; if (q.dev == 2) s->card[p].step = 0; } if (q.dev == 1) r = padByte(p, q.tx, ack); else if (q.dev == 2) r = cardByte(p, q.tx, ack); if (!ack) q.dev = 3; }
  if (q.rxHave > 7) q.rxHave = 7; q.rxq[q.rxHave++] = r; if ((q.ctrl & 0x800) && !q.irq) { q.irq = 1; irq(IRQ_SIO0); } if (ack) { q.ackLvl = 0; at(EV_ACK, s->cyc + (q.dev == 1 ? 330 : 170)); } if (q.txHave && ((q.ctrl & 1) || q.txOn)) { q.txHave = 0; q.tx = q.txNext; sioStart(); }
}
u8 Ps1::padByte(int p, u8 in, bool& ack) {
  P1Pad& d = s->pad[p]; if (p) return 0xFF; int st = d.step++; ack = true; if (st == 0) { d.sel = 1; return 0xFF; }
  if (st == 1) { d.cmd = in; if (in != 0x42 && in != 0x43 && !(d.cfg && in >= 0x40 && in < 0x50)) { ack = false; d.step = 0; } return d.cfg ? 0xF3 : d.analog ? 0x73 : 0x41; } if (st == 2) return 0x5A;
  int k = st - 3, n = d.cfg || d.analog ? 6 : 2; ack = k < n - 1; u16 b = (u16)~d.keys; u8 live[6] = {(u8)b, (u8)(b >> 8), d.ax[2], d.ax[3], d.ax[0], d.ax[1]}; if (k >= n) { ack = false; return 0xFF; } if (k == 0) d.arg = in; u8 r = 0;
  if (!d.cfg) { r = live[k]; if (d.cmd == 0x42) for (int m = 0; m < 2; m++) if (d.map[k] == m) d.rumble[m] = in; if (d.cmd == 0x43 && k == 0 && in == 1) d.arg = 1; if (d.cmd == 0x43 && !ack && d.arg == 1) d.cfg = 1; return r; }
  switch (d.cmd) { case 0x42: r = live[k]; break; case 0x43: if (!ack && d.arg == 0) d.cfg = 0; break; case 0x44: if (k == 0 && in < 2) d.analog = in; if (k == 1) d.locked = in == 3; break; case 0x45: { static const u8 T[6] = {1, 2, 0, 2, 1, 0}; r = k == 2 ? d.analog : T[k]; break; } case 0x46: { static const u8 T[2][6] = {{0, 0, 1, 2, 0, 10}, {0, 0, 1, 1, 1, 20}}; r = d.arg < 2 && k > 1 ? T[d.arg][k] : 0; break; } case 0x47: { static const u8 T[6] = {0, 0, 2, 0, 1, 0}; r = T[k]; break; } case 0x4C: r = k == 3 ? (d.arg == 0 ? 4 : d.arg == 1 ? 7 : 0) : 0; break; case 0x4D: r = d.map[k]; d.map[k] = in; break; }
  return r;
}
u8 Ps1::cardByte(int p, u8 in, bool& ack) {
  P1Card& d = s->card[p]; std::vector<u8>& m = cards[p]; int st = d.step++; ack = true; u8 last = d.last; d.last = in; if (p && !slot2) { ack = false; return 0xFF; } if (st == 0) return 0xFF; if (st == 1) { d.cmd = in; if (in != 0x52 && in != 0x57 && in != 0x53) ack = false; return d.flag; } if (st == 2) return 0x5A; if (st == 3) return 0x5D;
  if (d.cmd == 0x53) { static const u8 T[6] = {0x5C, 0x5D, 4, 0, 0, 0x80}; if (st < 10) { ack = st < 9; return T[st - 4]; } ack = false; return 0xFF; } if (st == 4) { d.addr = (u16)(in << 8); d.sum = in; return 0; } if (st == 5) { d.addr |= in; d.sum ^= in; return last; }
  if (d.cmd == 0x52) { bool bad = d.addr > 0x3FF; if (st == 6) return 0x5C; if (st == 7) return 0x5D; if (st == 8) return bad ? 0xFF : (u8)(d.addr >> 8); if (st == 9) { if (bad) ack = false; return bad ? 0xFF : (u8)d.addr; } if (st < 138) { u8 v = m[d.addr * 128u + st - 10]; d.sum ^= v; return v; } if (st == 138) return d.sum; ack = false; return 0x47; }
  if (st < 134) { d.buf[st - 6] = in; d.sum ^= in; return last; } if (st == 134) { d.pos = d.sum == in; return last; } if (st == 135) return 0x5C; if (st == 136) return 0x5D; ack = false; if (d.addr > 0x3FF) return 0xFF; if (!d.pos) return 0x4E; d.flag &= ~8; if (memcmp(&m[d.addr * 128u], d.buf, 128)) { memcpy(&m[d.addr * 128u], d.buf, 128); sramDirty = true; } return 0x47;
}
void Ps1::setKeys(u32 m) { static const u8 T[18] = {5, 7, 4, 6, 14, 13, 0, 3, 10, 11, 0xFF, 15, 12, 0xFF, 8, 9, 1, 2}; u32 k = 0; for (int i = 0; i < 18; i++) if ((m >> i & 1) && T[i] != 0xFF) k |= 1u << T[i]; if ((k & 0xA0) == 0xA0) k &= ~0xA0u; if ((k & 0x50) == 0x50) k &= ~0x50u; s->pad[0].keys = k; }
void Ps1::setSticks(const s16* v) { for (int i = 0; i < 4; i++) s->pad[0].ax[i] = (u8)((v[i] + 32768) >> 8); }
// ---- the rest of the common interface
void Ps1::saveState(u8* p) const { u32 k = 0x31535052; memcpy(p, &k, 4); memcpy(p + 4, s.get(), sizeof(Ps1State)); }
void Ps1::loadState(const u8* p) {
  u32 k; s64 now; memcpy(&k, p, 4); memcpy(&now, p + 4, 8); if (k != 0x31535052 || now < 0 || now > (s64)1 << 56) return; u32 was = s->discNo; memcpy(s.get(), p + 4, sizeof(Ps1State)); Ps1State& S = *s; shown = true; blankN = quietN = 0; discAt = S.cyc;
  // a damaged state must not be able to point outside memory
  for (auto& v : S.spu.v) { v.cur &= 0x7FFF0; v.loopAddr &= 0x7FFF8; v.count &= 0x1FFFF; v.pos %= 28; v.env = (s16)v.env; v.volL = (s16)v.volL; v.volR = (s16)v.volR; v.envCnt &= 0x7FFF; v.swL &= 0x7FFF; v.swR &= 0x7FFF; } S.spu.mvL = (s16)S.spu.mvL; S.spu.mvR = (s16)S.spu.mvR; S.spu.noiseT &= 0x3FFFF; S.spu.half &= 1; S.spu.tsa &= 0x7FFFE; S.spu.revCur &= 0x7FFFE; S.spu.capPos &= 0x3FE; S.spu.fifoN &= 31; S.spu.revPos &= 63; S.cd.fr &= 16383; S.cd.fw &= 16383; if (S.cd.playAt > S.cyc + 768000) S.cd.playAt = S.cyc; S.cd.qn &= 3; S.cd.parN &= 31; S.cd.resPos &= 31; S.cd.resN &= 31; S.cd.dataPos = std::min<u32>(S.cd.dataPos, 2352); S.cd.dataLen = std::min<u32>(S.cd.dataLen, 2352); S.cd.dataOff = std::min<u32>(S.cd.dataOff, 24); for (auto& q : S.cd.q) q[1] = std::min<u8>(q[1], 16); S.cd.lba = std::max(-150, std::min(449999, S.cd.lba)); S.cd.setloc = std::max(-150, std::min(449999, S.cd.setloc)); S.cd.seekTo = std::max(-150, std::min(449999, S.cd.seekTo));
  S.mdec.k = std::max(-1, std::min(64, S.mdec.k)); S.mdec.blkNo = std::max(0, std::min(5, S.mdec.blkNo)); S.mdec.depth &= 3; S.mdec.mode &= 3; S.mdec.outN = std::min<u32>(S.mdec.outN, 80); S.mdec.outAt &= 127; S.mdec.mbPos %= 192; S.mdec.tablePos &= 127; S.mdec.inN = std::min<u32>(S.mdec.inN, 32); S.mdec.bufPos = std::min<u32>(S.mdec.bufPos, 64); S.gpu.n = std::min<u32>(S.gpu.n, 15); if (S.gpu.need < 1 || S.gpu.need > 16) S.gpu.need = 1; S.gpu.tw_ = std::min<u16>(S.gpu.tw_, 1024); S.gpu.cx &= 1023; S.gpu.line &= 511; S.gpu.x0 &= 1023; S.gpu.x1 &= 1023; S.gpu.y0 &= 511; S.gpu.y1 &= 511; S.cpu.dr &= 31; S.cpu.r[0] = 0; for (auto& d : S.card) d.addr = std::min<u16>(d.addr, 0x400); for (auto& t : S.tim) { t.cnt &= 0xFFFF; t.target &= 0xFFFF; t.hold &= 1; t.frac = &t == &S.tim[2] ? t.frac & 7 : t.frac % 338688000u; } S.sio.rxHave = std::min<u8>(S.sio.rxHave, 8); S.sio.ctrl &= 0x3F2F;
  if (S.gpu.lineAt > S.cyc + 10000 || S.gpu.lineAt < S.cyc - 100000) S.gpu.lineAt = S.cyc; if (S.spu.at > S.cyc || S.spu.at < S.cyc - 100000) S.spu.at = S.cyc; for (auto& t : S.tim) if (t.at > S.cyc + 100 || t.at < S.cyc - 1000000) t.at = S.cyc; if (S.ev[EV_LINE] > S.cyc + 10000) S.ev[EV_LINE] = S.cyc; if (S.gpu.busy > S.cyc + 100000000) S.gpu.busy = S.cyc; if (S.cpu.mdEnd > S.cyc + 100) S.cpu.mdEnd = S.cyc; if (S.cpu.gteEnd > S.cyc + 100) S.cpu.gteEnd = S.cyc;
  { P1Dma& d = S.dma[2]; if ((d.chcr >> 24 & 1) && (d.chcr >> 9 & 3) == 2 && (S.llAddr & 0x800000) && S.dmaFin[2] != DMAEND) { S.dmaFin[2] = DMAEND; S.dmaAt[2] = S.cyc + 1; S.ev[EV_DMA] = std::min(S.ev[EV_DMA], S.cyc + 1); } }      // states from 0.8.1 and before could be stuck at the end of a drawing list
  if (S.discNo != was && S.discNo < discNames.size()) { Disc d; std::string e; if (d.open(upath(discNames[S.discNo]), e)) dsk = d; else S.discNo = was; } else S.discNo = was; std::fill(ready, ready + 1024, 1u); kick();
}
void Ps1::setOptions(const CoreOptions& o) { bool other = o.analog != opt.analog; opt = o; if (other) s->pad[0].analog = o.analog != 0; }
void Ps1::loadSave(const std::vector<u8>& d) { if (d.size() >= 0x20000 && d[d.size() - 0x20000] == 'M') cards[0].assign(d.end() - 0x20000, d.end()); s->card[0].flag = 8; }
void Ps1::loadSave2(const std::vector<u8>& d) { if (d.size() >= 0x20000 && d[d.size() - 0x20000] == 'M') cards[1].assign(d.end() - 0x20000, d.end()); s->card[1].flag = 8; }
std::vector<MemRegion> Ps1::memory() { return {{s->ram, 0x200000, 0x80000000, "R", false}}; }
void Ps1::writeVram(const char* f) const { FILE* o = fopen(f, "wb"); if (!o) return; fprintf(o, "P6 1024 512 255\n"); for (auto& r : s->vram) for (u16 q : r) { u8 b[3] = {(u8)((q & 31) << 3), (u8)((q >> 5 & 31) << 3), (u8)((q >> 10 & 31) << 3)}; fwrite(b, 1, 3, o); } fclose(o); }
void Ps1::emit(s16 l, s16 r) {      // 44100 a second in, whatever the app asked for out
  for (int c = 0; c < 2; c++) { s16* h = rsH[c]; h[0] = h[1]; h[1] = h[2]; h[2] = h[3]; h[3] = c ? r : l; } if (muted) return; double st = 44100 / rate;
  while (rsPos < 1) { for (auto& h : rsH) { double t = rsPos, a = h[0], b = h[1], c = h[2], d = h[3], v = b + .5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a))); audio.push_back((s16)std::max(-32768.0, std::min(32767.0, v))); } rsPos += st; } rsPos -= 1;
}
std::unique_ptr<Core> makePs1(const OutsidePaths& where) { return std::make_unique<Ps1>(where.system); }
bool ps1Region(const std::string& path, char& region) { Disc d; std::string e; if (!d.open(upath(path), e)) return false; char r = d.region(); region = r ? r : 'A'; return true; }
