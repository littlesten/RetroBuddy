// The built-in browser: starts the part that reads web pages, shows what it draws, and passes on the pointer and keys.
#pragma once
#include "util.h"
#include <atomic>
#include <deque>
#include <mutex>
#include <thread>
extern const char* ENGINE_VER;
#ifdef _WIN32
const bool WEB_BARS = false;
#else
const bool WEB_BARS = true;      // the page's window shows our bars as well, as Gaming Mode only shows one window at a time
#endif
class BrowserKit {      // fetches the browser part, once
public:
  enum { IDLE, GETTING, CHECKING, UNPACKING, READY, BAD }; std::atomic<int> state{IDLE}; std::atomic<bool> stop{false}; std::atomic<u64> done{0}; std::string err; ~BrowserKit() { end(); }
  static bool have(const fs::path& dir); static u64 bytes(); void get(const fs::path& dir); void end() { stop = true; if (th.joinable()) th.join(); stop = false; } bool busy() const { int s = state; return s == GETTING || s == CHECKING || s == UNPACKING; } float progress() const;
private: std::thread th; fs::path file;
};
class Browser {
public:
  ~Browser() { end(); } bool start(const fs::path& dir, const fs::path& profile, const fs::path& downloads, const std::string& home, const fs::path& log, bool soft, bool real); void end(); bool on() const { return up; } bool talking() const { return linked; } double age() const; bool lost();      // lost: it has stopped by itself
  void send(const std::vector<std::string>& a); bool take(std::vector<std::string>& msg); std::string trouble(const fs::path& log) const;
  std::mutex pm; std::vector<u32> pic; int pw = 0, ph = 0, x0 = 0, y0 = 0, x1 = 0, y1 = 0;      // the page, and which part has changed since it was last shown
private:
  void run(); bool up = false; std::atomic<bool> linked{false}, stop{false}, gone{false}; std::thread th; std::mutex m, sm; std::deque<std::vector<std::string>> in; long long ls = -1, cs = -1; std::string token; void* proc = nullptr; long pid = 0; double began = 0;
};
