// The video decoder used for film clips: unpacks blocks much like a JPEG picture.
// Data goes in 32 words at a time. Each finished block waits until the output
// queue has room, so the decoder runs ahead of the reader by about one block.
#include "ps1.h"
static const u8 ZIG[64] = {0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5, 12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28, 35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
static u32 blockWords(const P1Mdec& m) { static const u8 N[4] = {8, 16, 48, 32}; return N[m.depth]; }
u32 Ps1::mdecStat() {
  P1Mdec& m = s->mdec; int b = m.depth < 2 || m.mode != 1 ? 4 : m.blkNo < 2 ? m.blkNo + 4 : m.blkNo - 2; u32 v = (m.cnt & 0xFFFF) | (u32)b << 16 | (u32)m.b15 << 23 | (u32)m.sgn << 24 | (u32)m.depth << 25; bool last = !m.left && !m.inN && m.bufPos >= 64 && !m.stage;
  u32 more = m.stage == 2 && (m.depth < 2 || m.blkNo > 1) ? 32 : 0; if (m.enOut && (m.outN + more > 25 || (last && m.outN > 1))) v |= 1u << 27; if (m.enIn && mdecWants()) v |= 1u << 28; if (m.mode || m.outN) v |= 1u << 29; if (m.inN >= 32 || m.held) v |= 1u << 30; if (!m.outN) v |= 1u << 31; return v;
}
void Ps1::mdecCtl(u32 v) { P1Mdec& m = s->mdec; if (v >> 31) { m.cnt = m.left = 0; m.mode = m.stage = m.held = 0; m.outN = m.outAt = m.mbPos = 0; m.blkNo = 0; m.k = -1; m.depth = m.sgn = m.b15 = 0; m.inN = 0; m.bufPos = 64; s->ev[EV_MDEC] = NEVER; } m.enIn = v >> 30 & 1; m.enOut = v >> 29 & 1; dmaMdec(); }
bool Ps1::mdecWants() const { return s->mdec.left && !s->mdec.held && s->mdec.inN < 32; }
void Ps1::mdecCmd(u32 v) {
  P1Mdec& m = s->mdec; m.mode = v >> 29; m.depth = v >> 27 & 3; m.sgn = v >> 26 & 1; m.b15 = v >> 25 & 1; m.tablePos = 0; m.k = -1; m.blkNo = 0; m.inN = 0; m.bufPos = 64; m.held = 0; m.cnt = v & 0xFFFF;
  switch (m.mode) { case 1: m.left = v & 0xFFFF; break; case 2: m.left = v & 1 ? 32 : 16; break; case 3: m.left = 32; break; default: m.mode = 0; m.left = 0; return; } m.cnt = m.left - 1; if (!m.left) m.mode = 0;
}
void Ps1::mdecW(u32 v) {
  P1Mdec& m = s->mdec; if (!m.left) { if (!m.mode || (!m.stage && !m.inN && m.bufPos >= 64)) mdecCmd(v); else { m.cmd = v; m.held = 1; } return; } if (m.held || m.inN >= 32) return; m.left--; m.cnt = m.left - 1;
  if (m.mode == 2) { for (int i = 0; i < 4; i++) { (m.tablePos < 64 ? m.qy : m.qc)[m.tablePos & 63] = (u8)(v >> i * 8); m.tablePos = (m.tablePos + 1) & 127; } if (!m.left) m.mode = 0; }
  else if (m.mode == 3) { for (int i = 0; i < 2; i++) { m.scale[m.tablePos & 63] = (s16)(v >> i * 16); m.tablePos++; } if (!m.left) m.mode = 0; }
  else { m.inq[m.inN++] = v; if (!m.left) m.inN = 32; if (m.inN == 32 && !m.stage) mdecRun(); }
}
void Ps1::mdecRun() {
  P1Mdec& m = s->mdec; if (m.mode != 1) return;
  for (;;) {
    if (m.stage == 1) return;
    if (m.stage == 2) { if (m.depth < 2 || m.blkNo > 1) { if (m.outN > (m.depth == 3 ? 17u : 33u)) return; mdecPush(); } m.stage = 0; if (m.depth >= 2) m.blkNo = m.blkNo == 5 ? 0 : m.blkNo + 1; }
    if (m.bufPos >= 64) { if (m.inN < 32) break; for (int i = 0; i < 32; i++) { m.buf[i * 2] = (u16)m.inq[i]; m.buf[i * 2 + 1] = (u16)(m.inq[i] >> 16); } m.inN = 0; m.bufPos = 0; }
    while (m.bufPos < 64 && !m.stage) mdecHalf(m.buf[m.bufPos++]); if (m.stage) at(EV_MDEC, s->cyc + 448);
  }
  if (!m.left && m.k < 0 && !m.blkNo) m.mode = 0; if (!m.left && m.held) mdecCmd(m.cmd);
}
// Values are kept in half units. The second half of a block's place can be filled
// without an end marker, so the block also ends when its last place is written.
void Ps1::mdecHalf(u16 n) {
  P1Mdec& m = s->mdec; s16* b = m.blk[m.blkNo]; const u8* q = m.depth >= 2 && m.blkNo < 2 ? m.qc : m.qy; auto cl = [](s32 v) { return (s16)std::max(-2048, std::min(2047, v)); };
  auto done = [&] { idct(b); m.k = -1; m.stage = 1; }; s32 v = (s32)((u32)n << 22) >> 22;
  if (m.k < 0) { if (n == 0xFE00) return; memset(b, 0, 128); m.qs = n >> 10; b[0] = cl(m.qs ? v * q[0] * 2 : v * 4); m.k = 0; return; }
  m.k += (n >> 10) + 1; if (m.k > 63) { done(); return; }
  if (m.qs) { v = (v * q[m.k] * m.qs) >> 2; if (v && !(v & 1)) v += v < 0 ? 1 : -1; b[ZIG[m.k]] = cl(v); } else b[m.k] = cl(v * 4);
  if (m.k == 63) done();
}
void Ps1::idct(s16* b) {
  const s16* T = s->mdec.scale; s32 t[64], c[64]; for (int i = 0; i < 64; i++) c[i] = T[i] >> 3;
  for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { s32 v = 0; for (int z = 0; z < 8; z++) v += (b[y + z * 8] * c[x + z * 8]) >> 5; t[x + y * 8] = v / 64; }
  for (int x = 0; x < 8; x++) for (int y = 0; y < 8; y++) { s32 v = 0; for (int z = 0; z < 8; z++) v += t[y + z * 8] * c[x + z * 8]; v = (v + 0x8000) >> 16; b[x + y * 8] = (s16)std::max(-128, std::min(127, (s32)((u32)v << 23) >> 23)); }
}
void Ps1::mdecPush() {       // turns the finished block into pixels
  P1Mdec& m = s->mdec; u8 o[192]; memset(o, 0, sizeof o); int off = m.sgn ? 0 : 128; auto c8 = [](s32 v) { return std::max(-128, std::min(127, v)); }; const s16* q = m.blk[m.blkNo]; auto cut = [&](s32 v, int by, int top) { return std::min(top, (v + 128 + (1 << by >> 1)) >> by) ^ (m.sgn ? (top + 1) >> 1 : 0); };
  if (m.depth < 2) { for (int i = 0; i < 64; i++) if (m.depth) o[i] = (u8)(q[i] + off); else o[i >> 1] |= (u8)(cut(q[i], 4, 15) << (i & 1) * 4); }
  else for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { int by = m.blkNo - 2, c = (x + (by & 1) * 8) / 2 + (y + (by >> 1) * 8) / 2 * 8, i = x + y * 8; s32 R = m.blk[0][c], B = m.blk[1][c], Y = q[i], r = c8(Y + ((R * 359 + 128) >> 8)), g = c8(Y + ((R * -183 + B * -88 + 128) >> 8)), b = c8(Y + ((B * 454 + 128) >> 8)); if (m.depth == 2) { o[i * 3] = (u8)(r + off); o[i * 3 + 1] = (u8)(g + off); o[i * 3 + 2] = (u8)(b + off); } else { u16 w = (u16)(cut(r, 3, 31) | cut(g, 3, 31) << 5 | cut(b, 3, 31) << 10 | m.b15 << 15); memcpy(o + i * 2, &w, 2); } }
  u32 n = blockWords(m); for (u32 i = 0; i < n; i++) memcpy(&m.out[(m.outAt + m.outN++) & 127], o + i * 4, 4);
}
u32 Ps1::mdecPop() { P1Mdec& m = s->mdec; if (!m.outN) return ~0u; u32 v = m.out[m.outAt]; m.outAt = (m.outAt + 1) & 127; m.outN--; if (++m.mbPos >= blockWords(m) * 4) m.mbPos = 0; if (m.stage == 2) mdecRun(); return v; }
// The picture comes out as four 8x8 blocks; the transfer to memory puts them side by side.
s32 Ps1::mdecPlace() const { const P1Mdec& m = s->mdec; if (m.depth < 2) return 0; int w = m.depth == 2 ? 6 : 4, i = (int)m.mbPos, b = i / (w * 8) & 3, r = i / w & 7; return (b >> 1) * 16 * w + r * 2 * w + (b & 1) * w + i % w - i; }
