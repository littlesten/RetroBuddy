// gtelog LOG : replays the coprocessor results recorded from a real console (ps1-tests, gte-fuzz)
#include "../src/core.h"
#include "../src/disc.h"
#include <cstring>
#include <functional>
#include <fstream>
#define private public
#include "../src/ps1.h"
#undef private
#include <fstream>
int main(int, char** v) {
  std::ifstream f(v[1]); std::string l; Ps1 p; u32 in[64] = {}, want[64] = {}; int cmd = 0, sf = 0, lm = 0, tx = 0, vx = 0, mx = 0, n = 0, bad = 0; std::map<int, int> by; bool have = false;
  auto end = [&] { if (!have) return; have = false; n++; for (int i = 0; i < 64; i++) if (i < 32) p.gteW(i, in[i]); else p.gteCtl(i - 32, in[i]); if (cmd != 64) p.gteOp(0x4A000000 | sf << 19 | mx << 17 | vx << 15 | tx << 13 | lm << 10 | cmd); bool ok = true; for (int i = 0; i < 64; i++) { u32 g = i < 32 ? p.gteR(i) : p.gteCtlR(i - 32); if (g != want[i]) { if (bad < 6 && ok) printf("cmd %02x r%d: %08x, console %08x\n", cmd, i, g, want[i]); ok = false; } } if (!ok) { bad++; by[cmd]++; } };
  while (std::getline(f, l)) { int r; u32 x; if (sscanf(l.c_str(), "> r[%d] = %x", &r, &x) == 2) { if (r == 0) end(); in[r & 63] = x; } else if (sscanf(l.c_str(), "< r[%d] = %x", &r, &x) == 2) { want[r & 63] = x; have = true; } else if (!l.compare(0, 4, "----")) { end(); sscanf(l.c_str(), "-------------- GTE 0x%x", &cmd); } else if (l.find("(sf=") != l.npos) sscanf(l.c_str() + l.find("(sf="), "(sf=%d, lm=%d, tx=%d, vx=%d, mx=%d)", &sf, &lm, &tx, &vx, &mx); }
  end(); printf("%d of %d match the console\n", n - bad, n); for (auto& q : by) printf("  %02x: %d wrong\n", q.first, q.second); return bad != 0;
}
