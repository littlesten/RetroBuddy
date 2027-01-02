#pragma once
#include "ui.h"
#include "detect.h"
#include "cheats.h"
#include "rewind.h"
#include "gamelog.h"
#include "scrape.h"
#include "update.h"
#include "intake.h"
#include "browser.h"
#include <set>
#include <functional>
#include <memory>
#define APP_NAME "RetroBuddy"
#ifndef APP_VERSION
#define APP_VERSION "0.13.5"
#endif

// ---- per-console profile
enum Act { A_UP, A_DOWN, A_LEFT, A_RIGHT, A_A, A_B, A_START, A_SELECT, A_FAST, A_FASTLOCK, A_SLOW, A_REWIND, A_MENU, A_QSAVE, A_QLOAD, A_L, A_R, A_C, A_X, A_Y, A_Z, A_L2, A_R2, A_L3, A_R3, A_N };
bool actUsed(int con, int a); std::string actName(int con, int a);
extern const char *ACT_NAMES[A_N], *ACT_IDS[A_N];
struct Profile {
  int size = 0, smooth = 0, look = 0, fast = 6, slow = 1, volume = 8, rewind = 2, resume = 1, region = 0, sharp = 0, bios = 0, analog = 1, quick = 0, own = 0, hurry = 1, screens = 0;      // screens: how a DS game's two are laid out: 0 side by side, 1 stacked, 2 one at a time
 
  int pad[A_N], key[A_N]; Profile(int con = 1);
};
extern const double SPEEDS[]; extern const char* SPEED_NAMES[]; const int SPEED_N = 11, SPEED_1X = 3;
extern const int REWIND_SECS[5];

struct Game {      // one library entry
  std::string path, name, title; Console con = C_NONE; u32 crc = 0; bool fav = false; u64 last = 0; u32 played = 0; u64 size = 0; long long mtime = 0; bool present = false; std::string art;
};
struct SlotInfo { bool used = false; u64 when = 0; SDL_Texture* tex = nullptr; };
std::vector<fs::path> discSet(const fs::path& p);     // a game's discs, first one first
bool laterDisc(const fs::path& p, fs::path* first = nullptr);      // disc 2 and up of a game whose first disc is beside it
enum Screen { S_LIBRARY, S_GAME, S_PAUSE, S_STATES, S_CHEATS, S_SEARCH, S_PROFILES, S_PROFILE, S_BUTTONS, S_SETTINGS, S_FOLDER, S_FIND, S_SETUP, S_SETUP2, S_INFO, S_BROWSER, S_DOWNLOADS };
enum Tab { T_LIBRARY, T_FAVS, T_SETTINGS, T_N }; enum Pick { PICK_MAIN, PICK_EXTRA, PICK_INSTALL, PICK_ART };
const char* consoleFolder(Console c);      // name of a console's folder inside roms, or null

struct App {
  UI ui; fs::path data, base; Profile prof[C_COUNT]; std::vector<std::string> folders; std::string mainDir; bool sortRoms = true, deckNote = true, noteShown = false; void showThumb(SDL_Texture* t, int con, Rect r); int emptySel = 0, pickFor = PICK_MAIN; bool fullscreen = false; int sortBy = 1; fs::path exeDir;   // sortBy: 0 last played, 1 name, 2 most played
  std::vector<Game> games; std::vector<int> view; int tab = 0, shelf = -1; std::vector<int> shelves;   // shelf: -1 the consoles, 0 every game, otherwise one console
  std::map<u32, SDL_Texture*> thumbs;
  std::map<std::string, SDL_Texture*> arts; int artBudget = 0; std::string artFor; fs::path artDir; SDL_Texture* artTex(const std::string& file); void matchArt(const std::vector<fs::path>& pics); void setArt(const std::string& game, const fs::path& pic);
  // game info: covers, details and descriptions
  std::map<std::string, GameInfo> info; Scraper scraper; bool scrapeAll = false; int gotCovers = 0, gotWords = 0; std::vector<ScrapeGot> unsure; std::string infoPath;
  static std::string infoKey(const Game& g); int infoToDo() const; void loadInfo(); void saveInfo(); void askInfo(); void startInfo(bool all, bool again); void oneInfo(const std::string& path, const std::string& chosen = "", const std::string& typed = ""); ScrapeWant wantInfo(const Game& g); void stepInfo(); void drawInfo(); void nextUnsure(); void choose(const ScrapeGot& g); void typeName(const std::string& path); void openInfo(int idx); void infoScreen();
  struct Find { std::string text; int key = 0, row = 0; bool list = false; std::vector<int> hits; } fnd; void openFind(); void findScreen(); void runFind();
  // pictures on the front page
  std::map<int, std::string> logos; void findLogos(); void setLogo(int con, const fs::path& pic); std::vector<std::pair<int, fs::path>> logosToDo() const; void getLogo(int con); std::map<std::string, bool> plates; bool needsPlate(const std::string& f); void consoleIcon(int con, Rect r, u32 back); void fitImage(SDL_Texture* t, Rect r, int alignX = 1); int fresh = 0; void offerCovers();      // logos: pictures the user chose for consoles; fresh: games that have just turned up
  // running game
  std::unique_ptr<Core> gb; int texW = 0, texH = 0; Game* cur = nullptr; int curIdx = -1; CheatEngine cheats; Rewind rew; size_t rewCap = 0; int rewEvery = 2; void startRewind(); std::vector<u8> scratch; SDL_AudioDeviceID aud = 0; SDL_Texture *tex = nullptr, *big = nullptr; int bigK = 0;
  int speed = SPEED_1X; bool ownCore = false, viewUsed = false, fastLock = false, rewinding = false, held[A_N] = {}, suppress[A_N] = {}, prevAct[A_N] = {}; double emuAcc = 0, rewPop = 0, playAcc = 0, sinceSave = 0, sinceAuto = 0, rewAcc = 0; int frames = 0;
  // a DS game's two screens, and touching the lower one
  int gameScreens = -1; bool lowerUp = false; struct Stylus { float x = .5f, y = .5f, seen = 0, tap = 0, mx = 0, my = 0; bool drag = false; } pen;      // gameScreens: this game's own layout, or -1 to go by the settings; lowerUp: which is up when there's one at a time; seen: how long to keep showing the pointer
  int dsLayout() { return gameScreens >= 0 ? gameScreens : P().screens; } void dsScreens(Rect& top, Rect& bottom); bool touchPlay(const bool* now, const bool* hit, double dt); fs::path layoutPath() const;
  // the game's log
  struct Watch { double t = 0, dark = 0, darkT = 0; int darkN = 0; double spin = 0, still = 0, blank = 0, busy = 0, secs = 0, slowT = 0, want = 0; int frames = 0, slowN = 0, shots = 0, said = 0, stillSaid = 0, peak = 0, slowLines = 0; u32 was = 0; } wat; fs::path logPath(const Game& g) const; void startLog(const Game& g); void watchGame(double dt, int n, double ms, bool normal); void snapshot(const std::string& why); void logPlay(); void drawWait(int what); bool hurrying = false; std::string settingsLine(int con) const;
  // screens
  std::vector<Screen> st{S_LIBRARY}; std::map<int, int> sel; std::map<int, float> scr; bool saving = true; int editCon = C_GB, bindAct = -1; float bindWait = 0; fs::path browse; std::vector<fs::path> dirs;
  SlotInfo slots[6]; std::string toastMsg; float toastT = 0;
  struct Dialog { std::string title, body; std::vector<std::string> opts; std::function<void(int)> cb; int sel = 0; }; std::vector<Dialog> dlg;
  struct Keypad { bool on = false; std::string title, hint, text; int mode = 0, max = 0, sel = 0, page = 0; bool secret = false; std::function<void(const std::string&)> cb; } kp;

  // installing games: files are moved or copied a slice at a time so the screen keeps going
  using Set = GameSet;
  struct Job { bool on = false, copy = false, cancel = false; std::vector<Set> sets; std::vector<fs::path> arcs; bool mine = false; size_t set = 0, file = 0; std::vector<fs::path> made; std::vector<std::string> names; std::ifstream in; std::ofstream out; fs::path tmp; u64 done = 0, total = 0; int ok = 0, bios = 0, dup = 0, bad = 0; std::string why; } job;
  void findInstall(const fs::path& from); void unpackFrom(const std::vector<fs::path>& a, bool tidy); void stepJob(); void drawJob(); void endSet(bool good, const std::string& why = ""); void finishJob();
  // the downloads folder and the browser
  struct Download { int id = 0; std::string state, name; u64 got = 0, total = 0, g0 = 0; double t0 = 0, rate = 0; }; std::vector<Download> dls; Intake intake; std::map<std::string, char> dlSeen; std::set<std::string> lastTags; std::vector<std::pair<std::string, std::string>> dlFailed; bool dlAuto = false, dlTidy = true, dlTalk = true, needScan = false; int playMode = 1, dlWaiting = 0, dlStuck = 0; double watchD = 0;      // dlSeen: n not now, x couldn't be added, k added and kept. playMode, while a game is running: 0 download and install, 1 only download, 2 neither
  std::vector<Arrival> arrivals(); void loadSeen(); void saveSeen(); int dlBusy() const; void addDownloads(std::vector<Arrival> v); void stepDownloads(double dt); void downloadsScreen(); bool sureQuit = false;
  std::vector<u32> barWas[2]; double barT = 0; void sendBars(); Browser web; BrowserKit kit; bool kitShow = false, webSoft = false, webBars = false, webReal = true, webNow = false, webFront = false, webGrab = false, webHeld = false, webShown = false, webAsleep = false, webLoading = false, webBack = false, webFwd = false; std::string webUrl, webTitle, webFail, webCursor; int webW = 0, webH = 0, webZoom = 100, webZ = 0, webTW = 0, webTH = 0; SDL_Texture* webTex = nullptr;
  struct { bool on = false, all = false; std::string text; } addr; float ptX = -1, ptY = -1, ptShow = 0, ptMx = 0, ptMy = 0, ptLx = 0, ptLy = 0, fgX = 0, fgY = 0, scrX = 0, scrY = 0; std::string webAt; int ptDown = 0, ptN = 1, finger = 0; double ptT = 0; bool kpGo = false;      // the pointer, and what's pressing it: 1 the mouse, 2 the controller. finger: 1 touching, 2 dragging the page
  void openBrowser(); bool startWeb(); void browserScreen(); void webSaid(const std::vector<std::string>& q); void drawKit(); void typeAddress(); void drawWebKeys();
  // updates
  Updater upd; bool autoUpdate = false, upAsked = false, upShow = false, upOffered = false, upTried = false; float upWait = 0; std::string upLater; void checkUpdate(bool asked); void offerUpdate(); void stepUpdate(); void drawUpdate(); bool installedCopy(); bool startUpdate(const fs::path& installer, std::string& err); void quietSetup();
  // installer
  struct Setup { bool quiet = false; long parent = 0; int phase = 0; bool on = false, uninstallOnly = false, done = false; std::string have, title, text; fs::path root; std::vector<fs::path> old; int steam = 0; double wait = 0; bool removing = false; std::string steamNote; u64 gameId = 0; } setup;
  void steamStart(bool remove); void steamStep(); void steamFinish(); void writeShortcuts();
  void initSetup(bool uninstall); void setupScreen(); bool doInstall(std::string& err); void doUninstall(bool everything); void setupLook();
  bool init(int argc, char** argv); void run(); void frame(double dt); void shutdown();
  // storage
  void loadConfig(); void saveConfig(); void scan(); void watch(double dt); void lookAgain(); std::vector<std::string> skipped; std::string lastSeen; double watchT = 0; void sortFiles(); int sortBios(); void showBios(); void buildView(); void loadLib(); void saveLib();
  std::string key() const; fs::path savPath() const; fs::path statePath(int slot) const; fs::path cheatPath() const;
  bool saveState(int slot); bool loadState(int slot, bool quiet = false); void writeSav(); void readSlots(); SDL_Texture* thumb(u32 crc);
  // game
  void open(int idx, bool sure = false); void closeGame(); void applyProfile(); void play(double dt); void drawGame(bool dim); void resume(); bool act(int a); void pushRewind();
  Profile& P() { return prof[cur ? cur->con : C_GB]; }
  // screens
  void go(Screen s) { st.push_back(s); ui.eat(); } void back() { if (st.size() > 1) st.pop_back(); ui.eat(); }
  void topBar(); void library(); void consoles(); void emptyShelf(); void gameGrid(); void pause(); void states(); void cheatList(); void search(); void profiles(); void profile(); void buttons(); void settings(); void folder();
  struct Row { std::string label, value; bool adj = false; int state = -1; bool on = true; std::string sub; };
  int rows(int id, Rect area, const std::vector<Row>& r, int* adj = nullptr, float rh = 60);
  Rect frameUI(const std::string& title, const std::string& sub, bool game); void hints(const std::vector<std::pair<int, std::string>>& h); float progressChip(bool dark, bool live); std::set<int> dlBatch; int dlEnded = 0, dlBroke = 0, inBase = 0; double dlIdle = 0; float chipW = 0; bool chipTap = false;      // chipW: how much of the bottom left corner it takes
  void toast(const std::string& s) { gameLog.line(s); toastMsg = s; toastT = 2.4f; } void message(const std::string& t, const std::string& b) { gameLog.line("Message shown: " + t + ". " + b); ask(t, b, {"OK"}, {}); }
  void ask(const std::string& t, const std::string& b, std::vector<std::string> o, std::function<void(int)> cb) { int s = o.size() > 1 && o[1] == "Cancel" && o[0] != "Replace"; dlg.push_back({t, b, std::move(o), std::move(cb), s}); ui.eat(); }
  void drawDialog(); void drawKeypad(); void enter(const std::string& title, const std::string& hint, int mode, int max, const std::string& start, std::function<void(const std::string&)> cb);
  fs::path mainFolder() const { return mainDir.empty() ? base / "roms" : upath(mainDir); } void chooseFolder(int what);
  void listDirs(); std::string btnLabel(int b); int clickedHint = -1;
};
