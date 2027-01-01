// Adds games in the background: unpacks .zip, .7z and .rar files, works out the console and puts each game in its folder.
#pragma once
#include "detect.h"
#include <atomic>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <thread>
struct GameSet { std::vector<fs::path> files; Console con; u64 bytes = 0; };      // one game: its main file first, then what belongs with it
bool isArchive(const fs::path& p);                    // .zip, .7z, .rar, and the first part of a split one
bool laterPart(const fs::path& p);                    // the second part onwards of a split one
std::vector<fs::path> archiveParts(const fs::path& first);
bool needsUnpacking(const fs::path& p);               // an archive that can't be played as it is
bool insideOf(const fs::path& p, const fs::path& dir); bool sameFile(const fs::path& a, const fs::path& b);
// Finds the games in a folder. arcs, if given, gets the files that need unpacking first; odd gets what looked like a game but isn't one we know.
void gatherGames(const fs::path& from, const std::vector<fs::path>& skip, const fs::path& bios, std::vector<GameSet>& sets, std::vector<std::string>& odd, std::vector<fs::path>* arcs);
bool looseSet(const fs::path& p, GameSet& s);         // the same for a single file, without looking at which console it's for
struct Arrival { std::vector<fs::path> files; bool arc = false; std::string tag; };      // something to add: an archive with all its parts, or a loose game
struct Outcome { std::string name, first, why, tag; int ok = 0, bios = 0, dup = 0, con = 0; bool bad = false, stopped = false; };
class Intake {
public:
  ~Intake() { finish(); } void start(std::vector<Arrival> v, const fs::path& base, bool removeAfter); void finish() { stop = true; if (th.joinable()) th.join(); on = false; }
  bool take(Outcome& o) { std::lock_guard<std::mutex> l(m); if (out.empty()) return false; o = std::move(out.front()); out.pop_front(); return true; } std::string now() { std::lock_guard<std::mutex> l(m); return current; }
  std::atomic<bool> on{false}, over{false}, stop{false}, hold{false}; std::atomic<int> at{0}; std::atomic<u64> done{0}, total{0}; int count = 0;      // hold: wait, for now
private:
  void work(); Outcome one(const Arrival& a); bool unpack(const std::vector<fs::path>& parts, const fs::path& to, std::string& why, int depth); bool place(const GameSet& s, bool move, Outcome& o); bool wait();
  std::vector<Arrival> todo; fs::path base; bool tidy = true; std::thread th; std::mutex m; std::deque<Outcome> out; std::string current;
};
