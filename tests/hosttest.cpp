// hosttest <gba|md|/path/reference_libretro.so> ROM frames out_prefix [every] : runs a game with a fixed button pattern and writes pictures (and audio), so two emulators can be compared
#include "../src/gba.h"
#ifdef HAVE_MD
#include "../src/md.h"
#endif
#include <dlfcn.h>
#include <cstring>
#include <cstdlib>
#include <cstdarg>
#include <fstream>
#include <iterator>
static u32 pad(int f) { if (getenv("NOKEYS")) return 0; int p = f / 20 % 12; u32 k = f < 200 ? 0 : p == 1 ? 1 << K_START : p == 4 ? 1 << K_A : p == 7 ? 1 << K_RIGHT : p == 9 ? 1 << K_DOWN : 0; return k; }
static std::vector<u8> fb; static int fw, fh, pf = 0; static std::vector<s16> au; static u32 keys;
static void ppm(const std::string& n, const u32* p, int w, int h) { FILE* f = fopen(n.c_str(), "wb"); fprintf(f, "P6 %d %d 255\n", w, h); for (int i = 0; i < w * h; i++) { u8 c[3] = {u8(p[i] >> 16), u8(p[i] >> 8), u8(p[i])}; fwrite(c, 1, 3, f); } fclose(f); }
static std::vector<u32> rgb; static bool env(unsigned c, void* d) { if (c == 10) { pf = *(int*)d; return true; } if (c == 9 || c == 31) { *(const char**)d = "/tmp"; return true; } if (c == 15) { struct V { const char *k, *v; }; V* v = (V*)d; v->v = nullptr; if (!strcmp(v->k, "mgba_skip_bios")) v->v = "ON"; if (!strcmp(v->k, "genesis_plus_gx_overscan")) v->v = "disabled"; if (!strcmp(v->k, "mgba_use_bios")) v->v = "OFF"; if (!strcmp(v->k,"genesis_plus_gx_audio_filter")) v->v="disabled"; return v->v; } if (c == 17) { *(bool*)d = false; return true; } return false; }
static void video(const void* d, unsigned w, unsigned h, size_t p) { if (!d) return; fw = w; fh = h; rgb.resize(w * h); for (unsigned y = 0; y < h; y++) for (unsigned x = 0; x < w; x++) { const u8* r = (const u8*)d + y * p; if (pf == 1) rgb[y * w + x] = ((u32*)r)[x]; else { u16 v = ((u16*)r)[x]; int R = v >> 11, G = v >> 5 & 63, B = v & 31; rgb[y * w + x] = (R << 3 | R >> 2) << 16 | (G << 2 | G >> 4) << 8 | (B << 3 | B >> 2); } } }
static void as1(s16 l, s16 r) { au.push_back(l); au.push_back(r); } static size_t asb(const s16* d, size_t n) { au.insert(au.end(), d, d + n * 2); return n; } static void ip() {}
static s16 is(unsigned port, unsigned, unsigned, unsigned id) { if (port) return 0; static const int M[] = {K_B, K_Y, K_SELECT, K_START, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_A, K_X, K_L, K_R}; static bool md = getenv("MDPAD"); int k = id < 12 ? M[id] : -1; if (md) k = id == 1 ? K_A : id == 0 ? K_B : id == 8 ? K_C : id == 3 ? K_START : id >= 4 && id < 8 ? M[id] : -1; return k >= 0 && (keys >> k & 1); }
int main(int c, char** v) {
  std::ifstream f(v[2], std::ios::binary); std::vector<u8> rom((std::istreambuf_iterator<char>(f)), {}); int n = atoi(v[3]), ev = c > 5 ? atoi(v[5]) : n; std::string o = v[4]; std::unique_ptr<Core> core; void* h = nullptr; void (*run)() = nullptr;
  if (!strcmp(v[1], "gba")) core.reset(new Gba);
#ifdef HAVE_MD
  if (!strcmp(v[1], "md")) core.reset(new MegaDrive);
#endif
  if (core) { std::string e; core->setOptions({1, 0}); if (!core->load(rom, e)) { puts(e.c_str()); return 1; } core->setSampleRate(48000); } else {
    h = dlopen(v[1], RTLD_NOW); if (!h) { puts(dlerror()); return 1; }
#define S(n) dlsym(h, "retro_" n)
    ((void (*)(void*))S("set_environment"))((void*)env); ((void (*)(void*))S("set_video_refresh"))((void*)video); ((void (*)(void*))S("set_audio_sample"))((void*)as1); ((void (*)(void*))S("set_audio_sample_batch"))((void*)asb); ((void (*)(void*))S("set_input_poll"))((void*)ip); ((void (*)(void*))S("set_input_state"))((void*)is); ((void (*)())S("init"))();
    struct GI { const char* p; const void* d; size_t n; const char* m; } gi{v[2], rom.data(), rom.size(), nullptr}; if (!((bool (*)(GI*))S("load_game"))(&gi)) { puts("reference refused"); return 1; } struct AV { unsigned g[4]; float a; double fps, sr; } av; ((void (*)(AV*))S("get_system_av_info"))(&av); fprintf(stderr, "ref fps %.3f rate %.0f\n", av.fps, av.sr); run = (void (*)())S("run"); }
  for (int i = 1; i <= n; i++) { keys = pad(i); if (core) { core->setKeys(keys); core->runFrame(); au.insert(au.end(), core->audio.begin(), core->audio.end()); core->audio.clear(); } else run(); if (i % ev == 0) { char b[300]; snprintf(b, 300, "%s_%05d.ppm", o.c_str(), i); if (core) { int w, q; const u32* p = core->picture(w, q); ppm(b, p, w, q); } else ppm(b, rgb.data(), fw, fh); } }
  FILE* a = fopen((o + ".pcm").c_str(), "wb"); fwrite(au.data(), 2, au.size(), a); fclose(a);
}
