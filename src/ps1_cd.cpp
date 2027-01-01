// The disc drive: its commands, reading data, playing music tracks and compressed XA sound.
#include "ps1.h"
static u8 bcd(int v) { return (u8)(v / 10 * 16 + v % 10); }
static bool okBcd(u8 v, int max) { return (v & 15) < 10 && v >> 4 < 10 && (v >> 4) * 10 + (v & 15) <= max; }
static int unbcd(u8 v) { return (v >> 4) * 10 + (v & 15); }
void Ps1::cdReset() { P1Cd& c = s->cd; memset(&c, 0, sizeof c); c.stat = dsk.ok() ? 2 : 0; c.mode = 0x20; c.vol[0] = c.vol[2] = c.volNew[0] = c.volNew[2] = 0x80; c.spin = 1; c.headValid = 1; }
u8 Ps1::cdStat() const { const P1Cd& c = s->cd; u8 v = c.stat & 0x1F; if (s->cyc < c.motorAt) v &= ~2; if (c.seekThen) { if (s->cyc >= c.visAt) v |= 0x40; } else if (c.reading) v |= 0x20; else if (c.playing && !c.skip) v |= 0x80; return v; }
void Ps1::cdStop() { P1Cd& c = s->cd; c.reading = c.playing = c.seekThen = 0; c.skip = 0; s->ev[EV_CDREAD] = NEVER; c.fr = c.fw; c.xaPlaying = 0; int n = 0; for (int i = 0; i < c.qn; i++) if (c.q[i][0] != 1) { if (i != n) memcpy(c.q[n], c.q[i], 20); n++; } c.qn = (u8)n; }      // sectors waiting to be announced are dropped
void Ps1::cdQueue(u8 type, std::initializer_list<int> r) { P1Cd& c = s->cd; if (type == 1) for (int i = 0; i < c.qn; i++) if (c.q[i][0] == 1) return; if (c.qn >= 4) return; u8* q = c.q[c.qn++]; memset(q, 0, 20); q[0] = type; q[1] = (u8)r.size(); int k = 2; for (int v : r) q[k++] = (u8)v; if (!c.irq && s->ev[EV_CDIRQ] == NEVER) cdDeliver(); }
void Ps1::cdDeliver() {
  P1Cd& c = s->cd; if (c.irq || !c.qn) return; u8* q = c.q[0]; c.irq = q[0]; c.resN = q[1]; c.resPos = 0; memset(c.res, 0, 16); memcpy(c.res, q + 2, q[1]); if (q[0] != 1) note(1, {q[0], q[2], q[3], q[4], q[1]}); if (q[0] == 5 && logTo) logTo(fmt("Disc error %02X %02X while at sector %d (command %02X)", q[2], q[3], c.lba, c.cmd)); if (q[0] == 1 && c.secNew) { memcpy(c.buf, c.sec, 2352); c.secNew = 0; } c.qn--; memmove(c.q[0], c.q[1], 60); if (c.irq & c.ie) irq(IRQ_CD);
}
u8 Ps1::cdByte() { P1Cd& c = s->cd; if (c.dataPos < c.dataLen) return c.buf[c.dataOff + c.dataPos++]; return c.dataLen ? c.buf[c.dataOff + c.dataLen - (c.dataLen == 2048 ? 8 : 4)] : 0; }
u32 Ps1::cdR(u32 a) {
  P1Cd& c = s->cd; switch (a & 3) { case 0: return c.idx | (c.xaPlaying && c.fr != c.fw ? 4 : 0) | (c.parN ? 0 : 8) | (c.parN != 16 ? 16 : 0) | (c.resPos != c.resN ? 32 : 0) | (c.bfrd && c.dataPos < c.dataLen ? 64 : 0) | (c.cmdBusy ? 128 : 0); case 1: { u8 v = c.res[c.resPos & 15]; c.resPos = (c.resPos + 1) & 31; return v; } case 2: return cdByte(); default: return 0xE0 | (c.idx & 1 ? c.irq : c.ie); }
}
void Ps1::cdW(u32 a, u8 v) {
  P1Cd& c = s->cd; switch (a & 3) { case 0: c.idx = v & 3; return;
  case 1: if (c.idx == 0) { c.cmd = v; c.cmdBusy = 1; at(EV_CDCMD, s->cyc + (v == 0x0A ? 70000 : c.stat & 2 ? 22000 : 18000)); } else if (c.idx == 3) c.volNew[2] = v; return;
  case 2: if (c.idx == 0) { c.par[c.parN & 15] = v; c.parN = (c.parN + 1) & 31; } else if (c.idx == 1) { c.ie = v & 31; if (c.irq & c.ie) irq(IRQ_CD); } else c.volNew[c.idx == 2 ? 0 : 3] = v; return;
  default: if (c.idx == 0) { if (v & 128) { if (!c.bfrd || c.dataPos >= c.dataLen) { c.dataPos = 0; if (c.mode & 0x10 && c.buf[18] & 0x20) { c.dataOff = 24; c.dataLen = 0x918; } else if (c.mode & 0x20) { c.dataOff = 12; c.dataLen = 2340; } else { c.dataOff = 24; c.dataLen = 2048; } } c.bfrd = 1; } else { c.bfrd = 0; c.dataLen = c.dataPos = 0; } }
    else if (c.idx == 1) { if (v & 64) c.parN = 0; bool was = c.irq; c.irq &= ~(v & 7); if (was && !c.irq) { if (c.qn) at(EV_CDIRQ, s->cyc + 8000); if (c.cmdBusy && s->ev[EV_CDCMD] == NEVER) at(EV_CDCMD, s->cyc + 12000); } } else if (c.idx == 2) c.volNew[1] = v; else { c.adpMute = v & 1; if (v & 32) memcpy(c.vol, c.volNew, 4); } }
}
void Ps1::cdErr(u8 st, u8 e) { cdQueue(5, {cdStat() | st, e}); }
void Ps1::subq(int lba, u8* q) {
  if (dsk.badQ(lba, q)) return; int t = dsk.trackAt(lba), a = std::max(0, lba + 150); int rel = 0; if (dsk.ok()) { const DiscTrack& k = dsk.list()[t]; rel = lba - k.start; q[0] = k.type ? 0x41 : 1; } q[1] = lba >= dsk.end() ? 0xAA : bcd(t + 1); q[2] = rel < 0 ? 0 : 1; rel = std::abs(rel); q[3] = bcd(rel / 4500 % 100); q[4] = bcd(rel / 75 % 60); q[5] = bcd(rel % 75); q[6] = 0; q[7] = bcd(a / 4500 % 100); q[8] = bcd(a / 75 % 60); q[9] = bcd(a % 75);
}
void Ps1::cdSeek(int then) {
  P1Cd& c = s->cd; bool move = c.setlocPend; int to = move ? c.setloc : c.seekThen ? c.seekTo : c.lba, d = std::abs(to - c.lba); c.setlocPend = 0; c.seekTo = to; c.reading = c.playing = 0; c.skip = 0; c.nread = 0; c.hush = 0; c.seekThen = (u8)then; c.fr = c.fw; s64 t = then == 3 ? 300000 : 0; t += move ? 420000 + (d < 32 ? d * 12000ll : 400000 + (s64)d * 110) : 60000; u8 sp = c.mode >> 7;
  if (sp != c.spd) { t += 19500000; c.spd = sp; } if (!(c.stat & 2)) { c.stat |= 2; c.motorAt = s->cyc + 47500000; t += 52000000; } c.visAt = std::max(s->cyc + 500000, c.motorAt); if (then < 3 && hurry() && (c.stat & 2) && s->cyc > c.motorAt) { t /= 4; c.visAt = s->cyc + t / 2; } s->ev[EV_CDREAD] = NEVER; at(EV_CDREAD, s->cyc + t);
}
void Ps1::cdFail(u8 e, s64 t) { P1Cd& c = s->cd; c.reading = c.playing = 0; c.seekThen = 5; c.failErr = e; s->ev[EV_CDREAD] = NEVER; at(EV_CDREAD, s->cyc + t); }      // the drive keeps trying for a while before it gives up
void Ps1::cdCmd() {
  P1Cd& c = s->cd; if (c.irq || c.qn) { return; }      // waits until the last answer has been acknowledged
  u8 k = c.cmd, n = std::min<u8>(c.parN, 16), *p = c.par; c.hush = 1;      // a new command takes the place of an older one that still owes its second answer
  note(0, {k, p[0], p[1], p[2], n, c.mode}); c.cmdBusy = 0; c.parN = 0; static const s8 N[32] = {-1, 0, 3, -2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 1, 0, 0, 0, 1, 0, 1, 0, 0, -1, -1, -2, 0, 0, -2, 2, 0, -1}; int need = k < 32 ? N[k] : -1; if (need == -1 || (need >= 0 && n != need)) { cdErr(1, need == -1 ? 0x40 : 0x20); return; }
  bool disc = dsk.ok() && c.lid != 2; if (!disc && ((k >= 2 && k <= 9 && k != 8) || (k >= 0x0B && k <= 0x0D) || (k >= 0x10 && k <= 0x16) || k == 0x1B)) { cdErr(1, 0x80); return; } auto ack = [&] { cdQueue(3, {cdStat()}); }; auto later = [&](s64 t) { c.cmd2 = k; c.hush = 0; s->ev[EV_CD2] = NEVER; at(EV_CD2, s->cyc + t); };
  switch (k) {
  case 0x01: ack(); if (c.lid != 2) { c.lid = 0; c.stat &= ~0x10; } break;
  case 0x02: if (!okBcd(p[0], 99) || !okBcd(p[1], 59) || !okBcd(p[2], 74)) { cdErr(1, 0x10); break; } c.setloc = (unbcd(p[0]) * 60 + unbcd(p[1])) * 75 + unbcd(p[2]) - 150; c.setlocPend = 1; ack(); break;
  case 0x03: { int t = n ? unbcd(p[0]) : 0; if (c.playing && !c.setlocPend && !t) c.skip = 0; ack(); if (t && t <= (int)dsk.list().size()) { c.setloc = dsk.list()[t - 1].start; c.setlocPend = 1; } if (t > (int)dsk.list().size()) { c.setloc = dsk.list().back().start; c.setlocPend = 1; } if (c.playing && !c.setlocPend) { c.skip = 0; break; } cdSeek(3); break; }
  case 0x04: case 0x05: if (!c.playing) { cdErr(1, 0x80); break; } ack(); { s8 d = k == 4 ? 1 : -1; if (c.skip != d || s->cyc > c.skipAt) c.skipN = 0; if (!c.skip) c.skipN = 0; c.skip = d; if (!c.skipN || s->cyc > c.skipAt - 780000) c.skipN = std::min(c.skipN + 1, 100); c.skipAt = s->cyc + 900000; } break;
  case 0x06: case 0x1B: ack(); if (c.reading && !c.setlocPend) break; if (c.seekThen == 2 && (!c.setlocPend || c.setloc == c.seekTo)) { c.setlocPend = 0; break; } cdSeek(2); break;
  case 0x07: if (c.stat & 2) { cdErr(1, 0x20); break; } ack(); c.stat |= 2; c.motorAt = s->cyc + 52000000; later(52000000); break;
  case 0x08: ack(); cdStop(); later(c.stat & 2 ? 13800000 : 7500); break;
  case 0x09: { if (c.seekThen & 1) { cdErr(1, 0x80); break; } bool on = c.reading || c.playing; ack(); if (c.reading) c.lba = std::max(-150, c.lba - 2); cdStop(); later(!on ? 7600 : c.nread < 3 ? (c.mode & 128 ? 1120000 : 2250000) : (c.mode & 128 ? 1620000 : 3500000)); break; }
  case 0x0A: { bool off = !(c.stat & 2); s64 t = off && dsk.ok() ? 52000000 : s->cyc < c.motorAt ? c.motorAt - s->cyc + 4000000 : c.spd ? 14000000 : 400000; if (off && dsk.ok()) c.motorAt = s->cyc + t; ack(); cdStop(); c.stat |= dsk.ok() ? 2 : 0; c.mode = 0x20; c.spd = 0; c.setlocPend = 0; c.lba = 0; c.headValid = 1; later(t); break; }
  case 0x0B: c.muted = 1; ack(); break; case 0x0C: c.muted = 0; ack(); break; case 0x0D: c.file = p[0]; c.chan = p[1]; ack(); break; case 0x0E: c.mode = p[0]; ack(); break; case 0x0F: cdQueue(3, {cdStat(), c.mode, 0, c.file, c.chan}); break;
  case 0x10: if (!c.headValid || c.seekThen || c.playing) { cdErr(1, 0x80); break; } cdQueue(3, {c.head[0], c.head[1], c.head[2], c.head[3], c.head[4], c.head[5], c.head[6], c.head[7]}); break;
  case 0x11: { u8 q[10]; subq(std::max(0, c.lba - 1), q); cdQueue(3, {q[1], q[2], q[3], q[4], q[5], q[7], q[8], q[9]}); break; }
  case 0x12: if (!p[0]) { cdErr(1, 0x10); break; } cdStop(); ack(); later(p[0] == 1 ? 89000000 : 136000000); c.wantAuto = p[0]; break; case 0x13: cdQueue(3, {cdStat(), 1, bcd((int)dsk.list().size())}); break;
  case 0x14: { int t = unbcd(p[0]); if (!okBcd(p[0], 99) || t > (int)dsk.list().size()) { cdErr(1, 0x10); break; } int a = (t ? dsk.list()[t - 1].start : dsk.end()) + 150; cdQueue(3, {cdStat(), bcd(a / 4500), bcd(a / 75 % 60)}); break; }
  case 0x15: case 0x16: ack(); cdSeek(1); c.wantAuto = k; break;
  case 0x19: if (!n) { cdErr(1, 0x20); break; } switch (p[0]) { case 0x20: if (n > 1) { cdErr(1, 0x20); break; } cdQueue(3, {0x95, 0x05, 0x16, 0xC1}); break; case 0x21: cdQueue(3, {c.stat & 2 ? 0 : 1}); break; case 0x23: case 0x24: cdQueue(3, {'C', 'X', 'D', '2', '5', '4', '5', 'Q'}); break; case 0x25: cdQueue(3, {'C', 'X', 'D', '1', '8', '1', '5', 'Q'}); break; case 0x22: if (region == 'E') cdQueue(3, {'f', 'o', 'r', ' ', 'E', 'u', 'r', 'o', 'p', 'e'}); else if (region == 'I') cdQueue(3, {'f', 'o', 'r', ' ', 'J', 'a', 'p', 'a', 'n'}); else cdQueue(3, {'f', 'o', 'r', ' ', 'U', '/', 'C'}); break; case 4: ack(); break; case 5: cdQueue(3, {0, 0}); break; default: cdErr(1, 0x10); } break;
  case 0x1A: if (c.lid == 2) { cdErr(1, 0x80); break; } ack(); later(19000); break;
  case 0x1C: cdStop(); ack(); c.mode = 0x20; c.setlocPend = 0; c.stat |= 0x10; break; case 0x1D: cdErr(1, 0x40); break; case 0x1E: cdStop(); ack(); later(30000000); break; }
}
void Ps1::cdSecond() {
  P1Cd& c = s->cd; if (c.lid == 2) { c.lid = 1; c.stat |= 2; c.headValid = 0; c.lba = 0; return; }
  if (c.cmd2 == 0xFE) { if (!c.reading && !c.playing && !c.seekThen) c.stat &= ~2; return; } if (c.cmd2 == 8) { c.stat &= ~2; c.lba = 0; } if (c.hush && c.cmd2 != 0x1A) return;
  switch (c.cmd2) { case 0x12: if (c.wantAuto == 1) cdQueue(2, {cdStat()}); else cdQueue(5, {cdStat() | 4, 0x40}); break; case 0x1A: if (!dsk.ok()) cdQueue(5, {8, 0x40, 0, 0, 0, 0, 0, 0}); else if (dsk.audioOnly()) cdQueue(5, {0x0A, 0x90, 0, 0, 0, 0, 0, 0}); else cdQueue(2, {2, 0, 0x20, 0, 'S', 'C', 'E', region}); break; default: cdQueue(2, {cdStat()}); }
}
void Ps1::cdSector() {
  P1Cd& c = s->cd; s64 per = (c.mode & 128 ? 225792 : 451584) >> (c.reading && hurry() ? 2 : 0);
  if (c.seekThen) { int then = c.seekThen; c.seekThen = 0; c.lba = c.seekTo; if (then == 5) { cdQueue(5, {cdStat() | 4, c.failErr}); return; } if (c.lba >= dsk.end()) { cdFail(0x10, 18000000); return; } bool data = dsk.list()[dsk.trackAt(c.lba)].type; if (then == 1) { if (c.wantAuto == 0x15 && !data && !(c.mode & 1)) { cdFail(4, 145000000); return; } u8 t[2352]; if (c.wantAuto == 0x15 && data && dsk.read(c.lba, t)) { memcpy(c.head, t + 12, 8); c.headValid = 1; } else c.headValid = 0; if (!c.hush) cdQueue(2, {cdStat()}); return; } if (then == 2) c.reading = 1; else { c.playing = 1; c.track = dsk.trackAt(c.lba); } at(EV_CDREAD, s->cyc + per); return; }
  if (c.reading) {
    u8 t[2352]; if (c.lba >= dsk.end() || !dsk.read(c.lba, t)) { c.seekTo = c.lba; cdFail(4, 20000000); return; } int type = dsk.list()[dsk.trackAt(c.lba)].type; if (!type && !(c.mode & 1)) { c.seekTo = c.lba; cdFail(4, 145000000); return; } c.nread++; c.spd = c.mode >> 7; at(EV_CDREAD, s->cyc + per); c.lba++;
    if (!type) { for (int i = 0; i < 588; i++) { s16 l, r; memcpy(&l, t + i * 4, 2); memcpy(&r, t + i * 4 + 2, 2); cdPush(l, r); } return; } else { memcpy(c.head, t + 12, 8); c.headValid = 1; bool xa = t[15] == 2 && (t[18] & 0x44) == 0x44, mine = !(c.mode & 8) || (t[16] == c.file && t[17] == c.chan); if (xa && (c.mode & 64)) { if (mine) xaSector(t); return; } if (xa && (c.mode & 8)) return; }
    sectors++; memcpy(c.sec, t, 2352); c.secNew = 1; cdQueue(1, {cdStat() | ((c.mode & 0x10) && !(t[18] & 0x20) ? 8 : 0)}); return;
  }
  if (c.playing) {
    if (c.skip && s->cyc >= c.skipAt) { c.lba = std::max(0, c.lba + (c.skip > 0 ? 197 : -225) * c.skipN); c.skipN = 1; c.skipAt = s->cyc + 3000000; }
    if (c.lba >= dsk.end()) { cdStop(); cdQueue(4, {cdStat()}); c.cmd2 = 0xFE; s->ev[EV_CD2] = NEVER; at(EV_CD2, s->cyc + 7000000); return; } int tr = dsk.trackAt(c.lba); if (tr != c.track) { if ((c.mode & 2) && !c.skip) { cdStop(); cdQueue(4, {cdStat()}); return; } c.track = tr; } c.nread++;
    u8 t[2352]; dsk.read(c.lba, t); int peak = 0; bool audio = !dsk.list()[tr].type; for (int i = 0; i < 588; i++) { s16 l = 0, r = 0; if (audio) { memcpy(&l, t + i * 4, 2); memcpy(&r, t + i * 4 + 2, 2); if (c.skip) { l /= 4; r /= 4; } } peak = std::max(peak, std::abs((int)l)); cdPush(l, r); } int a = (c.lba + 150) % 75;
    if ((c.mode & 4) && (c.skip || (a % 10 == 0 && c.nread > 35))) { u8 q[10]; subq(c.lba, q); bool rel = c.skip ? a & 1 : a / 10 & 1; peak = std::min(peak, 32767); c.flip ^= 128; if (rel) cdQueue(1, {cdStat(), q[1], q[2], q[3], q[4] | 0x80, q[5], peak & 255, peak >> 8 | c.flip}); else cdQueue(1, {cdStat(), q[1], q[2], q[7], q[8], q[9], peak & 255, peak >> 8 | c.flip}); } if (c.skip && s->cyc < c.skipAt && c.skipN > 1) c.lba--; c.lba++; at(EV_CDREAD, s->cyc + per);
  }
}
void Ps1::xaSector(const u8* d) {
  P1Cd& c = s->cd; u8 ci = d[19]; bool st = ci & 1, wide = ci & 16; u32 step = (u32)((ci & 4 ? 18900 : 37800) * 65536ull / 44100); c.xaPlaying = 1; static const s32 A[4] = {0, 60, 115, 98}, B[4] = {0, 0, -52, -55}; static thread_local s16 o[2][18 * 8 * 28]; int n[2] = {0, 0};
  for (int g = 0; g < 18; g++) { const u8* b = d + 24 + g * 128; int units = wide ? 4 : 8; for (int u = 0; u < units; u++) { u8 h = b[4 + u]; int sh = h & 15, f = h >> 4 & 3, ch = st ? u & 1 : 0; if (sh > 12) sh = 9; s32 h0 = c.xaHist[ch * 2], h1 = c.xaHist[ch * 2 + 1]; for (int k = 0; k < 28; k++) { s32 x = wide ? (s32)(s16)(b[16 + k * 4 + u] << 8) >> sh : (s32)(s16)((b[16 + k * 4 + u / 2] >> (u & 1) * 4 & 15) << 12) >> sh; x += (h0 * A[f] + h1 * B[f] + 32) >> 6; x = x < -32768 ? -32768 : x > 32767 ? 32767 : x; h1 = h0; h0 = x; o[ch][n[ch]++] = (s16)x; } c.xaHist[ch * 2] = (s16)h0; c.xaHist[ch * 2 + 1] = (s16)h1; } }
  if (c.adpMute) return; for (int i = 0; i < n[0]; i++) {
    for (int k = 0; k < 2; k++) { s16* h = c.xaPrev[k]; h[0] = h[1]; h[1] = h[2]; h[2] = h[3]; h[3] = o[st ? k : 0][i]; } while (c.xaPhase < 65536) { s16 out[2]; for (int k = 0; k < 2; k++) { const s16* h = c.xaPrev[k]; s64 t = c.xaPhase >> 1, a = h[0], b = h[1], e = h[2], f = h[3]; s64 v = 3 * (b - e) + f - a; v = 2 * a - 5 * b + 4 * e - f + (v * t >> 15); v = e - a + (v * t >> 15); v = b + (v * t >> 16); out[k] = (s16)std::max<s64>(-32768, std::min<s64>(32767, v * 251 >> 8)); } cdPush(out[0], out[1]); c.xaPhase += step; } c.xaPhase -= 65536; }
}
