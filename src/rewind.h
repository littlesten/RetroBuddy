// Rewind history. Keeps the newest state whole and, for older ones, only what changed.
#pragma once
#include <cstring>
#include <deque>
#include "util.h"
class Rewind {
public:
  void reset(size_t stateBytes, size_t maxSteps) { n = (stateBytes + 3) / 4; max = maxSteps; q.clear(); cur.clear(); bytes = 0; }
  size_t steps() const { return q.size(); } size_t memory() const { return bytes; }
  void push(const u8* s, size_t len) {
    if (!max) return; std::vector<u32> now(n, 0); memcpy(now.data(), s, len);
    if (!cur.empty()) {
      std::vector<u32> d; size_t i = 0;
      while (i < n) { size_t z = i; while (z < n && now[z] == cur[z]) z++; if (z == n) break; size_t e = z; while (e < n && now[e] != cur[e]) e++; d.push_back((u32)(z - i)); d.push_back((u32)(e - z)); for (size_t k = z; k < e; k++) d.push_back(now[k] ^ cur[k]); i = e; }
      d.shrink_to_fit(); bytes += d.size() * 4; q.push_back(std::move(d));
      while (q.size() > max || bytes > (256u << 20)) { bytes -= q.front().size() * 4; q.pop_front(); }
    }
    cur.swap(now);
  }
  bool pop(u8* s, size_t len) {               // steps back once and returns that state
    if (q.empty()) return false; auto& d = q.back(); size_t i = 0;
    for (size_t p = 0; p < d.size();) { i += d[p]; u32 c = d[p + 1]; p += 2; while (c--) cur[i++] ^= d[p++]; }
    bytes -= d.size() * 4; q.pop_back(); memcpy(s, cur.data(), len); return true;
  }
private:
  size_t n = 0, max = 0, bytes = 0; std::vector<u32> cur; std::deque<std::vector<u32>> q;
};
