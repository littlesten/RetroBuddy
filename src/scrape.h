// The scraper: works out which game a file is, then finds its cover, details and description. No accounts or keys.
//   Which game, year, developer, genre: the libretro database. Covers: the libretro thumbnails. Descriptions: Wikipedia.
#pragma once
#include "detect.h"
#include "net.h"
#include <deque>
#include <mutex>
#include <set>
#include <memory>
#include <thread>
struct GameInfo { std::string official, year, dev, genre, wiki, desc; bool ours = false; int done = 0; bool gotDone() const { return (done & 7) == 7; } };      // done: 1 matched, 2 cover looked for, 4 description looked for, 8 there is no cover to be had, or the user took it away
struct ScrapeWant { std::string key, path, name; int con = 0; bool cover = false, force = false; fs::path coverTo; std::string chosen, typed; int have = 0; GameInfo was; };      // chosen: a name the user picked, or "-" for none of them
struct ScrapeGot { ScrapeWant want; GameInfo info; bool cover = false, desc = false; std::vector<std::string> choices; };
// ---- the matching rules, kept apart so they can be tested
std::vector<std::string> nameWords(const std::string& s);                 // "Legend of Zelda, The - Link's Awakening (USA)" -> legend of zelda links awakening
std::string shortTitle(const std::string& official);                      // "Legend of Zelda, The - Link's Awakening (USA)" -> "The Legend of Zelda: Link's Awakening"
struct GameList { struct Rec { std::string name; u32 crc; }; std::vector<Rec> recs; std::map<u32, int> byCrc; std::map<std::string, std::vector<int>> byTitle; std::map<u32, std::string> year, dev, genre; bool read(const fs::path& f); static void readField(const fs::path& f, const char* field, std::map<u32, std::string>& to); };
struct WikiPage { std::string title, text; };
bool readWiki(const std::string& json, std::vector<WikiPage>& out);
int pickWiki(const std::vector<WikiPage>& p, const std::string& title, int con);          // which page is about this game, or -1
std::string tidyText(const std::string& s, size_t max = 1300);
std::vector<std::string> closest(const std::vector<GameList*>& l, const std::string& name, std::string& sure);
class Scraper {
public:
  ~Scraper() { finish(); } void start(std::vector<ScrapeWant> w, const fs::path& cache); void finish() { stop = true; if (th.joinable()) th.join(); on = false; }
  bool take(ScrapeGot& g) { std::lock_guard<std::mutex> l(m); if (out.empty()) return false; g = std::move(out.front()); out.pop_front(); return true; }
  std::string now() { std::lock_guard<std::mutex> l(m); return current; } std::string problem() { std::lock_guard<std::mutex> l(m); return trouble; }
  std::vector<std::pair<int, fs::path>> logos; std::atomic<int> gotLogos{0};      // console logos to fetch before the games: which console, and where to put it
  std::atomic<bool> stop{false}, over{false}; std::atomic<int> at{0}; int total = 0; bool on = false;
private:
  void work(); void getLogos(); bool lists(int con, std::vector<GameList*>& out); bool cover(const ScrapeWant& w, const std::vector<GameList*>& l, const std::string& official, bool& sure); bool words(const ScrapeWant& w, GameInfo& i, bool& sure);
  NetReply get(const std::string& url, const fs::path& to); void say(std::string& where, const std::string& s) { std::lock_guard<std::mutex> l(m); where = s; }
  std::vector<ScrapeWant> todo; fs::path dir; std::thread th; std::mutex m; std::deque<ScrapeGot> out; std::string current, trouble; std::map<std::string, std::unique_ptr<GameList>> cache; std::set<std::string> failed; int coverFails = 0, coverFails2 = 0, wikiFails = 0; bool noCurl = false;
};
