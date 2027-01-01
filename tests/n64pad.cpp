// n64pad <core folder> <pad test .z64> <3D game>: buttons, sticks, sound, states, saves, closing and opening again
#include "../src/core.h"
#include "../src/detect.h"
#include <SDL.h>
#include <cstring>
int bad = 0; void ok(bool b, const char* n) { printf("%s %s\n", b ? "ok  " : "FAIL", n); bad += !b; }
int main(int, char** v) {
  setvbuf(stdout, nullptr, _IOLBF, 0); SDL_Init(SDL_INIT_VIDEO); std::string e; OutsidePaths w{v[1], "/tmp/ps1sys", "/tmp/ps1sys", "/tmp"}; std::vector<u8> rom; loadGame(upath(v[2]), rom, e);
  { std::vector<u8> t; loadGame(upath(v[3]), t, e); ok(n64Whole(rom) && n64Whole(t), "checksums match"); t.resize(300000); ok(!n64Whole(t), "a cut-off game is noticed"); }
  for (int round = 0; round < 3; round++) { auto g = makeOutside(C_N64, w, e); ok(g && g->load(rom, e), "loads"); if (bad) { puts(e.c_str()); return 1; } g->setSampleRate(48000); for (int i = 0; i < 60; i++) g->runFrame(); u32* m = (u32*)(g->memory()[0].p + 0x300000); ok(m[4] > 5, "running"); if (round) continue;
    g->audio.clear(); for (int i = 0; i < 60; i++) g->runFrame(); size_t n = g->audio.size() / 2, loud = 0; for (auto x : g->audio) loud += abs(x) > 2000; printf("     %zu samples a second, %zu loud\n", n, loud); ok(n > 46000 && n < 50000 && loud > n, "sound");
    static const struct { int k; u32 bit; const char* n; } T[] = {{K_A, 1u << 31, "A"}, {K_B, 1u << 30, "B"}, {K_Z, 1u << 29, "Z"}, {K_START, 1u << 28, "Start"}, {K_UP, 1u << 27, "D-pad up"}, {K_DOWN, 1u << 26, "D-pad down"}, {K_LEFT, 1u << 25, "D-pad left"}, {K_RIGHT, 1u << 24, "D-pad right"}, {K_L, 1u << 21, "L"}, {K_R, 1u << 20, "R"}, {K_Y, 1u << 19, "C up"}, {K_C, 1u << 18, "C down"}, {K_X, 1u << 17, "C left"}, {K_L2, 1u << 16, "C right"}};
    for (auto& t : T) { g->setKeys(1u << t.k); for (int i = 0; i < 6; i++) g->runFrame(); if (m[0] != t.bit) printf("     got %08X\n", m[0]); ok(m[0] == t.bit, t.n); } g->setKeys(0);
    auto stick = [&](int x, int y, int cx, int cy) { s16 s[4] = {(s16)x, (s16)y, (s16)cx, (s16)cy}; g->setSticks(s); for (int i = 0; i < 6; i++) g->runFrame(); return m[0]; }; u32 q = stick(32767, 0, 0, 0); printf("     right: %d,%d", (int)(signed char)(q >> 8), (int)(signed char)q); ok((signed char)(q >> 8) > 75, "stick right"); q = stick(0, -32767, 0, 0); ok((signed char)q > 75, "stick up"); q = stick(9000, 0, 0, 0); ok((signed char)(q >> 8) > 10 && (signed char)(q >> 8) < 35, "gentle stick"); ok(stick(0, 0, 0, 0) == 0, "stick centre");
    ok(stick(0, 0, 32767, 0) == 1u << 16, "right stick: C right"); ok(stick(0, 0, -32767, 0) == 1u << 17, "right stick: C left"); ok(stick(0, 0, 0, -32767) == 1u << 19, "right stick: C up"); ok(stick(0, 0, 0, 32767) == 1u << 18, "right stick: C down"); stick(0, 0, 0, 0);
    auto c = g->saveData(); ok(c.size() == 296960, "save size"); c[100] = 77; g->loadSave(c); ok(g->saveData() == c, "save loads back");
    std::vector<u8> a(g->stateSize()), b; g->saveState(a.data()); ok(g->stateUsed(a.data()) > 1000000, "state saved"); u32 was = m[4]; for (int i = 0; i < 100; i++) g->runFrame(); g->loadState(a.data()); u32 now = m[4]; ok(now <= was + 3 && now + 3 >= was, "state goes back to the same moment");
  }
  { std::vector<u8> r2; loadGame(upath(v[3]), r2, e); auto g = makeOutside(C_N64, w, e); CoreOptions o; g->setOptions(o); g->load(r2, e); for (int i = 0; i < 200; i++) g->runFrame(); std::vector<u8> a(g->stateSize()); g->saveState(a.data()); auto run = [&] { g->loadState(a.data()); std::vector<std::vector<u32>> h; for (int i = 0; i < 90; i++) { g->runFrame(); int w, z; auto p = g->picture(w, z); h.emplace_back(p, p + w * z); } return h; }; auto x = run(), y = run(); int same = 0; for (int i = 0; i < 90; i++) { size_t far = 0; for (size_t k = 0; k < x[i].size(); k++) far += abs((int)(x[i][k] >> 8 & 255) - (int)(y[i][k] >> 8 & 255)) > 24; same += far < x[i].size() / 200; } printf("     %d of 90 frames the same after loading twice, allowing for the game's random grain\n", same); ok(same > 80, "states replay the same");
  }
  { std::vector<u8> r2; loadGame(upath(v[3]), r2, e); auto g = makeOutside(C_N64, w, e); g->load(r2, e); std::vector<u8> s(g->stateSize()); g->saveState(s.data()); ok(g->stateUsed(s.data()) == 8, "nothing to save before the first frame"); r2.resize(5000); auto z = std::move(g); z.reset(); auto k = makeOutside(C_N64, w, e); ok(!k->load(r2, e), "a cut-off file is refused"); }
  printf(bad ? "%d failed\n" : "all passed\n", bad); return bad;
}
