// ps1side <own | core folder> <game> <frames> <out.ppm> [sharp]: runs a disc or .exe and reports speed, state size and whether states replay the same. PCM=file keeps the sound
#include "../src/core.h"
#include "../src/detect.h"
#include <chrono>
#include <cstring>
#include <SDL.h>
int main(int c, char** v) {
  SDL_Init(SDL_INIT_VIDEO); std::string err; OutsidePaths wh{v[1], "../tmp/sys", "../tmp/sys", "../tmp"}; auto g = wh.cores == "own" ? makePs1(wh) : makeOutside(C_PS1, wh, err); if (!g) { puts(err.c_str()); return 1; } CoreOptions o; if (c > 5) o.sharp = atoi(v[5]); g->setOptions(o);  bool ok = g->loadFile(v[2], err); if (!ok) { puts(err.c_str()); return 1; }
  int n = atoi(v[3]); size_t snd = 0, loud = 0; std::vector<s16> all; g->setSampleRate(44100); auto t = std::chrono::steady_clock::now(); for (int i = 0; i < n; i++) { g->runFrame(); snd += g->audio.size() / 2; for (auto x : g->audio) loud += abs(x) > 300; if (getenv("PCM")) all.insert(all.end(), g->audio.begin(), g->audio.end()); g->audio.clear(); } double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
  int w, h; const u32* p = g->picture(w, h); FILE* f = fopen(v[4], "wb"); fprintf(f, "P6 %d %d 255\n", w, h); for (int i = 0; i < w * h; i++) { fputc(p[i] >> 16, f); fputc(p[i] >> 8, f); fputc(p[i], f); } fclose(f);
  if (auto q = getenv("PCM")) { FILE* o = fopen(q, "wb"); fwrite(all.data(), 2, all.size(), o); fclose(o); }
  std::vector<u8> a(g->stateSize()), b(g->stateSize()); t = std::chrono::steady_clock::now(); g->saveState(a.data()); double st = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count(); auto hash = [&] { int w, h; auto q = g->picture(w, h); u64 z = 1469598103934665603ull; for (int i = 0; i < w * h; i++) z = (z ^ q[i]) * 1099511628211ull; return z; };
  for (int i = 0; i < 60; i++) g->runFrame(); u64 h1 = hash(); g->loadState(a.data()); for (int i = 0; i < 60; i++) g->runFrame(); bool same = h1 == hash();
  printf("%dx%d %.2f fps(console) aspect %.3f | %.1fx speed | audio %.0f Hz loud %zu | state %.1f of %.1f MB in %.1f ms | replay %s | card %zu | discs %d\n", w, h, g->fps(), g->aspect(), n / s / g->fps(), snd / (n / g->fps()), loud, g->stateUsed(a.data()) / 1e6, g->stateSize() / 1e6, st, same ? "same" : "DIFFERENT", g->saveData().size(), g->discs());
}
