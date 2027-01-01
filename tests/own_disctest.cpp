// disctest A B... : the same disc in different kinds of file must give the same tracks and sectors
#include "disc.h"
#include <cstring>
int main(int c, char** v) {
  int bad = 0; Disc a; std::string e; if (!a.open(upath(v[1]), e)) { puts(e.c_str()); return 1; } printf("%s: %zu tracks, %d sectors, region %c\n", v[1], a.list().size(), a.end(), a.region() ? a.region() : '-');
  for (int i = 2; i < c; i++) { Disc b; if (!b.open(upath(v[i]), e)) { printf("FAIL %s: %s\n", v[i], e.c_str()); bad++; continue; } bool t = a.list().size() == b.list().size() && a.end() == b.end(); if (t) for (size_t k = 0; k < a.list().size(); k++) t &= a.list()[k].start == b.list()[k].start && !a.list()[k].type == !b.list()[k].type; int d = 0, first = -999; for (int l = -150; l < a.end(); l++) { u8 x[2352], y[2352]; bool p = a.read(l, x), q = b.read(l, y); if (p != q || memcmp(x, y, 2352)) { if (!d) first = l; d++; } } printf("%s %s: %zu tracks, %d sectors, %d differ (first %d)\n", t && !d ? "ok  " : "FAIL", v[i], b.list().size(), b.end(), d, first); bad += !t || d; } return bad; }
