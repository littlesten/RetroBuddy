// Loads a PNG, JPG or BMP and shrinks it to fit, averaging so it stays smooth.
#include "util.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 12000
#include "stb_image.h"
#include <cmath>
#include <cstdio>
#define NANOSVG_IMPLEMENTATION
#define NANOSVGRAST_IMPLEMENTATION
#include "nanosvg.h"
#include "nanosvgrast.h"
// Console logos come as SVG drawings. They're drawn straight at the size wanted, trimmed of any empty edges.
static u32* drawSvg(std::vector<u8>& d, int max, int& w, int& h) {
  d.push_back(0); NSVGimage* im = nsvgParse((char*)d.data(), "px", 96); if (!im) return nullptr; u32* o = nullptr; float b[4] = {1e9f, 1e9f, -1e9f, -1e9f};
  for (auto* s = im->shapes; s; s = s->next) if (s->flags & NSVG_FLAGS_VISIBLE) { float e = s->stroke.type ? s->strokeWidth / 2 : 0; b[0] = std::min(b[0], s->bounds[0] - e); b[1] = std::min(b[1], s->bounds[1] - e); b[2] = std::max(b[2], s->bounds[2] + e); b[3] = std::max(b[3], s->bounds[3] + e); }
  if (im->width > 0 && im->height > 0) { b[0] = std::max(b[0], 0.f); b[1] = std::max(b[1], 0.f); b[2] = std::min(b[2], im->width); b[3] = std::min(b[3], im->height); } float W = b[2] - b[0], H = b[3] - b[1];
  if (std::isfinite(W) && std::isfinite(H) && W > .01f && H > .01f && W < 1e6f && H < 1e6f) if (NSVGrasterizer* r = nsvgCreateRasterizer()) {
    float k = max / std::max(W, H); w = std::max(1, std::min(max, (int)std::ceil(W * k))); h = std::max(1, std::min(max, (int)std::ceil(H * k))); std::vector<u8> t((size_t)w * h * 4); nsvgRasterize(r, im, -b[0] * k, -b[1] * k, k, t.data(), w, h, w * 4); nsvgDeleteRasterizer(r);
    o = new u32[(size_t)w * h]; for (size_t i = 0; i < (size_t)w * h; i++) { const u8* q = &t[i * 4]; o[i] = (u32)q[3] << 24 | q[0] << 16 | q[1] << 8 | q[2]; } }
  nsvgDelete(im); return o;
}
u32* loadPicture(const fs::path& p, int max, int& w, int& h) {
  std::vector<u8> d; if (!readFile(p, d, 40u << 20) || d.empty()) return nullptr; if (d[0] == '<') return d.size() < (2u << 20) ? drawSvg(d, max, w, h) : nullptr; int W, H, n; if (!stbi_info_from_memory(d.data(), (int)d.size(), &W, &H, &n) || W < 1 || H < 1 || (long long)W * H > 60000000) return nullptr;
  u8* s = stbi_load_from_memory(d.data(), (int)d.size(), &W, &H, &n, 4); if (!s) return nullptr; double k = std::min(1.0, (double)max / std::max(W, H)); w = std::max(1, (int)(W * k)); h = std::max(1, (int)(H * k)); u32* o = new u32[(size_t)w * h];
  for (int y = 0; y < h; y++) { int y0 = (int)((long long)y * H / h), y1 = std::max(y0 + 1, (int)((long long)(y + 1) * H / h)); for (int x = 0; x < w; x++) { int x0 = (int)((long long)x * W / w), x1 = std::max(x0 + 1, (int)((long long)(x + 1) * W / w)); u64 r = 0, g = 0, b = 0, a = 0, c = 0; for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) { const u8* q = s + ((size_t)j * W + i) * 4; r += q[0] * q[3]; g += q[1] * q[3]; b += q[2] * q[3]; a += q[3]; c++; } o[(size_t)y * w + x] = a ? (u32)(a / c) << 24 | (u32)(r / a) << 16 | (u32)(g / a) << 8 | (u32)(b / a) : 0; } }
  stbi_image_free(s); return o;
}
