#include "gamelog.h"
#include <ctime>
#include <cstdlib>
GameLog gameLog;
static const size_t KEEP = 512 << 10, MOST = 1 << 20; static const int CORE_LINES = 1500;
static const char* ENDED = "Game closed";
void GameLog::open(const fs::path& file) {
  close(); std::lock_guard<std::mutex> g(m); std::error_code e; fs::create_directories(file.parent_path(), e); std::vector<u8> old; bool have = readFile(file, old, 16 << 20) && !old.empty(), cut = false;
  if (have) { size_t n = std::min<size_t>(old.size(), 200); cut = std::string(old.end() - (long)n, old.end()).find(ENDED) == std::string::npos; }
  if (old.size() > KEEP) { size_t a = old.size() - KEEP / 2; while (a < old.size() && old[a] != '\n') a++; std::string h = "(Older entries were removed to keep this file small.)\n"; h.append(old.begin() + (long)std::min(a + 1, old.size()), old.end()); writeFile(file, h.data(), h.size()); }
  f.open(file, std::ios::binary | std::ios::app); if (!f) { f.clear(); return; } isOn = true; last.clear(); same = coreLines = 0; used = 0; t0 = std::chrono::steady_clock::now();
  char d[64]; time_t t = time(nullptr); strftime(d, sizeof d, "%Y-%m-%d %H:%M:%S", localtime(&t)); if (cut) f << "(The last session ended without closing properly: a crash, a freeze, or the device was switched off.)\n"; f << (have ? "\n" : "") << "==== " << d << " ====\n"; f.flush();
}
// The home folder's name is often the person's own, and logs get sent to others
static std::string noHome(std::string t) {
  for (const char* n : {"HOME", "USERPROFILE"}) { const char* h = getenv(n); if (!h) continue; std::string a = h; if (a.size() < 4) continue; std::string b = a; for (char& c : b) if (c == '\\') c = '/'; for (auto& q : {a, b}) for (size_t k = 0; (k = t.find(q, k)) != t.npos; k++) t.replace(k, q.size(), "~"); } return t;
}
void GameLog::put(const std::string& raw) {
  std::string t = noHome(raw);
  if (used > MOST) return; double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count(); std::string o = fmt("[%8.2f] ", s); for (char c : t) { if (c == '\r') continue; o += c; if (c == '\n') o += "           "; } o += '\n'; used += o.size(); f << o; f.flush();
}
void GameLog::flushSame() { if (same) { put(fmt("(the line above repeated %d more time%s)", same, same == 1 ? "" : "s")); same = 0; } }
void GameLog::line(const std::string& t) { std::lock_guard<std::mutex> g(m); if (!isOn) return; flushSame(); last.clear(); put(t); }
void GameLog::core(const std::string& x) {
  std::lock_guard<std::mutex> g(m); if (!isOn) return; std::string t = x.substr(0, 400); while (!t.empty() && (t.back() == '\n' || t.back() == '\r' || t.back() == ' ')) t.pop_back(); if (t.empty()) return; for (char& c : t) if ((u8)c < 32 && c != '\t') c = ' ';
  if (t == last) { same++; return; } if (coreLines >= CORE_LINES) return; flushSame(); last = t; put("core: " + t); if (++coreLines == CORE_LINES) put("(No more messages from the core will be written this time.)");
}
void GameLog::close() { std::lock_guard<std::mutex> g(m); if (!isOn) return; flushSame(); used = 0; put(ENDED); f.close(); f.clear(); isOn = false; }
