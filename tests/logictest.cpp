// logictest ROM : save states, rewind, cheats, codes, damaged-state safety, speed
#include "../src/gb.h"
#include "../src/cheats.h"
#include "../src/rewind.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cstdlib>
static int bad = 0; static void ck(bool ok, const char* n) { printf("%s %s\n", ok ? "ok  " : "FAIL", n); bad += !ok; }
static u32 hsh(const GB& g) { u32 h = 2166136261u; for (u32 p : g.front) h = (h ^ p) * 16777619u; return h; }
static u8 pad(int i) { static const u8 k[] = {0, 128, 0, 16, 1, 4, 16, 8, 2, 0, 32}; return k[(i / 23) % 11]; }
int main(int, char** v) {
  std::vector<u8> d; std::string e; readFile(v[1], d); auto g = std::make_unique<GB>(); for (auto& p : g->dmgPal) p = 0xFFFFFFFF; if (!g->load(d, e)) return puts(e.c_str()), 2;
  auto run = [&](int a, int b) { for (int i = a; i < b; i++) { g->setKeys(pad(i)); g->runFrame(); g->audio.clear(); } };
  size_t n = g->stateSize(); run(0, 400); std::vector<u8> A(n), B(n), C(n); g->saveState(A.data()); run(400, 700); g->saveState(B.data()); u32 h = hsh(*g); g->loadState(A.data()); run(400, 700); g->saveState(C.data()); ck(B == C && h == hsh(*g), "loading a state and replaying gives an identical result");
  Rewind r; r.reset(n, 100); std::vector<std::vector<u8>> hist; for (int i = 0; i < 250; i++) { run(700 + i, 701 + i); std::vector<u8> s(n); g->saveState(s.data()); r.push(s.data(), n); hist.push_back(s); } printf("     rewind memory per minute: %.1f MB\n", r.memory() / 100. * 1800 / 1048576); bool same = r.steps() == 100; for (int i = 248; i >= 149; i--) { same &= r.pop(C.data(), n) && C == hist[i]; } same &= !r.pop(C.data(), n); ck(same, "rewind returns every earlier moment exactly");
  CheatEngine c; c.attach(g.get()); g->s.wram[0x123] = 57; c.filter(CMP_EQ, 57); g->s.wram[0x123] = 56; c.filter(CMP_DOWN, 0); g->s.wram[0x123] = 60; c.filter(CMP_UP, 0); c.filter(CMP_SAME, 0); bool f = false; for (u32 a : c.hits) f |= a == 0x123; ck(f && c.hits.size() < 20, "cheat search finds the right place"); 
  Cheat q; q.addr = 0x123; q.value = 99; c.list.push_back(q); c.apply(); ck(g->s.wram[0x123] == 99, "value is held");
  q.type = V_BCD; q.addr = 0x200; q.value = 123456; c.list.push_back(q); c.apply(); ck(g->s.wram[0x200] == 0x12 && g->s.wram[0x202] == 0x56 && c.get(0x200, V_BCD) == 123456, "money-style numbers");
  q.type = V_WORDBE; q.addr = 0x210; q.value = 0x1234; c.list.push_back(q); c.apply(); ck(g->s.wram[0x210] == 0x12, "high byte first numbers");
  ck(c.addCode("010F55C1", "x", e), "GameShark code accepted"); c.apply(); ck(g->s.wram[0x155] == 0x0F, "GameShark code writes the right place");
  // build a Game Genie code by reversing the format, then check it decodes
  int ad = 0x3A17, val = 0x42, cmp = d[0x3A17]; int x = cmp ^ 0xBA, gi = ((x << 2) | (x >> 6)) & 255; std::string gg = fmt("%02X%X-%X%X%X-%X0%X", val, ad >> 8 & 15, ad >> 4 & 15, ad & 15, (ad >> 12) ^ 15, gi >> 4, gi & 15); ck(c.addCode(gg, "g", e) && g->peek(ad) == val, "Game Genie code changes the cartridge"); c.list.back().on = false; c.syncPatches(); ck(g->peek(ad) == cmp, "and turns off again");
  ck(!c.addCode("12", "", e) && !c.addCode("0105FF00", "", e), "bad codes are refused");
  c.save("/tmp/ch.txt"); CheatEngine c2; c2.attach(g.get()); c2.load("/tmp/ch.txt"); ck(c2.list.size() == c.list.size() && c2.list[1].value == 123456 && !c2.list.back().on && c2.list.back().name == "g", "cheats survive saving");
  srand(1); for (int k = 0; k < 150; k++) { C = B; for (int i = 0; i < 400; i++) C[rand() % (k & 1 ? 700 : n)] = rand(); g->loadState(C.data()); run(0, 6); } ck(true, "damaged states don't crash");
  g->loadState(B.data()); auto t = std::chrono::steady_clock::now(); run(0, 1200); double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(); printf("     speed here: %.0fx real time\n", 1200 / 59.73 / s); return bad;
}
