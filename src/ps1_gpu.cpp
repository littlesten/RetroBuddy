// The graphics chip: polygons, lines, rectangles and picture copies, drawn in software into its 1 MB of video memory.
#include "ps1.h"
struct GVert { s32 x, y, u, v, r, g, b; };
static const s8 DITHER[4][4] = {{-4, 0, -3, 1}, {2, -2, 3, -1}, {-3, 1, -4, 0}, {3, -1, 2, -2}};
void Ps1::gpuReset() { P1Gpu& g = s->gpu; g.stat = 0x14802000 & ~0x14000000u; g.n = g.mode = 0; g.need = 1; g.hr = 0x200 | 0xC00 << 12; g.vr = 0x10 | 0x100 << 10; g.dispStart = 0; g.x0 = g.y0 = g.x1 = g.y1 = 0; g.ox = g.oy = 0; g.tw = 0; g.maskSet = g.maskChk = 0; g.rectX = g.rectY = 0; g.areaTL = g.areaBR = g.offs = 0; g.dispOff = 1; g.clutKey = ~0u; g.busy = 0; g.tx = g.ty = 0; }
u32 Ps1::gpuStat() {
  P1Gpu& g = s->gpu; u32 v = g.stat & 0x01FFC7FF & ~0x2000u; v |= g.maskSet << 11 | g.maskChk << 12; bool il = g.stat >> 22 & 1; v |= (!il || g.field ? 0x2000u : 0); if (g.dispOff) v |= 0x800000; else v &= ~0x800000u; v |= g.stat & 0x61000000; bool idle = g.busy <= s->cyc + 40; bool rd = g.mode == 2;
  if (idle && !g.mode && !g.n) v |= 1u << 26; if (rd) v |= 1u << 27; if (g.busy <= s->cyc + 600 && !rd) v |= 1u << 28; u32 dir = g.stat >> 29 & 3; if (dir == 1 || (dir == 2 && (v >> 28 & 1)) || (dir == 3 && rd)) v |= 1u << 25;
  if (!g.vbl) v |= (u32)((g.stat >> 19 & 1) && il ? g.field : g.line & 1) << 31; return v;
}
u32 Ps1::gpuRead() {
  P1Gpu& g = s->gpu; if (g.mode != 2) return g.readLatch; u32 v = 0; for (int i = 0; i < 2; i++) { v |= (u32)s->vram[(g.ty + g.cy) & 511][(g.tx + g.cx) & 1023] << i * 16; if (++g.cx >= g.tw_) { g.cx = 0; if (++g.cy >= g.th) { g.mode = 0; break; } } } if (g.readFirst & 1) { g.readFirst = 0; g.buf[15] = v; } g.readLatch = g.mode == 2 ? v : g.buf[15]; return v;
}
void Ps1::gp1(u32 v) {
  P1Gpu& g = s->gpu; u32 c = v >> 24 & 63;
  switch (c) {
  case 0: { bool a = g.allow2m; s64 b = g.busy; for (int i = 0; i < 3; i++) timSync(i); gpuReset(); g.busy = std::min(b, s->cyc); g.allow2m = a; timNext(); break; } case 1: g.n = 0; g.mode = 0; g.clutKey = ~0u; g.busy = std::min(g.busy, s->cyc); break; case 2: g.stat &= ~0x1000000u; break; case 3: g.dispOff = v & 1; break; case 4: g.stat = (g.stat & ~0x60000000u) | (v & 3) << 29; break; case 5: g.dispStart = v & 0x7FFFF; break; case 6: g.hr = v & 0xFFFFFF; break; case 7: g.vr = v & 0xFFFFF; break;
  case 8: for (int i = 0; i < 3; i++) timSync(i); g.stat = (g.stat & ~0x7F4000u) | (v & 63) << 17 | (v & 64) << 10 | (v & 128) << 7; timNext(); break; case 9: g.allow2m = v & 1; break; default: if (c >= 16 && c < 32) switch (v & 15) { case 2: g.readLatch = (g.readLatch & 0xFFF00000) | g.tw; break; case 3: g.readLatch = (g.readLatch & 0xFFF00000) | g.areaTL; break; case 4: g.readLatch = (g.readLatch & 0xFFF00000) | g.areaBR; break; case 5: g.readLatch = g.offs; break; case 7: g.readLatch = 2; break; case 8: g.readLatch = 0; break; } }
}
void Ps1::setTpage(u32 v) { P1Gpu& g = s->gpu; g.stat = (g.stat & ~0x81FFu) | (v & 0x1FF) | (g.allow2m ? (v & 0x800) << 4 : 0); }
void Ps1::vramPut(u16 v) { P1Gpu& g = s->gpu; u16& d = s->vram[(g.ty + g.cy) & 511][(g.tx + g.cx) & 1023]; if (!(g.maskChk && (d & 0x8000))) d = v | (g.maskSet ? 0x8000 : 0); if (++g.cx >= g.tw_) { g.cx = 0; if (++g.cy >= g.th) g.mode = 0; } }
void Ps1::gp0(u32 v) {
  P1Gpu& g = s->gpu; if (g.mode == 1) { vramPut((u16)v); if (g.mode == 1) vramPut((u16)(v >> 16)); if (!(g.cy & 7) && g.cx < 2) cost(g.tw_ * 4); return; }
  if (g.mode == 3) { if ((v & 0xF000F000) == 0x50005000 && g.polyHave > 1 && !(g.polyShade && g.polyColour)) { g.mode = 0; return; } if (g.polyShade && !g.polyColour) { g.polyColour = 1; g.buf[1] = v; return; } u32 c = g.polyShade ? g.buf[1] : g.polyC; g.polyColour = 0; if (g.polyHave) lineSeg(g.polyC, g.polyV, c, v); g.polyC = c; g.polyV = v; if (g.polyHave < 2) g.polyHave++; return; }
  if (!g.n) { g.cmd = v >> 24; u32 c = g.cmd; switch (c >> 5) { case 0: g.need = c == 2 ? 3 : 1; break; case 1: { u32 k = c & 8 ? 4 : 3; g.need = 1 + k * (c & 4 ? 2 : 1) + (c & 16 ? k - 1 : 0); break; } case 2: if (c & 8) { g.mode = 3; g.polyShade = c >> 4 & 1; g.polyC = v & 0xFFFFFF; g.polyColour = g.polyShade; g.buf[1] = v & 0xFFFFFF; g.polyHave = 0; return; } g.need = c & 16 ? 4 : 3; break; case 3: g.need = 2 + (c >> 2 & 1) + (c >> 3 & 3 ? 0 : 1); break; case 4: g.need = 4; break; case 5: case 6: g.need = 3; break; default: g.need = 1; } }
  g.buf[g.n++] = v; if (g.n < g.need) return; g.n = 0; draw();
}
void Ps1::draw() {
  P1Gpu& g = s->gpu; u32 v = g.buf[0]; switch (g.cmd >> 5) {
  case 0: if (g.cmd == 2) fill(); else if (g.cmd == 1) g.clutKey = ~0u; else if (g.cmd == 0x1F) { if (!(g.stat >> 24 & 1)) { g.stat |= 1u << 24; irq(IRQ_GPU); } } break; case 1: poly(); break; case 2: { bool sh = g.cmd & 16; lineSeg(v & 0xFFFFFF, g.buf[1], sh ? g.buf[2] & 0xFFFFFF : v & 0xFFFFFF, g.buf[sh ? 3 : 2]); break; } case 3: rect(); break; case 4: copyVV(); break;
  case 5: case 6: g.tx = g.buf[1] & 1023; g.ty = g.buf[1] >> 16 & 511; g.tw_ = (u16)((((g.buf[2] & 0xFFFF) - 1) & 1023) + 1); g.th = (u16)(((((g.buf[2] >> 16) - 1) & 511)) + 1); g.cx = g.cy = 0; g.mode = g.cmd >> 5 == 5 ? 1 : 2; g.readFirst = g.mode == 2; break;
  default: switch (g.cmd) { case 0xE1: g.stat = (g.stat & ~0x87FFu) | (v & 0x7FF) | (g.allow2m ? (v & 0x800) << 4 : 0); g.rectX = v >> 12 & 1; g.rectY = v >> 13 & 1; break; case 0xE2: g.tw = v & 0xFFFFF; break; case 0xE3: g.areaTL = v & 0xFFFFF; g.x0 = v & 1023; g.y0 = v >> 10 & 511; break; case 0xE4: g.areaBR = v & 0xFFFFF; g.x1 = v & 1023; g.y1 = v >> 10 & 511; break; case 0xE5: g.offs = v & 0x3FFFFF; g.ox = (s32)(v << 21) >> 21; g.oy = (s32)(v << 10) >> 21; break; case 0xE6: g.maskSet = v & 1; g.maskChk = v >> 1 & 1; break; } }
}
bool Ps1::skipLine(int y) const { const P1Gpu& g = s->gpu; return (g.stat >> 19 & 1) && (g.stat >> 22 & 1) && !(g.stat >> 10 & 1) && ((y ^ (g.vbl ? 0 : g.field)) & 1) == 0; }
void Ps1::fill() {
  P1Gpu& g = s->gpu; u32 c = g.buf[0]; u16 p = (u16)((c >> 3 & 31) | (c >> 11 & 31) << 5 | (c >> 19 & 31) << 10); int x = g.buf[1] & 0x3F0, y = g.buf[1] >> 16 & 511, w = ((g.buf[2] & 1023) + 15) & ~15, h = g.buf[2] >> 16 & 511; cost(46 + (s64)w * h * 9 / 100 + h);
  for (int j = 0; j < h; j++) { int q = (y + j) & 511; if (skipLine(q)) continue; u16* r = s->vram[q]; for (int i = 0; i < w; i++) r[(x + i) & 1023] = p; }
}
void Ps1::copyVV() {
  P1Gpu& g = s->gpu; int sx = g.buf[1] & 1023, sy = g.buf[1] >> 16 & 511, dx = g.buf[2] & 1023, dy = g.buf[2] >> 16 & 511, w = (((g.buf[3] & 0xFFFF) - 1) & 1023) + 1, h = (((g.buf[3] >> 16) - 1) & 511) + 1; u16 m = g.maskSet ? 0x8000 : 0; cost(20 + (s64)w * h * 138 / 100); u16 t[128];
  for (int j = 0; j < h; j++) { const u16* a = s->vram[(sy + j) & 511]; u16* b = s->vram[(dy + j) & 511]; for (int k = 0; k < w; k += 128) { int n = std::min(128, w - k); for (int i = 0; i < n; i++) t[i] = a[(sx + k + i) & 1023]; for (int i = 0; i < n; i++) { u16& d = b[(dx + k + i) & 1023]; if (!(g.maskChk && (d & 0x8000))) d = t[i] | m; } } }
}
void Ps1::loadClut(u32 c) { P1Gpu& g = s->gpu; u32 mode = g.stat >> 7 & 3; if (mode > 1) return; u32 key = (c & 0x7FFF) | mode << 16; if (key == g.clutKey) return; g.clutKey = key; int x = (c & 63) * 16, y = c >> 6 & 511, n = mode ? 256 : 16; for (int i = 0; i < n; i++) g.clut[i] = s->vram[y][(x + i) & 1023]; cost(n); }
// ---- one row of pixels
namespace { struct Span { u16* row; const u16 (*vr)[1024]; const u16* clut; int y; s32 u, v, r, g, b, du, dv, dr, dg, db; int tx, ty; u8 ua, uo, va, vo; int semi; bool chk; u16 set; };
inline u16 mix(u16 d, u32 r, u32 g, u32 b, int m) {
  u32 dr = d & 31, dg = d >> 5 & 31, db = d >> 10 & 31; switch (m) { case 0: r = (r + dr) >> 1; g = (g + dg) >> 1; b = (b + db) >> 1; break; case 1: r = std::min(31u, r + dr); g = std::min(31u, g + dg); b = std::min(31u, b + db); break; case 2: r = dr > r ? dr - r : 0; g = dg > g ? dg - g : 0; b = db > b ? db - b : 0; break; default: r = std::min(31u, dr + (r >> 2)); g = std::min(31u, dg + (g >> 2)); b = std::min(31u, db + (b >> 2)); } return (u16)(r | g << 5 | b << 10); }
// TEX: 0 none, 1 four bits, 2 eight bits, 3 fifteen bits. MOD: coloured by the polygon (always, when there's no texture)
template <int TEX, bool MOD, bool DITH, bool SEMI> void span(Span& p, int x0, int x1) {
  s32 u = p.u, v = p.v, r = p.r, g = p.g, b = p.b; const s8* dt = DITHER[p.y & 3];
  for (int x = x0; x < x1; x++, u += p.du, v += p.dv, r += p.dr, g += p.dg, b += p.db) {
    u16& d = p.row[x]; if (p.chk && (d & 0x8000)) continue; u16 t = 0; if (TEX) { u32 a = ((u32)(u >> 12) & p.ua) | p.uo, c = ((u32)(v >> 12) & p.va) | p.vo; const u16* q = p.vr[(p.ty + c) & 511]; if (TEX == 1) t = p.clut[q[(p.tx + (a >> 2)) & 1023] >> (a & 3) * 4 & 15]; else if (TEX == 2) t = p.clut[q[(p.tx + (a >> 1)) & 1023] >> (a & 1) * 8 & 255]; else t = q[(p.tx + a) & 1023]; if (!t) continue; }
    u32 R, G, B; if (TEX && !MOD) { R = t & 31; G = t >> 5 & 31; B = t >> 10 & 31; } else {
      s32 a = r >> 12, c = g >> 12, e = b >> 12; if (TEX) { a = (s32)(t & 31) * a >> 4; c = (s32)(t >> 5 & 31) * c >> 4; e = (s32)(t >> 10 & 31) * e >> 4; } if (DITH) { int k = dt[x & 3]; a += k; c += k; e += k; } a = a < 0 ? 0 : a > 255 ? 255 : a; c = c < 0 ? 0 : c > 255 ? 255 : c; e = e < 0 ? 0 : e > 255 ? 255 : e; R = (u32)a >> 3; G = (u32)c >> 3; B = (u32)e >> 3; }
    u16 o = SEMI && (!TEX || (t & 0x8000)) ? mix(d, R, G, B, p.semi) : (u16)(R | G << 5 | B << 10); d = o | (t & 0x8000) | p.set;
  }
}
typedef void (*SpanFn)(Span&, int, int);
#define S4(T, M) {{span<T, M, false, false>, span<T, M, false, true>}, {span<T, M, true, false>, span<T, M, true, true>}}
const SpanFn SPAN[4][2][2][2] = {{S4(0, true), S4(0, true)}, {S4(1, false), S4(1, true)}, {S4(2, false), S4(2, true)}, {S4(3, false), S4(3, true)}}; }
static void texSetup(Span& p, const P1Gpu& g) { p.tx = (g.stat & 15) * 64; p.ty = (g.stat >> 4 & 1) * 256; u32 mx = (g.tw & 31) * 8, my = (g.tw >> 5 & 31) * 8; p.ua = (u8)~mx; p.va = (u8)~my; p.uo = (u8)((g.tw >> 10 & 31) * 8 & mx); p.vo = (u8)((g.tw >> 15 & 31) * 8 & my); }
// Where an edge crosses each row, kept exactly as whole and remainder
namespace { struct Edge { s32 x, step, rem, add, den; void set(s32 xa, s32 ya, s32 xb, s32 yb, s32 y) { den = yb - ya; s32 dx = xb - xa; if (den <= 0) { x = xa; step = rem = add = 0; den = 1; return; } step = dx / den; add = dx % den; if (add < 0) { add += den; step--; } s64 n = (s64)dx * (y - ya); s64 q = n / den, r = n % den; if (r < 0) { r += den; q--; } x = xa + (s32)q; rem = (s32)r; } s32 ceil() const { return x + (rem > 0); } void next() { x += step; rem += add; if (rem >= den) { rem -= den; x++; } } }; }
void Ps1::tri(const GVert* a, const GVert* b, const GVert* c, u32 cmd) {
  P1Gpu& g = s->gpu; const GVert* v[3] = {a, b, c}; s32 lx = std::min(a->x, std::min(b->x, c->x)), hx = std::max(a->x, std::max(b->x, c->x)), ly = std::min(a->y, std::min(b->y, c->y)), hy = std::max(a->y, std::max(b->y, c->y)); if (hx - lx > 1023 || hy - ly > 511) return;
  if (lx < -1024 || ly < -1024) { GVert t[3] = {*a, *b, *c}; int dx = lx < -1024 ? 2048 : 0, dy = ly < -1024 ? 2048 : 0; if (dx) { for (auto& q : t) q.x += dx; tri(t, t + 1, t + 2, cmd); } if (dy) { for (auto& q : t) { q.x -= dx; q.y += dy; } tri(t, t + 1, t + 2, cmd); } if (hx < 0 || hy < 0) return; }      // pixel addresses wrap round
  s64 den = (s64)(b->x - a->x) * (c->y - a->y) - (s64)(c->x - a->x) * (b->y - a->y); if (!den) return;
  const GVert* o = v[0]; for (auto* q : v) if (q->x < o->x) o = q;
  auto gx = [&](s32 A, s32 B, s32 C) { return (s32)(((s64)(B - A) * (c->y - a->y) - (s64)(C - A) * (b->y - a->y)) * 4096 / den); }; auto gy = [&](s32 A, s32 B, s32 C) { return (s32)(((s64)(b->x - a->x) * (C - A) - (s64)(c->x - a->x) * (B - A)) * 4096 / den); };
  Span p; bool tex = cmd & 4, raw = cmd & 1, sh = cmd & 16, semi = cmd & 2; p.vr = s->vram; p.clut = g.clut; p.chk = g.maskChk; p.set = g.maskSet ? 0x8000 : 0; p.semi = g.stat >> 5 & 3; texSetup(p, g); s32 y_[5] = {}; p.dr = p.dg = p.db = p.du = p.dv = 0; if (sh) { p.dr = gx(a->r, b->r, c->r); p.dg = gx(a->g, b->g, c->g); p.db = gx(a->b, b->b, c->b); y_[0] = gy(a->r, b->r, c->r); y_[1] = gy(a->g, b->g, c->g); y_[2] = gy(a->b, b->b, c->b); } if (tex) { p.du = gx(a->u, b->u, c->u); p.dv = gx(a->v, b->v, c->v); y_[3] = gy(a->u, b->u, c->u); y_[4] = gy(a->v, b->v, c->v); }
  int mode = tex ? std::min<int>(3, (g.stat >> 7 & 3) + 1) : 0; bool dith = (g.stat >> 9 & 1) && (sh || (tex && !raw)); SpanFn fn = SPAN[mode][tex ? !raw : 1][dith][semi]; std::sort(v, v + 3, [](const GVert* p1, const GVert* p2) { return p1->y < p2->y; });
  bool longLeft = (s64)(v[1]->x - v[0]->x) * (v[2]->y - v[0]->y) > (s64)(v[2]->x - v[0]->x) * (v[1]->y - v[0]->y); s64 px = 0, rows = 0; int ax0 = g.x0, ax1 = g.x1 + 1;
  for (int half = 0; half < 2; half++) {
    const GVert *ta = half ? v[1] : v[0], *tb = half ? v[2] : v[1]; s32 y0 = std::max(ta->y, g.y0), y1 = std::min(tb->y, g.y1 + 1); if (y0 >= y1) continue; Edge L, E; L.set(v[0]->x, v[0]->y, v[2]->x, v[2]->y, y0); E.set(ta->x, ta->y, tb->x, tb->y, y0);
    for (s32 y = y0; y < y1; y++, L.next(), E.next()) { if (skipLine(y)) continue; s32 x0 = (longLeft ? L : E).ceil(), x1 = (longLeft ? E : L).ceil(); x0 = std::max(x0, ax0); x1 = std::min(x1, ax1); if (x0 >= x1) continue; s32 dx = x0 - o->x, dy = y - o->y; auto at_ = [&](s32 k, s32 ddx, s32 ddy) { return (s32)((u32)k * 4096 + 2048 + (u32)ddx * (u32)dx + (u32)ddy * (u32)dy); };
      p.y = y; p.row = s->vram[y & 511]; p.r = at_(o->r, p.dr, y_[0]); p.g = at_(o->g, p.dg, y_[1]); p.b = at_(o->b, p.db, y_[2]); p.u = at_(o->u, p.du, y_[3]); p.v = at_(o->v, p.dv, y_[4]); fn(p, x0, x1); px += x1 - x0; rows++; }
  }
  cost((tex ? 90 : 40) + (sh ? 60 : 0) + rows + (tex ? px * 2 : semi || g.maskChk ? px * 82 / 100 : px * 55 / 100));
}
void Ps1::poly() {
  P1Gpu& g = s->gpu; u32 c = g.cmd; int n = c & 8 ? 4 : 3, k = 0; bool tex = c & 4, sh = c & 16; GVert v[4]; u32 col = g.buf[0], clut = 0; auto sx = [](u32 q) { return (s32)(q << 21) >> 21; };
  for (int i = 0; i < n; i++) { if (i == 0 || sh) { if (i == 0) k = 1; else col = g.buf[k++]; } v[i].r = col & 255; v[i].g = col >> 8 & 255; v[i].b = col >> 16 & 255; u32 q = g.buf[k++]; v[i].x = sx(q) + g.ox; v[i].y = sx(q >> 16) + g.oy; v[i].u = v[i].v = 0; if (tex) { u32 t = g.buf[k++]; v[i].u = t & 255; v[i].v = t >> 8 & 255; if (i == 0) clut = t >> 16; if (i == 1) setTpage(t >> 16); } }
  if (tex) loadClut(clut); tri(&v[0], &v[1], &v[2], c); if (n == 4) tri(&v[1], &v[2], &v[3], c);
}
void Ps1::rect() {
  P1Gpu& g = s->gpu; u32 c = g.cmd, col = g.buf[0], q = g.buf[1], t = 0; int k = 2, w, h; bool tex = c & 4, raw = c & 1, semi = c & 2; if (tex) t = g.buf[k++]; switch (c >> 3 & 3) { case 0: w = g.buf[k] & 1023; h = g.buf[k] >> 16 & 511; break; case 1: w = h = 1; break; case 2: w = h = 8; break; default: w = h = 16; }
  auto sx = [](u32 z) { return (s32)(z << 21) >> 21; }; s32 x = sx(q) + g.ox, y = sx(q >> 16) + g.oy; if (x < -1024) x += 2048; if (y < -1024) y += 2048; if (tex) loadClut(t >> 16); Span p; p.vr = s->vram; p.clut = g.clut; p.chk = g.maskChk; p.set = g.maskSet ? 0x8000 : 0; p.semi = g.stat >> 5 & 3; texSetup(p, g); p.dr = p.dg = p.db = p.dv = 0; p.du = g.rectX ? -4096 : 4096; p.r = (col & 255) << 12; p.g = (col >> 8 & 255) << 12; p.b = (col >> 16 & 255) << 12;
  s32 x0 = std::max(x, g.x0), x1 = std::min(x + w, g.x1 + 1), y0 = std::max(y, g.y0), y1 = std::min(y + h, g.y1 + 1); int u0 = t & 255, v0 = t >> 8 & 255; if (g.rectX) u0 |= 1; int mode = tex ? std::min<int>(3, (g.stat >> 7 & 3) + 1) : 0; SpanFn fn = SPAN[mode][tex ? !raw : 1][0][semi]; if (x0 >= x1 || y0 >= y1) { cost(16); return; }
  for (s32 i = y0; i < y1; i++) { if (skipLine(i)) continue; p.y = i; p.row = s->vram[i & 511]; p.u = (g.rectX ? u0 - (x0 - x) : u0 + (x0 - x)) * 4096; p.v = (g.rectY ? v0 - (i - y) : v0 + (i - y)) * 4096; if (!tex || g.rectX || !(u0 & 1)) { fn(p, x0, x1); continue; }
    // from an odd start, the first texel of each stretch the texture cache holds comes out as the one before it
    int cl = 16 >> (mode - 1); s32 u = u0 + (x0 - x); for (s32 a = x0; a < x1;) { if (!(u & (cl - 1)) && a > x) { p.u = (u - 1) * 4096; fn(p, a, a + 1); a++; u++; } else { s32 b = std::min(x1, a + (cl - (u & (cl - 1)))); p.u = u * 4096; fn(p, a, b); u += b - a; a = b; } } }
  s64 px = (s64)(x1 - x0) * (y1 - y0); cost(16 + (y1 - y0) + (tex ? px * 109 / 100 : semi || g.maskChk ? px * 82 / 100 : px * 55 / 100));
}
void Ps1::lineSeg(u32 c0, u32 v0, u32 c1, u32 v1) {
  P1Gpu& g = s->gpu; auto sx = [](u32 z) { return (s32)(z << 21) >> 21; }; s32 xa = sx(v0) + g.ox, ya = sx(v0 >> 16) + g.oy, xb = sx(v1) + g.ox, yb = sx(v1 >> 16) + g.oy; s32 n = std::max(std::abs(xb - xa), std::abs(yb - ya)); if (std::abs(xb - xa) > 1023 || std::abs(yb - ya) > 511) return; if (xa >= xb && n) { std::swap(xa, xb); std::swap(ya, yb); std::swap(c0, c1); }
  const s64 ONE = 1ll << 32; auto div = [&](s64 d) { d *= ONE; return n ? (d < 0 ? d - (n - 1) : d > 0 ? d + (n - 1) : d) / n : 0; }; s64 dx = div(xb - xa), dy = div(yb - ya), x = xa * ONE + ONE / 2 - 1024, y = ya * ONE + ONE / 2 - (dy < 0 ? 1024 : 0); s32 c[3], dc[3]; for (int i = 0; i < 3; i++) { s32 p = c0 >> i * 8 & 255, q = c1 >> i * 8 & 255; c[i] = p * 4096 + 2048; dc[i] = n ? (q - p) * 4096 / n : 0; }
  bool semi = g.cmd & 2, dith = g.stat >> 9 & 1; int sm = g.stat >> 5 & 3; cost(16 + n);
  for (s32 i = 0; i <= n; i++, x += dx, y += dy) { s32 X = (s32)(x >> 32) & 2047, Y = (s32)(y >> 32) & 2047; if (X >= g.x0 && X <= g.x1 && Y >= g.y0 && Y <= g.y1 && !skipLine(Y)) { u16& d = s->vram[Y & 511][X & 1023]; if (!(g.maskChk && (d & 0x8000))) { u32 o[3]; for (int k = 0; k < 3; k++) { int e = (c[k] >> 12) + (dith ? DITHER[Y & 3][X & 3] : 0); o[k] = (u32)std::max(0, std::min(255, e)) >> 3; } d = (semi ? mix(d, o[0], o[1], o[2], sm) : (u16)(o[0] | o[1] << 5 | o[2] << 10)) | (g.maskSet ? 0x8000 : 0); } } for (int k = 0; k < 3; k++) c[k] += dc[k]; }
}
