// coretests ROM... : for every core, checks save states, rewind-style replays, damaged states and speed
#include "../src/core.h"
#include "../src/detect.h"
#include <chrono>
#include <cstring>
int main(int c, char** v) {
  int bad = 0; for (int f = 1; f < c; f++) {
    std::vector<u8> d; std::string e; Console con = detectFile(upath(v[f])).console; if (!loadGame(upath(v[f]), d, e)) return 1; auto g = con == C_GBA ? makeGba() : con == C_MD ? makeMegaDrive() : makeGameBoy(); if (!g->load(d, e)) { puts(e.c_str()); return 1; }
    auto run = [&](Core& q, int a, int b) { for (int i = a; i < b; i++) { q.setKeys(i / 13 % 5 == 1 ? 1 << (i / 13 % 14) : 0); q.runFrame(); q.audio.clear(); } }; auto h = [&](Core& q) { int w, z; const u32* p = q.picture(w, z); u32 k = 2166136261u; for (int i = 0; i < w * z; i++) k = (k ^ p[i]) * 16777619u; return k; };
    size_t n = g->stateSize(); std::vector<u8> A(n), B(n), C(n); run(*g, 0, 400); g->saveState(A.data()); run(*g, 400, 640); g->saveState(B.data()); u32 h1 = h(*g); g->loadState(A.data()); run(*g, 400, 640); g->saveState(C.data()); bool same = B == C && h1 == h(*g); if (B != C) { size_t i = 0; while (B[i] == C[i]) i++; printf("   first difference at %zu of %zu\n", i, n); }
    auto g2 = con == C_GBA ? makeGba() : con == C_MD ? makeMegaDrive() : makeGameBoy(); g2->load(d, e); g2->loadState(A.data()); run(*g2, 400, 640); bool fresh = h1 == h(*g2);
    auto t = std::chrono::steady_clock::now(); run(*g, 640, 940); double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(); srand(1); for (int k = 0; k < 40; k++) { C = B; for (int i = 0; i < 300; i++) C[rand() % (k & 1 ? 2000 : n)] = rand(); g->loadState(C.data()); run(*g, 0, 3); }
    printf("%-4s %-34s replay %s, fresh start %s, %zu KB, %.0fx speed\n", CONSOLES[con].shortName, pstr(upath(v[f]).filename()).substr(0, 34).c_str(), same ? "ok" : "DIFFERS", fresh ? "ok" : "DIFFERS", n / 1024, 300 / g->fps() / s); bad += !same || !fresh; } return bad;
}
