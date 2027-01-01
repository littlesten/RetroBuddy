// The geometry engine: turns 3D points into screen positions and works out lighting.
#include "ps1.h"
static u8 UNR[257]; static struct UnrInit { UnrInit() { for (int i = 0; i <= 256; i++) UNR[i] = (u8)std::max(0, (0x40000 / (i + 0x100) + 1) / 2 - 0x101); } } unrInit;
namespace { struct Gte {
  P1Gte& g; int sh; bool lm;
  void f(int b) { g.flag |= 1u << b; }
  s64 a44(int i, s64 v) { if (v > 0x7FFFFFFFFFFll) f(31 - i); else if (v < -0x80000000000ll) f(28 - i); return (s64)((u64)v << 20) >> 20; }      // sums are kept to 44 bits
  s32 mac(int i, s64 v) { return g.mac[i] = (s32)(v >> sh); }
  s64 mac0(s64 v) { if (v > 0x7FFFFFFFll) f(16); else if (v < -0x80000000ll) f(15); g.mac[0] = (s32)v; return v; }
  void ir(int i, s32 v, bool l) { s32 lo = l ? 0 : -32768; if (v < lo) { v = lo; f(25 - i); } else if (v > 32767) { v = 32767; f(25 - i); } g.ir[i] = (s16)v; }
  void irs() { for (int i = 1; i < 4; i++) ir(i, g.mac[i], lm); }
  u8 col(int i, s32 v) { v >>= 4; if (v < 0) { v = 0; f(22 - i); } else if (v > 255) { v = 255; f(22 - i); } return (u8)v; }
  void push() { u8 r = col(1, g.mac[1]), gr = col(2, g.mac[2]), b = col(3, g.mac[3]); memmove(g.rgb[0], g.rgb[1], 8); g.rgb[2][0] = r; g.rgb[2][1] = gr; g.rgb[2][2] = b; g.rgb[2][3] = g.rgbc[3]; }
  void mul(const s16 m[3][3], s32 x, s32 y, s32 z, const s32* t) { s64 r[3]; for (int i = 0; i < 3; i++) { s64 v = t ? (s64)t[i] * 4096 : 0; v = a44(i + 1, v + (s64)m[i][0] * x); v = a44(i + 1, v + (s64)m[i][1] * y); r[i] = a44(i + 1, v + (s64)m[i][2] * z); } for (int i = 0; i < 3; i++) mac(i + 1, r[i]); irs(); }
  void mulBug(const s16 m[3][3], s32 x, s32 y, s32 z, const s32* t) { s64 r[3]; for (int i = 0; i < 3; i++) { s64 v = a44(i + 1, (s64)t[i] * 4096 + (s64)m[i][0] * x); s32 q = (s32)(v >> sh); if (q < -32768 || q > 32767) f(24 - i); v = a44(i + 1, (s64)m[i][1] * y); r[i] = a44(i + 1, v + (s64)m[i][2] * z); } for (int i = 0; i < 3; i++) mac(i + 1, r[i]); irs(); }
  u32 divide() { u32 h = g.h, z = g.sz[3]; if (h >= z * 2) { f(17); return 0x1FFFF; } int k = __builtin_clz(z) - 16; u32 n = h << k, d = z << k, u = UNR[(d - 0x7FC0) >> 7] + 0x101; d = (0x2000080 - d * u) >> 8; d = (0x80 + d * u) >> 8; return (u32)std::min<u64>(0x1FFFF, ((u64)n * d + 0x8000) >> 16); }
  s16 scr(int i, s64 v) { v >>= 16; if (v < -1024) { v = -1024; f(14 - i); } else if (v > 1023) { v = 1023; f(14 - i); } return (s16)v; }
  void rtp(const s16* v, bool last) {
    s64 r[3]; for (int i = 0; i < 3; i++) { s64 q = (s64)g.tr[i] * 4096; q = a44(i + 1, q + (s64)g.rt[i][0] * v[0]); q = a44(i + 1, q + (s64)g.rt[i][1] * v[1]); r[i] = a44(i + 1, q + (s64)g.rt[i][2] * v[2]); mac(i + 1, r[i]); }
    ir(1, g.mac[1], lm); ir(2, g.mac[2], lm); s32 z = (s32)(r[2] >> 12); if (z < -32768 || z > 32767) f(22); g.ir[3] = (s16)std::max(lm ? 0 : -32768, std::min(32767, g.mac[3]));
    memmove(g.sz, g.sz + 1, 6); if (z < 0) { z = 0; f(18); } else if (z > 65535) { z = 65535; f(18); } g.sz[3] = (u16)z; s64 q = divide(); memmove(g.sxy, g.sxy[1], 8);
    g.sxy[2][0] = scr(0, mac0(q * g.ir[1] + g.ofx)); g.sxy[2][1] = scr(1, mac0(q * g.ir[2] + g.ofy)); if (last) { s64 p = mac0(q * g.dqa + g.dqb) >> 12; if (p < 0) { p = 0; f(12); } else if (p > 4096) { p = 4096; f(12); } g.ir[0] = (s16)p; }
  }
  void depth(s64 a, s64 b, s64 c) { s64 in[3] = {a, b, c}; for (int i = 0; i < 3; i++) { mac(i + 1, a44(i + 1, (s64)g.fc[i] * 4096 - in[i])); ir(i + 1, g.mac[i + 1], false); } for (int i = 0; i < 3; i++) mac(i + 1, a44(i + 1, (s64)g.ir[i + 1] * g.ir[0] + in[i])); irs(); }
  void light(const s16* v) { mul(g.lm, v[0], v[1], v[2], nullptr); mul(g.cm, g.ir[1], g.ir[2], g.ir[3], g.bk); }
  void colour() { for (int i = 1; i < 4; i++) mac(i, (s64)g.rgbc[i - 1] * g.ir[i] * 16); irs(); }
  void colourDepth() { depth((s64)g.rgbc[0] * g.ir[1] * 16, (s64)g.rgbc[1] * g.ir[2] * 16, (s64)g.rgbc[2] * g.ir[3] * 16); }
}; }
void Ps1::gteOp(u32 op) {
  P1Gte& g = s->gte; Gte t{g, op & 0x80000 ? 12 : 0, (op & 0x400) != 0}; g.flag = 0; int clk = 8;
  switch (op & 63) {
  case 0x01: t.rtp(g.v[0], true); clk = 15; break; case 0x30: t.rtp(g.v[0], false); t.rtp(g.v[1], false); t.rtp(g.v[2], true); clk = 23; break;
  case 0x06: t.mac0((s64)g.sxy[0][0] * (g.sxy[1][1] - g.sxy[2][1]) + (s64)g.sxy[1][0] * (g.sxy[2][1] - g.sxy[0][1]) + (s64)g.sxy[2][0] * (g.sxy[0][1] - g.sxy[1][1])); break;
  case 0x0C: { s32 a = g.ir[1], b = g.ir[2], c = g.ir[3], x = g.rt[0][0], y = g.rt[1][1], z = g.rt[2][2]; t.mac(1, (s64)c * y - (s64)b * z); t.mac(2, (s64)a * z - (s64)c * x); t.mac(3, (s64)b * x - (s64)a * y); t.irs(); clk = 6; break; }
  case 0x10: t.depth((s64)g.rgbc[0] << 16, (s64)g.rgbc[1] << 16, (s64)g.rgbc[2] << 16); t.push(); break;
  case 0x11: t.depth((s64)g.ir[1] * 4096, (s64)g.ir[2] * 4096, (s64)g.ir[3] * 4096); t.push(); break;
  case 0x12: { s16 bad[3][3]; const s16 (*m)[3] = (op >> 17 & 3) == 0 ? g.rt : (op >> 17 & 3) == 1 ? g.lm : g.cm; if ((op >> 17 & 3) == 3) { s16 r = (s16)(g.rgbc[0] << 4), b[9] = {(s16)-r, r, g.ir[0], g.rt[0][2], g.rt[0][2], g.rt[0][2], g.rt[1][1], g.rt[1][1], g.rt[1][1]}; memcpy(bad, b, 18); m = bad; }
    int vi = op >> 15 & 3, cv = op >> 13 & 3; s16 v[3]; memcpy(v, vi < 3 ? g.v[vi] : g.ir + 1, 6); if (cv == 2) t.mulBug(m, v[0], v[1], v[2], g.fc); else t.mul(m, v[0], v[1], v[2], cv == 0 ? g.tr : cv == 1 ? g.bk : nullptr); break; }
  case 0x13: t.light(g.v[0]); t.colourDepth(); t.push(); clk = 19; break; case 0x16: for (int i = 0; i < 3; i++) { t.light(g.v[i]); t.colourDepth(); t.push(); } clk = 44; break;
  case 0x14: t.mul(g.cm, g.ir[1], g.ir[2], g.ir[3], g.bk); t.colourDepth(); t.push(); clk = 13; break;
  case 0x1B: t.light(g.v[0]); t.colour(); t.push(); clk = 17; break; case 0x3F: for (int i = 0; i < 3; i++) { t.light(g.v[i]); t.colour(); t.push(); } clk = 39; break;
  case 0x1C: t.mul(g.cm, g.ir[1], g.ir[2], g.ir[3], g.bk); t.colour(); t.push(); clk = 11; break;
  case 0x1E: t.light(g.v[0]); t.push(); clk = 14; break; case 0x20: for (int i = 0; i < 3; i++) { t.light(g.v[i]); t.push(); } clk = 30; break;
  case 0x28: for (int i = 1; i < 4; i++) t.mac(i, (s64)g.ir[i] * g.ir[i]); t.irs(); clk = 5; break;
  case 0x29: t.colourDepth(); t.push(); break;
  case 0x2A: for (int i = 0; i < 3; i++) { t.depth((s64)g.rgb[0][0] << 16, (s64)g.rgb[0][1] << 16, (s64)g.rgb[0][2] << 16); t.push(); } clk = 17; break;
  case 0x2D: case 0x2E: { s64 v = (op & 63) == 0x2D ? t.mac0((s64)g.zsf3 * (g.sz[1] + g.sz[2] + g.sz[3])) : t.mac0((s64)g.zsf4 * (g.sz[0] + g.sz[1] + g.sz[2] + g.sz[3])); v >>= 12; if (v < 0) { v = 0; t.f(18); } else if (v > 65535) { v = 65535; t.f(18); } g.otz = (u16)v; clk = 5; break; }
  case 0x3D: for (int i = 1; i < 4; i++) t.mac(i, (s64)g.ir[i] * g.ir[0]); t.irs(); t.push(); clk = 5; break;
  case 0x3E: for (int i = 1; i < 4; i++) t.mac(i, t.a44(i, (s64)g.mac[i] * (1ll << t.sh) + (s64)g.ir[i] * g.ir[0])); t.irs(); t.push(); clk = 5; break;
  default: break;
  }
  if (g.flag & 0x7F87E000) g.flag |= 0x80000000u; s->cpu.gteEnd = s->cyc + clk - 1;
}
u32 Ps1::gteR(int r) {
  P1Gte& g = s->gte; auto w = [](const void* p) { u32 v; memcpy(&v, p, 4); return v; };
  if (r < 6) return r & 1 ? (u32)(s32)g.v[r / 2][2] : w(g.v[r / 2]); if (r >= 8 && r < 12) return (u32)(s32)g.ir[r - 8]; if (r >= 12 && r < 16) return w(g.sxy[std::min(r - 12, 2)]); if (r >= 16 && r < 20) return g.sz[r - 16]; if (r >= 20 && r < 24) return w(g.rgb[r - 20]); if (r >= 24 && r < 28) return (u32)g.mac[r - 24];
  switch (r) { case 6: return w(g.rgbc); case 7: return g.otz; case 28: case 29: { u32 v = 0; for (int i = 0; i < 3; i++) v |= (u32)std::max(0, std::min(31, g.ir[i + 1] >> 7)) << i * 5; return v; } case 30: return g.lzcs; default: return g.lzcr; }
}
void Ps1::gteW(int r, u32 v) {
  P1Gte& g = s->gte; if (r < 6) { if (r & 1) g.v[r / 2][2] = (s16)v; else memcpy(g.v[r / 2], &v, 4); return; } if (r >= 8 && r < 12) { g.ir[r - 8] = (s16)v; return; } if (r >= 12 && r < 15) { memcpy(g.sxy[r - 12], &v, 4); return; } if (r >= 16 && r < 20) { g.sz[r - 16] = (u16)v; return; } if (r >= 20 && r < 24) { memcpy(g.rgb[r - 20], &v, 4); return; } if (r >= 24 && r < 28) { g.mac[r - 24] = (s32)v; return; }
  switch (r) { case 6: memcpy(g.rgbc, &v, 4); break; case 7: g.otz = (u16)v; break; case 15: memmove(g.sxy, g.sxy[1], 8); memcpy(g.sxy[2], &v, 4); break; case 28: for (int i = 0; i < 3; i++) g.ir[i + 1] = (s16)((v >> i * 5 & 31) << 7); break; case 30: { g.lzcs = v; u32 k = v >> 31 ? ~v : v; g.lzcr = k ? (u32)__builtin_clz(k) : 32; break; } }
}
static void matW(s16 m[3][3], int r, u32 v) { s16* p = &m[0][0]; p[r * 2] = (s16)v; if (r < 4) p[r * 2 + 1] = (s16)(v >> 16); }
static u32 matR(const s16 m[3][3], int r) { const s16* p = &m[0][0]; return r == 4 ? (u32)(s32)p[8] : (u16)p[r * 2] | (u32)(u16)p[r * 2 + 1] << 16; }
void Ps1::gteCtl(int r, u32 v) {
  P1Gte& g = s->gte; if (r < 24) { int k = r & 7; s32* t = r < 8 ? g.tr : r < 16 ? g.bk : g.fc; if (k < 5) matW(r < 8 ? g.rt : r < 16 ? g.lm : g.cm, k, v); else t[k - 5] = (s32)v; return; }
  switch (r) { case 24: g.ofx = (s32)v; break; case 25: g.ofy = (s32)v; break; case 26: g.h = (u16)v; break; case 27: g.dqa = (s16)v; break; case 28: g.dqb = (s32)v; break; case 29: g.zsf3 = (s16)v; break; case 30: g.zsf4 = (s16)v; break; case 31: g.flag = v & 0x7FFFF000; if (g.flag & 0x7F87E000) g.flag |= 0x80000000u; }
}
u32 Ps1::gteCtlR(int r) {
  P1Gte& g = s->gte; if (r < 24) { int k = r & 7; return k < 5 ? matR(r < 8 ? g.rt : r < 16 ? g.lm : g.cm, k) : (u32)(r < 8 ? g.tr : r < 16 ? g.bk : g.fc)[k - 5]; }
  switch (r) { case 24: return (u32)g.ofx; case 25: return (u32)g.ofy; case 26: return (u32)(s32)(s16)g.h; case 27: return (u32)(s32)g.dqa; case 28: return (u32)g.dqb; case 29: return (u32)(s32)g.zsf3; case 30: return (u32)(s32)g.zsf4; default: return g.flag; }
}
