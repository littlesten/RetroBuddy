// Looks online for a newer version and fetches it, in the background
#pragma once
#include "util.h"
#include <atomic>
#include <thread>
enum UpState { U_IDLE, U_CHECKING, U_NONE, U_FOUND, U_GETTING, U_READY, U_BAD };
struct Updater {
  std::atomic<int> state{U_IDLE}; std::atomic<bool> stop{false}; std::thread th; fs::path dir, file; std::string ver, note, url, sha, err; u64 size = 0;      // the words belong to the thread while it's busy
  void check(const fs::path& d); void get(); void end(); bool busy() const; float progress() const; ~Updater() { end(); }
};
std::string sha256(const fs::path& p); int cmpVer(const std::string& a, const std::string& b);
