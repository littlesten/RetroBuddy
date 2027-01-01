// ps1fuzz <seed> <rounds> <good disc or program>... : damaged states, discs and programs must never crash (build with sanitizers)
#include "../src/ps1.h"
#include <random>
#include <chrono>
#include <csignal>
#include <unistd.h>
static double now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
int main(int c, char** v) {
  setvbuf(stdout, nullptr, _IOLBF, 0); signal(SIGALRM, [](int) { write(1, "FAIL: stuck\n", 12); abort(); });
  std::mt19937 r(atoi(v[1])); int n = atoi(v[2]); std::string tmp = "../tmp/fuzz" + std::string(v[1]); fs::create_directories(tmp); std::string e; long opened = 0, ran = 0;
  for (int a = 3; a < c; a++) {
    { printf("%s\n", v[a]); Ps1 p; if (!p.loadFile(v[a], e)) { printf("can't open %s\n", v[a]); return 1; } for (int i = 0; i < 200; i++) p.runFrame(); std::vector<u8> s(p.stateSize()), j; p.saveState(s.data()); size_t head = s.size() - 0x200000 - 0x100000 - 0x80000;
      for (int k = 0; k < n; k++) { j = s; int m = r() % 4, w = m == 0 ? 1 + r() % 8 : m == 1 ? 200 : 2000; for (int i = 0; i < w; i++) { size_t at = 4 + r() % (m == 3 ? s.size() - 4 : head - 4); j[at] = r() % 3 ? (u8)r() : r() % 2 ? 0xFF : 0x7F; } if (m == 2) { size_t at = 4 + r() % (head - 300); memset(&j[at], r() % 2 ? 0xFF : 0x80, 200); } writeFile(tmp + "/last.state", j.data(), j.size()); double t0 = now(); alarm(20); p.loadState(j.data()); for (int i = 0; i < 2; i++) { p.setKeys(r()); p.runFrame(); p.audio.clear(); } ran++; alarm(0); if (now() - t0 > 1) printf("slow state %d: %.1fs\n", k, now() - t0); }
      p.loadState(s.data()); for (int i = 0; i < 5; i++) p.runFrame(); std::vector<u8> x(s.size()), y(s.size()); p.saveState(x.data()); p.loadState(s.data()); for (int i = 0; i < 5; i++) p.runFrame(); p.saveState(y.data()); if (x != y) { puts("FAIL: replay differs after bad states"); return 1; } }
    fs::path f = upath(v[a]); std::vector<u8> d; std::string x = lower(f.extension().string()), nm = tmp + "/f" + x; bool cue = x == ".cue"; if (cue) { for (auto& l : readLines(f)) if (l.find("FILE") != l.npos) { auto q = l.find('"'), z = l.rfind('"'); fs::copy_file(f.parent_path() / l.substr(q + 1, z - q - 1), fs::path(tmp) / l.substr(q + 1, z - q - 1), fs::copy_options::overwrite_existing); } } readFile(f, d, 400u << 20);
    for (int k = 0; k < n; k++) { auto j = d; int m = r() % 3; if (m == 0) j.resize(r() % (j.size() + 1)); else for (int i = 0, w = 1 + r() % 20; i < w; i++) { size_t top = r() % 2 ? std::min<size_t>(j.size(), 0x5000) : j.size(); j[r() % top] = cue && r() % 2 ? "0123456789:\"\n "[r() % 14] : (u8)r(); } writeFile(nm, j.data(), j.size()); double t0 = now(); alarm(40); Ps1 p; if (p.loadFile(nm, e)) { opened++; for (int i = 0; i < 60; i++) p.runFrame(); std::string e2; Disc z; if (z.open(upath(nm), e2)) { u8 b[2352]; for (int i = 0; i < 200; i++) z.read((int)(r() % 460000) - 200, b); } } alarm(0); if (now() - t0 > 6) printf("slow file %d: %.1fs\n", k, now() - t0); }
  } printf("ok: %ld damaged states run, %ld damaged files still opened\n", ran, opened); fs::remove_all(tmp); return 0; }
