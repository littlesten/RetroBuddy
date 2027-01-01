// ps1cd <own | core folder> <snd.cue> <out.pcm> [quick]: music track, XA sound and reading speed, from tests/ps1/cdsnd.c
#include "../src/core.h"
#include "../src/detect.h"
#include <cmath>
int main(int c, char** v) {
  std::string e, d = "../tmp"; OutsidePaths w{v[1], d + "/sys", d + "/sys", d}; auto g = w.cores == "own" ? makePs1(w) : makeOutside(C_PS1, w, e); CoreOptions o; o.quick = c > 4; if (getenv("BIOS")) o.bios = 1; if (getenv("REG")) o.region = atoi(getenv("REG")); g->setOptions(o); if (!g->loadFile(v[2], e)) { puts(e.c_str()); return 1; } g->setSampleRate(44100); u32* m = (u32*)(g->memory()[0].p + 0x100000); std::vector<s16> a; u32 st = 0; int f = 0; for (; f < 4000 && m[0] != 4; f++) { g->runFrame(); a.insert(a.end(), g->audio.begin(), g->audio.end()); g->audio.clear(); if (m[0] != st) printf("frame %d stage %u sample %zu\n", f, st = m[0], a.size() / 2); }
  printf("frame %d: stage %u, sum %08X, %u lines, %u errors\n", f, m[0], m[1], m[2], m[3]); FILE* q = fopen(v[3], "wb"); fwrite(a.data(), 2, a.size(), q); fclose(q); }
