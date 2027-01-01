// Loads a PNG, JPG or BMP and shrinks it to fit, averaging so it stays smooth.
#include "util.h"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_NO_STDIO
#define STBI_MAX_DIMENSIONS 12000
#include "stb_image.h"
u32* loadPicture(const fs::path& p, int max, int& w, int& h) {
  std::vector<u8> d; if (!readFile(p, d, 40u << 20) || d.empty()) return nullptr; int W, H, n; if (!stbi_info_from_memory(d.data(), (int)d.size(), &W, &H, &n) || W < 1 || H < 1 || (long long)W * H > 60000000) return nullptr;
  u8* s = stbi_load_from_memory(d.data(), (int)d.size(), &W, &H, &n, 4); if (!s) return nullptr; double k = std::min(1.0, (double)max / std::max(W, H)); w = std::max(1, (int)(W * k)); h = std::max(1, (int)(H * k)); u32* o = new u32[(size_t)w * h];
  for (int y = 0; y < h; y++) { int y0 = (int)((long long)y * H / h), y1 = std::max(y0 + 1, (int)((long long)(y + 1) * H / h)); for (int x = 0; x < w; x++) { int x0 = (int)((long long)x * W / w), x1 = std::max(x0 + 1, (int)((long long)(x + 1) * W / w)); u64 r = 0, g = 0, b = 0, a = 0, c = 0; for (int j = y0; j < y1; j++) for (int i = x0; i < x1; i++) { const u8* q = s + ((size_t)j * W + i) * 4; r += q[0] * q[3]; g += q[1] * q[3]; b += q[2] * q[3]; a += q[3]; c++; } o[(size_t)y * w + x] = a ? (u32)(a / c) << 24 | (u32)(r / a) << 16 | (u32)(g / a) << 8 | (u32)(b / a) : 0; } }
  stbi_image_free(s); return o;
}
