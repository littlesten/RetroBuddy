#include "mdsound.h"
#include <cmath>
#include <cstring>
#include <algorithm>
static u16 LS[256], EX[256]; static bool init_ = [] { for (int i = 0; i < 256; i++) { LS[i] = (u16)lround(-log2(sin((i + .5) * 3.14159265358979323846 / 512)) * 256); EX[i] = (u16)lround((pow(2, (255 - i) / 256.) - 1) * 1024); } return true; }();
static const u8 INC[19][8] = {{0, 1, 0, 1, 0, 1, 0, 1}, {0, 1, 0, 1, 1, 1, 0, 1}, {0, 1, 1, 1, 0, 1, 1, 1}, {0, 1, 1, 1, 1, 1, 1, 1}, {1, 1, 1, 1, 1, 1, 1, 1}, {1, 1, 1, 2, 1, 1, 1, 2}, {1, 2, 1, 2, 1, 2, 1, 2}, {1, 2, 2, 2, 1, 2, 2, 2}, {2, 2, 2, 2, 2, 2, 2, 2}, {2, 2, 2, 4, 2, 2, 2, 4}, {2, 4, 2, 4, 2, 4, 2, 4}, {2, 4, 4, 4, 2, 4, 4, 4}, {4, 4, 4, 4, 4, 4, 4, 4}, {4, 4, 4, 8, 4, 4, 4, 8}, {4, 8, 4, 8, 4, 8, 4, 8}, {4, 8, 8, 8, 4, 8, 8, 8}, {8, 8, 8, 8, 8, 8, 8, 8}, {0, 0, 0, 0, 0, 0, 0, 0}, {0, 0, 0, 0, 0, 0, 0, 0}};
static int kcode(int f, int b) { int h = f >> 7; int n = h & 8 ? 2 | ((h & 7) != 0) : (h & 7) == 7; return b << 2 | n; }
void Ym2612::reset() { memset(&s, 0, sizeof s); for (auto& c : s.ch) { c.pan = 3; for (auto& o : c.op) { o.level = 1023; o.state = 3; } } s.dac = 0x80; }
void Ym2612::key(YmOp& o, bool on) { if (on == !!o.key) return; o.key = on; if (on) { o.phase = 0; o.state = 0; o.inv = (o.ssg & 12) == 12; if (o.ar && o.ar * 2 + 0 >= 62) { o.level = 0; o.state = 1; } } else { if ((o.ssg & 8) && o.inv) o.level = (512 - o.level) & 1023; o.state = 3; } }
void Ym2612::write(int p, u8 v) { if (!(p & 1)) { s.addr[p >> 1] = v; s.busyPad = p >> 1; } else reg(p >> 1 & 1, s.addr[p >> 1 & 1], v); }
void Ym2612::reg(int p, u8 a, u8 v) {
  if (a < 0x30) { if (p) return; switch (a) { case 0x22: s.lfoOn = v >> 3 & 1; s.lfoFreq = v & 7; if (!s.lfoOn) { s.lfoCnt = 0; s.lfoDiv = 0; } break; case 0x24: s.ta = (s.ta & 3) | v << 2; break; case 0x25: s.ta = (s.ta & 0x3FC) | (v & 3); break; case 0x26: s.tb = v; break;
      case 0x27: if ((v & 1) && !(s.mode & 1)) s.taC = 1024 - s.ta; if ((v & 2) && !(s.mode & 2)) { s.tbC = 256 - s.tb; s.tbSub = 0; } if (v & 16) s.status &= ~1; if (v & 32) s.status &= ~2; s.mode = v; break; case 0x28: { int c = v & 3; if (c == 3) return; if (v & 4) c += 3; static const u8 O[] = {0, 2, 1, 3}; (void)O; for (int i = 0; i < 4; i++) key(s.ch[c].op[i], v >> (4 + i) & 1); break; } case 0x2A: s.dac = v; break; case 0x2B: s.dacOn = v >> 7; break; } return; }
  int c = a & 3; if (c == 3) return; if (p) c += 3; auto& h = s.ch[c]; if (a < 0xA0) { static const u8 M[] = {0, 2, 1, 3}; auto& o = h.op[M[a >> 2 & 3]];      // registers go 1, 3, 2, 4
    switch (a >> 4) { case 3: o.dt = v >> 4 & 7; o.mul = v & 15; break; case 4: o.tl = v & 127; break; case 5: o.ks = v >> 6; o.ar = v & 31; break; case 6: o.am = v >> 7; o.dr = v & 31; break; case 7: o.sr = v & 31; break; case 8: o.sl = v >> 4; o.rr = v & 15; break; case 9: o.ssg = v & 15; break; } return; }
  switch (a & 0xFC) { case 0xA0: h.fnum = v | (h.latch & 7) << 8; h.block = h.latch >> 3 & 7; break; case 0xA4: h.latch = v & 63; break; case 0xA8: if (!p) { static const u8 I[] = {2, 0, 1}; (void)I; int k = a & 3; s.fn3[k] = v | (s.la3 & 7) << 8; s.bl3[k] = s.la3 >> 3 & 7; } break; case 0xAC: if (!p) s.la3 = v & 63; break; case 0xB0: h.alg = v & 7; h.fb = v >> 3 & 7; break; case 0xB4: h.pan = v >> 6; h.ams = v >> 4 & 3; h.pms = v & 7; break; }
}
void Ym2612::eg(YmOp& o, int kc) {
  int r = o.state == 0 ? o.ar : o.state == 1 ? o.dr : o.state == 2 ? o.sr : o.rr * 2 + 1; if (r) { r = std::min(63, r * 2 + (kc >> (3 - o.ks))); } int sh = r < 48 ? 11 - (r >> 2) : 0; if (s.egCnt & ((1u << sh) - 1)) return; int row = r < 2 ? 17 : r < 48 ? r & 3 : r < 60 ? 4 + (r - 48) : 16, inc = INC[row][s.egCnt >> sh & 7];
  if (o.state == 0) { if (r >= 62) o.level = 0; else o.level += (~(int)o.level * inc) >> 4; if ((s16)o.level <= 0) { o.level = 0; o.state = 1; } return; }
  if (o.ssg & 8) { if (o.level < 0x200) o.level = std::min(1023, o.level + inc * 4); } else o.level = std::min(1023, o.level + inc); if (o.state == 1 && o.level >= (o.sl == 15 ? 0x3E0 : o.sl << 5)) o.state = 2;
}
static inline int opOut(u32 ph, int att) { ph &= 1023; int q = ph & 256 ? 255 - (ph & 255) : ph & 255; int a = LS[q] + (att * 4); if (a >= 0x1A00) return 0; int v = ((EX[a & 255] | 1024) << 2) >> (a >> 8); return ph & 512 ? -v : v; }
void Ym2612::sample(int& L, int& R) {
  static const u8 LF[] = {108, 77, 71, 67, 62, 44, 8, 5}; if (s.lfoOn && ++s.lfoDiv >= LF[s.lfoFreq]) { s.lfoDiv = 0; s.lfoCnt = (s.lfoCnt + 1) & 127; } int am = (s.lfoCnt & 64 ? s.lfoCnt & 63 : s.lfoCnt ^ 63) << 1, pm = s.lfoCnt >> 2; if (!s.lfoOn) am = 0;
  if ((s.mode & 1) && --s.taC <= 0) { s.taC = 1024 - s.ta; if (s.mode & 4) s.status |= 1; if ((s.mode >> 6) == 2) for (auto& o : s.ch[2].op) if (!o.key) { key(o, true); o.key = 0; o.state = o.state == 0 ? 0 : 1; } } if ((s.mode & 2) && ++s.tbSub >= 16) { s.tbSub = 0; if (--s.tbC <= 0) { s.tbC = 256 - s.tb; if (s.mode & 8) s.status |= 2; } }
  bool egT = ++s.egDiv >= 3; if (egT) { s.egDiv = 0; if (!(++s.egCnt & 4095)) s.egCnt = 1; } L = R = 0;
  for (int c = 0; c < 6; c++) {
    auto& h = s.ch[c]; bool sp = c == 2 && (s.mode & 0xC0); int env[4];
    for (int i = 0; i < 4; i++) {
      auto& o = h.op[i]; int f = h.fnum, b = h.block; if (sp && i < 3) { static const u8 I[] = {1, 2, 0}; f = s.fn3[I[i]]; b = s.bl3[I[i]]; }      // 1 uses A9, 2 uses AA, 3 uses A8 (in slot order 1, 2, 3)
      int kc = kcode(f, b); u32 fn = f << 1; if (h.pms && s.lfoOn) { static const u8 A[8][8] = {{7, 7, 7, 7, 7, 7, 7, 7}, {7, 7, 7, 7, 7, 7, 7, 7}, {7, 7, 7, 7, 7, 7, 1, 1}, {7, 7, 7, 7, 1, 1, 1, 1}, {7, 7, 7, 1, 1, 1, 1, 0}, {7, 7, 1, 1, 0, 0, 0, 0}, {7, 7, 1, 1, 0, 0, 0, 0}, {7, 7, 1, 1, 0, 0, 0, 0}}, B[8][8] = {{7, 7, 7, 7, 7, 7, 7, 7}, {7, 7, 7, 7, 2, 2, 2, 2}, {7, 7, 7, 2, 2, 2, 7, 7}, {7, 7, 2, 2, 7, 7, 2, 2}, {7, 7, 2, 7, 7, 7, 2, 7}, {7, 7, 7, 2, 7, 7, 2, 1}, {7, 7, 7, 2, 7, 7, 2, 1}, {7, 7, 7, 2, 7, 7, 2, 1}}; int q = pm & 15; if (q & 8) q ^= 15; int fh = f >> 4, d = (fh >> A[h.pms][q]) + (fh >> B[h.pms][q]); if (h.pms > 5) d <<= h.pms - 5; d >>= 2; fn = (pm & 16 ? fn - d : fn + d) & 4095; }
      u32 bf = (fn << b) >> 2; int dt = o.dt & 3; if (dt) { static const u8 D[] = {16, 17, 19, 20, 22, 24, 27, 29}; int k = std::min(kc, 28), sum = (k >> 2) + 9 + ((dt == 3) | (dt & 2)), d = D[(sum & 1) << 2 | (k & 3)] >> (9 - (sum >> 1)); bf = o.dt & 4 ? bf - d : bf + d; } bf &= 0x1FFFF; o.phase = (o.phase + ((bf * (o.mul ? o.mul * 2 : 1)) >> 1)) & 0xFFFFF;
      if ((o.ssg & 8) && o.level >= 0x200 && o.state != 3 && o.state != 0) { if (o.ssg & 1) { if (o.ssg & 2 ? !(o.ssg & 4) : (o.ssg & 4) != 0) o.inv = 1; else o.inv = 0; if (!o.inv) o.level = 1023; } else { if (o.ssg & 2) o.inv ^= 1; else o.phase = 0; o.state = 0; if (o.ar * 2 + (kc >> (3 - o.ks)) >= 62) { o.level = 0; o.state = 1; } } } if (egT) eg(o, kc);
      int lv = o.level; if ((o.ssg & 8) && o.inv && o.state != 3) lv = (512 - lv) & 1023; static const u8 AS[] = {8, 3, 1, 0}; env[i] = std::min(1023, lv + (o.tl << 3) + (o.am ? am >> AS[h.ams] : 0));
    }
    YmOp *o1 = &h.op[0], *o2 = &h.op[1], *o3 = &h.op[2], *o4 = &h.op[3]; int fb = h.fb ? (o1->out + o1->prev) >> (10 - h.fb) : 0, a1 = o1->out; o1->prev = o1->out; o1->out = opOut((o1->phase >> 10) + fb, env[0]); (void)a1; int m1 = o1->out >> 1, p2 = o2->phase >> 10, p3 = o3->phase >> 10, p4 = o4->phase >> 10, r = 0; int d2 = o2->out >> 1;
    auto run = [&](YmOp* o, int p, int m, int e) { return o->out = opOut(p + m, e); };
    switch (h.alg) { case 0: { run(o3, p3, d2, env[2]); run(o2, p2, m1, env[1]); r = run(o4, p4, o3->out >> 1, env[3]); break; } case 1: { run(o3, p3, (a1 >> 1) + d2, env[2]); run(o2, p2, 0, env[1]); r = run(o4, p4, o3->out >> 1, env[3]); break; } case 2: { run(o3, p3, d2, env[2]); run(o2, p2, 0, env[1]); r = run(o4, p4, m1 + (o3->out >> 1), env[3]); break; } case 3: { int q = o2->out >> 1; run(o3, p3, 0, env[2]); run(o2, p2, m1, env[1]); (void)q; r = run(o4, p4, (o2->out >> 1) + (o3->out >> 1), env[3]); break; }
      case 4: run(o2, p2, m1, env[1]); run(o3, p3, 0, env[2]); r = o2->out + run(o4, p4, o3->out >> 1, env[3]); break; case 5: r = run(o2, p2, m1, env[1]) + run(o3, p3, m1, env[2]) + run(o4, p4, m1, env[3]); break; case 6: r = run(o2, p2, m1, env[1]) + run(o3, p3, 0, env[2]) + run(o4, p4, 0, env[3]); break; default: r = o1->out + run(o2, p2, 0, env[1]) + run(o3, p3, 0, env[2]) + run(o4, p4, 0, env[3]); }
    r = std::max(-8192, std::min(8191, r)); if (c == 5 && s.dacOn) r = ((int)s.dac - 128) << 6; r &= ~31; if (h.pan & 2) L += r; if (h.pan & 1) R += r;
  }
}
void Psg::reset() { memset(&s, 0, sizeof s); s.lfsr = 0x8000; for (auto& v : s.vol) v = 15; }
void Psg::write(u8 v) { if (v & 128) s.latch = v >> 4 & 7; int c = s.latch >> 1; if (s.latch & 1) { s.vol[c] = v & 15; return; } if (c == 3) { s.noise = v & 7; s.lfsr = 0x8000; return; } if (v & 128) s.tone[c] = (s.tone[c] & 0x3F0) | (v & 15); else s.tone[c] = (s.tone[c] & 15) | (v & 63) << 4; }
int Psg::tick() {
  static const u16 V[] = {2048, 1627, 1292, 1027, 815, 648, 514, 409, 325, 258, 205, 163, 129, 103, 82, 0}; int o = 0; for (int i = 0; i < 3; i++) { if (s.cnt[i] <= 1) { s.cnt[i] = s.tone[i] ? s.tone[i] : 1; s.pol[i] ^= 1; } else s.cnt[i]--; o += s.pol[i] || s.tone[i] < 2 ? V[s.vol[i]] : 0; }
  if (s.cnt[3] <= 1) { int r = s.noise & 3; s.cnt[3] = r == 3 ? (s.tone[2] ? s.tone[2] : 1) : 16 << r; if ((s.pol[3] ^= 1)) { int b = s.noise & 4 ? (s.lfsr ^ s.lfsr >> 3) & 1 : s.lfsr & 1; s.lfsr = s.lfsr >> 1 | b << 15; } } else s.cnt[3]--; return o + (s.lfsr & 1 ? V[s.vol[3]] : 0);
}
