// coretest ROM [mooneye|serial|shot out.ppm] [frames]
#include "../src/gb.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
int main(int c, char** v) {
  std::ifstream f(v[1], std::ios::binary); std::vector<u8> d((std::istreambuf_iterator<char>(f)), {});
  static GB g; for (int i = 0; i < 12; i++) { int k = 255 - (i & 3) * 85; g.dmgPal[i] = 0xFF000000 | k << 16 | k << 8 | k; }
  g.colourCorrect = false; std::string e; if (!g.load(d, e)) { puts(e.c_str()); return 2; }
  int n = c > 3 ? atoi(v[c - 1]) : 3000; std::string m = v[2];
  for (int i = 0; i < n; i++) {
    g.runFrame(); g.audio.clear();
    if (m == "mooneye" && g.hitLdBB) { bool ok = g.s.b == 3 && g.s.c == 5 && g.s.d == 8 && g.s.e == 13 && g.s.h == 21 && g.s.l == 34; puts(ok ? "PASS" : "FAIL"); return !ok; }
    if (m == "serial") {
      std::string t = g.serial; if (g.ramSize && g.s.cram[1] == 0xDE && g.s.cram[2] == 0xB0 && g.s.cram[3] == 0x61 && g.s.cram[0] != 0x80) t += (const char*)&g.s.cram[4];
      if (t.find("Passed") != t.npos) { puts("PASS"); return 0; } if (t.find("ailed") != t.npos) { for (char& q : t) if (q == '\n') q = ' '; printf("FAIL %s\n", t.c_str()); return 1; } }
  }
  if (m == "shot") { FILE* o = fopen(v[3], "wb"); fprintf(o, "P6 160 144 255\n"); for (u32 p : g.front) { u8 q[3] = {u8(p >> 16), u8(p >> 8), u8(p)}; fwrite(q, 1, 3, o); } fclose(o); return 0; }
  puts("TIMEOUT"); return 1;
}
