// A plain text log for each game, in logs/<console>/<game>/logs.txt beside the roms folder.
#pragma once
#include "detect.h"
#include <chrono>
#include <fstream>
#include <mutex>
class GameLog {
public:
  void open(const fs::path& file); void close(); bool on() const { return isOn; }
  void line(const std::string& text);                    // from the app: always kept
  void core(const std::string& text);                    // from a console core: kept up to a limit, from any thread
private:
  void put(const std::string& t); void flushSame(); std::ofstream f; std::mutex m; bool isOn = false; std::string last; int same = 0, coreLines = 0; size_t used = 0; std::chrono::steady_clock::time_point t0;
};
extern GameLog gameLog;
