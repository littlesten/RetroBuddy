#include "app.h"
#include "miniz.h"
#include "bios.h"
#include <ctime>
#include <cmath>
const char* ACT_NAMES[A_N] = {"Up", "Down", "Left", "Right", "A", "B", "Start", "Select", "Fast-forward (hold)", "Fast-forward (on/off)", "Slow motion (hold)", "Rewind (hold)", "Pause menu", "Quick save", "Quick load", "L", "R", "C", "X", "Y", "Z", "L2", "R2", "L3", "R3"};
const char* ACT_IDS[A_N] = {"up", "down", "left", "right", "a", "b", "start", "select", "fast", "fastlock", "slow", "rewind", "menu", "qsave", "qload", "l", "r", "c", "x", "y", "z", "l2", "r2", "l3", "r3"};
const double SPEEDS[] = {.25, .5, .75, 1, 1.5, 2, 3, 4, 6, 8, 0}; const char* SPEED_NAMES[] = {"25%", "50%", "75%", "Normal", "1.5x", "2x", "3x", "4x", "6x", "8x", "As fast as possible"};
const int REWIND_SECS[5] = {0, 30, 60, 180, 300};
bool actUsed(int c, int a) { if (c == C_NDS) return a != A_C && a != A_Z && a != A_L2; if (c == C_PSP) return a != A_REWIND && a != A_C && a != A_Z && a < A_L2; if (c == C_XBOX) return a != A_REWIND && a != A_C && a != A_Z && a != A_FAST && a != A_FASTLOCK && a != A_SLOW; if (c == C_PS2) return a != A_REWIND && a != A_C && a != A_Z; if (c == C_GC) return a != A_REWIND && a != A_SELECT && a != A_C && a <= A_Z; if (c == C_N64 && a == A_SELECT) return false; if (a < A_L) return true; if (c == C_PS1) return a != A_C && a != A_Z; if (c == C_N64) return a != A_SELECT && a != A_R2 && a != A_L3 && a != A_R3; return a <= A_R ? c == C_GBA : a <= A_Z && c == C_MD; }
std::string actName(int c, int a) { if (c == C_NDS) switch (a) { case A_R2: return "Touch the screen"; case A_L3: return "Blow into the microphone"; case A_R3: return "Swap screens"; } if (c == C_PSP) switch (a) { case A_A: return "Cross"; case A_B: return "Circle"; case A_X: return "Square"; case A_Y: return "Triangle"; } if (c == C_XBOX) switch (a) { case A_SELECT: return "Back"; case A_L: return "White"; case A_R: return "Black"; case A_L2: return "Left trigger"; case A_R2: return "Right trigger"; case A_L3: return "Left stick press"; case A_R3: return "Right stick press"; } if (c == C_PS1 || c == C_PS2) switch (a) { case A_A: return "Cross"; case A_B: return "Circle"; case A_X: return "Square"; case A_Y: return "Triangle"; case A_L: return "L1"; case A_R: return "R1"; } if (c == C_N64) switch (a) { case A_X: return "C left"; case A_Y: return "C up"; case A_C: return "C down"; case A_L2: return "C right"; } return c == C_MD && a == A_SELECT ? "Mode" : ACT_NAMES[a]; }
Profile::Profile(int con) {
  //                 up    down    left    right   A    B    start    select  fast  lock  slow  rewind pause save load L   R   C   X   Y   Z
  const int p[A_N] = {B_UP, B_DOWN, B_LEFT, B_RIGHT, B_A, B_B, B_START, B_VIEW, B_R2, B_R1, B_L1, B_L2, B_Y, -1, -1, -1, -1, -1, -1, -1, -1}, G[A_N] = {B_UP, B_DOWN, B_LEFT, B_RIGHT, B_A, B_B, B_START, B_VIEW, B_R2, B_R3, B_L3, B_L2, B_Y, -1, -1, B_L1, B_R1, -1, -1, -1, -1}, M[A_N] = {B_UP, B_DOWN, B_LEFT, B_RIGHT, B_X, B_A, B_START, B_VIEW, B_R2, -1, B_L3, B_L2, B_R3, -1, -1, -1, -1, B_B, B_L1, B_Y, B_R1};
  const int k[A_N] = {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, con == C_MD ? SDL_SCANCODE_Z : SDL_SCANCODE_X, con == C_MD ? SDL_SCANCODE_X : SDL_SCANCODE_Z, SDL_SCANCODE_RETURN, SDL_SCANCODE_RSHIFT, SDL_SCANCODE_TAB, SDL_SCANCODE_F, SDL_SCANCODE_LSHIFT, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_F5, SDL_SCANCODE_F8, SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_C, SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D};
  std::fill(pad, pad + A_N, -1); std::fill(key, key + A_N, 0);
  if (con == C_PS1 || con == C_PS2 || con == C_XBOX) {      // everything on the controller belongs to the game, so the extras are held with View instead
    static const int P1[][3] = {{A_UP, B_UP, SDL_SCANCODE_UP}, {A_DOWN, B_DOWN, SDL_SCANCODE_DOWN}, {A_LEFT, B_LEFT, SDL_SCANCODE_LEFT}, {A_RIGHT, B_RIGHT, SDL_SCANCODE_RIGHT}, {A_A, B_A, SDL_SCANCODE_X}, {A_B, B_B, SDL_SCANCODE_C}, {A_X, B_X, SDL_SCANCODE_Z}, {A_Y, B_Y, SDL_SCANCODE_S}, {A_L, B_L1, SDL_SCANCODE_Q}, {A_R, B_R1, SDL_SCANCODE_W}, {A_L2, B_L2, SDL_SCANCODE_1}, {A_R2, B_R2, SDL_SCANCODE_2}, {A_L3, B_L3, SDL_SCANCODE_3}, {A_R3, B_R3, SDL_SCANCODE_4}, {A_START, B_START, SDL_SCANCODE_RETURN}, {A_SELECT, B_VIEW, SDL_SCANCODE_RSHIFT}, {A_FAST, -1, SDL_SCANCODE_TAB}, {A_FASTLOCK, -1, SDL_SCANCODE_F}, {A_SLOW, -1, SDL_SCANCODE_LSHIFT}, {A_REWIND, -1, SDL_SCANCODE_BACKSPACE}, {A_MENU, -1, SDL_SCANCODE_ESCAPE}, {A_QSAVE, -1, SDL_SCANCODE_F5}, {A_QLOAD, -1, SDL_SCANCODE_F8}};
    for (auto& q : P1) { pad[q[0]] = q[1]; key[q[0]] = q[2]; } size = 1; if (con == C_PS2 || con == C_XBOX) { smooth = 1; rewind = 0; key[A_REWIND] = 0; } return;
  }
  if (con == C_GC) {      // laid out as the buttons sit on its own controller: B left of A, X right of it and Y above
    static const int GQ[][3] = {{A_UP, B_UP, SDL_SCANCODE_UP}, {A_DOWN, B_DOWN, SDL_SCANCODE_DOWN}, {A_LEFT, B_LEFT, SDL_SCANCODE_LEFT}, {A_RIGHT, B_RIGHT, SDL_SCANCODE_RIGHT}, {A_A, B_A, SDL_SCANCODE_X}, {A_B, B_X, SDL_SCANCODE_Z}, {A_X, B_B, SDL_SCANCODE_C}, {A_Y, B_Y, SDL_SCANCODE_S}, {A_Z, B_R1, SDL_SCANCODE_D}, {A_L, B_L2, SDL_SCANCODE_Q}, {A_R, B_R2, SDL_SCANCODE_W}, {A_START, B_START, SDL_SCANCODE_RETURN}, {A_FAST, -1, SDL_SCANCODE_TAB}, {A_FASTLOCK, -1, SDL_SCANCODE_F}, {A_SLOW, -1, SDL_SCANCODE_LSHIFT}, {A_MENU, -1, SDL_SCANCODE_ESCAPE}, {A_QSAVE, -1, SDL_SCANCODE_F5}, {A_QLOAD, -1, SDL_SCANCODE_F8}};
    for (auto& q : GQ) { pad[q[0]] = q[1]; key[q[0]] = q[2]; } size = 1; smooth = 1; rewind = 0; return;
  }
  if (con == C_NDS || con == C_PSP) {
    static const int H[][3] = {{A_UP, B_UP, SDL_SCANCODE_UP}, {A_DOWN, B_DOWN, SDL_SCANCODE_DOWN}, {A_LEFT, B_LEFT, SDL_SCANCODE_LEFT}, {A_RIGHT, B_RIGHT, SDL_SCANCODE_RIGHT}, {A_A, B_A, SDL_SCANCODE_X}, {A_B, B_B, SDL_SCANCODE_Z}, {A_X, B_X, SDL_SCANCODE_S}, {A_Y, B_Y, SDL_SCANCODE_A}, {A_L, B_L1, SDL_SCANCODE_Q}, {A_R, B_R1, SDL_SCANCODE_W}, {A_START, B_START, SDL_SCANCODE_RETURN}, {A_SELECT, B_VIEW, SDL_SCANCODE_RSHIFT}, {A_FAST, B_L2, SDL_SCANCODE_TAB}, {A_FASTLOCK, -1, SDL_SCANCODE_F}, {A_SLOW, -1, SDL_SCANCODE_LSHIFT}, {A_REWIND, -1, SDL_SCANCODE_BACKSPACE}, {A_MENU, -1, SDL_SCANCODE_ESCAPE}, {A_QSAVE, -1, SDL_SCANCODE_F5}, {A_QLOAD, -1, SDL_SCANCODE_F8}, {A_R2, B_R2, SDL_SCANCODE_SPACE}, {A_L3, B_L3, SDL_SCANCODE_M}, {A_R3, B_R3, SDL_SCANCODE_T}};
    for (auto& q : H) { pad[q[0]] = q[1]; key[q[0]] = q[2]; } size = 1; rewind = 0; if (con == C_NDS) return;
    pad[A_FAST] = B_R2; for (int a : {A_R2, A_L3, A_R3, A_REWIND}) { pad[a] = -1; key[a] = 0; } key[A_B] = SDL_SCANCODE_C; key[A_X] = SDL_SCANCODE_Z; key[A_Y] = SDL_SCANCODE_S; smooth = 1; sharp = 1; return;      // as the PlayStation's are
  }
  if (con == C_N64) {      // the C buttons are the right stick; the two used most are on buttons as well
    static const int N6[][3] = {{A_UP, B_UP, SDL_SCANCODE_UP}, {A_DOWN, B_DOWN, SDL_SCANCODE_DOWN}, {A_LEFT, B_LEFT, SDL_SCANCODE_LEFT}, {A_RIGHT, B_RIGHT, SDL_SCANCODE_RIGHT}, {A_A, B_A, SDL_SCANCODE_X}, {A_B, B_X, SDL_SCANCODE_Z}, {A_C, B_B, SDL_SCANCODE_K}, {A_X, B_Y, SDL_SCANCODE_J}, {A_Y, -1, SDL_SCANCODE_I}, {A_L2, -1, SDL_SCANCODE_L}, {A_Z, B_L2, SDL_SCANCODE_A}, {A_L, B_L1, SDL_SCANCODE_Q}, {A_R, B_R1, SDL_SCANCODE_W}, {A_START, B_START, SDL_SCANCODE_RETURN}, {A_FAST, B_R2, SDL_SCANCODE_TAB}, {A_FASTLOCK, -1, SDL_SCANCODE_F}, {A_SLOW, -1, SDL_SCANCODE_LSHIFT}, {A_REWIND, -1, SDL_SCANCODE_BACKSPACE}, {A_MENU, -1, SDL_SCANCODE_ESCAPE}, {A_QSAVE, -1, SDL_SCANCODE_F5}, {A_QLOAD, -1, SDL_SCANCODE_F8}};
    for (auto& q : N6) { pad[q[0]] = q[1]; key[q[0]] = q[2]; } size = 1; sharp = 1; rewind = 0; return;
  }
  std::copy(con == C_GBA ? G : con == C_MD ? M : p, (con == C_GBA ? G : con == C_MD ? M : p) + A_L2, pad); std::copy(k, k + A_L2, key);
}
static struct { const char* id; int Profile::*m; int lo, hi; } PF[] = {{"size", &Profile::size, 0, 2}, {"smooth", &Profile::smooth, 0, 1}, {"look", &Profile::look, 0, 4}, {"hurry", &Profile::hurry, 0, 1}, {"fast", &Profile::fast, 4, SPEED_N - 1}, {"slow", &Profile::slow, 0, 2}, {"volume", &Profile::volume, 0, 10}, {"rewind", &Profile::rewind, 0, 4}, {"resume", &Profile::resume, 0, 1}, {"region", &Profile::region, 0, 3}, {"sharp", &Profile::sharp, 0, 2}, {"bios", &Profile::bios, 0, 1}, {"analog", &Profile::analog, 0, 1}, {"quick", &Profile::quick, 0, 1}, {"own", &Profile::own, 0, 1}, {"screens", &Profile::screens, 0, 2}};
std::string prettyName(const fs::path& p) {     // "Some_Game (Europe) [!]" -> "Some Game"
  std::string s = stemOf(p), o; int d = 0; if (lower(s) == "eboot" && p.has_parent_path() && lower(pstr(p.parent_path().filename())) != "psp" && lower(pstr(p.parent_path().filename())) != "roms") s = pstr(p.parent_path().filename());      /* PSP programs are all called this, inside a folder with their name */ for (char c : s) { if (c == '(' || c == '[') d++; if (!d) o += c == '_' ? ' ' : c; if ((c == ')' || c == ']') && d) d--; }
  while (!o.empty() && o.back() == ' ') o.pop_back(); return o.empty() ? s : o;
}
bool onSteamDeck();
void App::loadConfig() {
  if (onSteamDeck()) webZoom = 120;      // its screen is small
  for (int c = 1; c < C_COUNT; c++) prof[c] = Profile(c); int con = 0; bool haveMain = false;
  for (auto& l : readLines(data / "settings.ini")) {
    if (l[0] == '[') { con = 0; for (int c = 1; c < C_COUNT; c++) if (l == std::string("[") + CONSOLES[c].id + "]") con = c; continue; }
    size_t e = l.find('='); if (e == l.npos) continue; std::string k = l.substr(0, e), v = l.substr(e + 1); int n = atoi(v.c_str());
    if (!con) { if (k == "folder") folders.push_back(v); else if (k == "mainfolder") { mainDir = v; haveMain = true; } else if (k == "labels") ui.labels = std::max(0, std::min(2, n)); else if (k == "decknote") deckNote = n; else if (k == "sortroms") sortRoms = n; else if (k == "autoupdate") autoUpdate = n; else if (k == "updatelater") upLater = v; else if (k == "autoinstall") dlAuto = n; else if (k == "whileplaying") playMode = std::max(0, std::min(2, n)); else if (k == "tidydownloads") dlTidy = n; else if (k == "playmessages") dlTalk = n; else if (k == "websimple") webSoft = n; else if (k == "webwindow2" || (k == "webwindow" && !WEB_BARS)) webReal = n; else if (k == "webzoom") webZoom = std::max(50, std::min(200, n)); else if (k == "fullscreen") fullscreen = n; else if (k == "order") sortBy = std::max(0, std::min(2, n)); continue; }
    for (auto& f : PF) if (k == f.id) prof[con].*f.m = std::max(f.lo, std::min(f.hi, n));
    for (int a = 0; a < A_N; a++) { if (k == std::string("pad.") + ACT_IDS[a] && n >= -1 && n < B_N) prof[con].pad[a] = n; if (k == std::string("key.") + ACT_IDS[a] && n >= 0 && n < SDL_NUM_SCANCODES) prof[con].key[a] = n; }
  }
  if (!haveMain && !folders.empty()) {   // settings from 0.1.0: the first chosen folder becomes the game folder, and games already in roms are kept
    mainDir = folders[0]; folders.erase(folders.begin()); std::error_code ec; bool any = false;
    for (fs::recursive_directory_iterator it(base / "roms", ec), e; !ec && it != e && !any; it.increment(ec)) any = worthChecking(it->path());
    if (any) folders.push_back(pstr(base / "roms"));
  }
}
void App::saveConfig() {
  std::string o = fmt("fullscreen=%d\norder=%d\nlabels=%d\ndecknote=%d\nsortroms=%d\nautoupdate=%d\n", fullscreen, sortBy, ui.labels, deckNote, sortRoms, autoUpdate) + fmt("autoinstall=%d\nwhileplaying=%d\ntidydownloads=%d\nplaymessages=%d\nwebzoom=%d\nwebsimple=%d\nwebwindow2=%d\n", dlAuto, playMode, dlTidy, dlTalk, webZoom, webSoft, webReal) + (upLater.empty() ? "" : "updatelater=" + upLater + "\n") + "mainfolder=" + mainDir + "\n"; for (auto& f : folders) o += "folder=" + f + "\n";
  for (int c = 1; c < C_COUNT; c++) if (CONSOLES[c].playable) {
    o += std::string("[") + CONSOLES[c].id + "]\n"; for (auto& f : PF) o += fmt("%s=%d\n", f.id, prof[c].*f.m);
    for (int a = 0; a < A_N; a++) o += fmt("pad.%s=%d\nkey.%s=%d\n", ACT_IDS[a], prof[c].pad[a], ACT_IDS[a], prof[c].key[a]);
  }
  writeFile(data / "settings.ini", o.data(), o.size());
}
void App::loadLib() {
  for (auto& l : readLines(data / "library.txt")) { auto f = split(l, '\t'); if (f.size() < 9) continue; Game g; g.path = f[0]; g.title = f[1]; g.con = (Console)std::max(0, std::min((int)C_COUNT - 1, atoi(f[2].c_str()))); g.crc = strtoul(f[3].c_str(), nullptr, 16); g.fav = f[4] == "1"; g.last = strtoull(f[5].c_str(), nullptr, 10); g.played = strtoul(f[6].c_str(), nullptr, 10); g.size = strtoull(f[7].c_str(), nullptr, 10); g.mtime = strtoll(f[8].c_str(), nullptr, 10); g.name = prettyName(upath(g.path)); games.push_back(g); }
}
void App::saveLib() {
  std::string o; for (auto& g : games) o += g.path + "\t" + g.title + fmt("\t%d\t%08X\t%d\t%llu\t%u\t%llu\t%lld\n", g.con, g.crc, g.fav, (unsigned long long)g.last, g.played, (unsigned long long)g.size, g.mtime);
  writeFile(data / "library.txt", o.data(), o.size());
}
// ---- games on more than one disc: "Game (Disc 1).cue", "Game (Disc 2).cue"...
static size_t discMark(const std::string& s, int& n) { std::string l = lower(s); for (const char* t : {"(disc ", "(disk ", "(cd ", "(disc", "(cd"}) { size_t k = l.find(t); if (k == l.npos) continue; k += strlen(t); if (k + 1 < l.size() && isdigit((unsigned char)l[k]) && !isdigit((unsigned char)l[k + 1])) { n = l[k] - '0'; return k; } } return s.npos; }
static fs::path discAt(const fs::path& p, size_t k, int n) { std::string s = pstr(p.filename()); s[k] = (char)('0' + n); std::error_code e; fs::path q = p.parent_path() / upath(s); return fs::is_regular_file(q, e) ? q : fs::path(); }
bool laterDisc(const fs::path& p, fs::path* first) { int n = 0; size_t k = discMark(pstr(p.filename()), n); if (k == std::string::npos || n < 2) return false; fs::path q = discAt(p, k, 1); if (q.empty() || detectFile(p).console == C_PSP) return false; if (first) *first = q; return true; }
std::vector<fs::path> discSet(const fs::path& p) { int n = 0; size_t k = discMark(pstr(p.filename()), n); std::vector<fs::path> v; if (k != std::string::npos) for (int i = 1; i < 10; i++) { fs::path q = discAt(p, k, i); if (!q.empty()) v.push_back(q); else if (i > n) break; } if (v.empty()) v.push_back(p); return v; }
bool isPicture(const fs::path& p) { std::string e = extOf(p); return e == ".png" || e == ".jpg" || e == ".jpeg" || e == ".bmp"; }
std::string plain(const std::string& s) { std::string o; for (char c : lower(s)) if (isalnum((unsigned char)c) || (c & 0x80)) o += c; return o; }
// Box art: a picture with the same name as the game, beside it or in the art folder. An exact name wins over one that only matches once "(Europe)" and so on are ignored.
void App::matchArt(const std::vector<fs::path>& pics) {
  std::map<std::string, std::string> m; auto put = [&](const std::string& k, const std::string& f) { m.emplace(k, f); };
  std::vector<fs::path> all; std::error_code ec; for (fs::recursive_directory_iterator it(base / "art", fs::directory_options::skip_permission_denied, ec), e; !ec && it != e; it.increment(ec)) if (isPicture(it->path())) all.push_back(it->path()); std::sort(all.begin(), all.end()); all.insert(all.end(), pics.begin(), pics.end());
  for (auto& p : all) { std::string c, d = pstr(p.parent_path().filename()), f = pstr(p); for (int k = 1; k < C_COUNT; k++) if (auto n = consoleFolder((Console)k)) if (d == n) c = CONSOLES[k].id; std::string a = plain(stemOf(p)), b = plain(prettyName(p)); if (a.empty()) continue; put(c + "=" + a, f); put(c + "~" + b, f); if (!c.empty()) { put("?" + a, f); put("?~" + b, f); } }
  for (auto& g : games) if (g.present) { g.art.clear(); std::string c = CONSOLES[g.con].id, a = plain(stemOf(upath(g.path))), b = plain(prettyName(upath(g.path))); for (auto& k : {c + "=" + a, "=" + a, c + "~" + b, "~" + b}) { auto i = m.find(k); if (i != m.end()) { g.art = i->second; break; } } }
}
void App::setArt(const std::string& game, const fs::path& pic) {
  std::error_code ec; const Game* g = nullptr; for (auto& q : games) if (q.path == game) g = &q; if (!g || !consoleFolder(g->con)) return; fs::path dir = base / "art" / consoleFolder(g->con); std::string n = stemOf(upath(game)); fs::create_directories(dir, ec);
  fs::path to = dir / upath(n + (extOf(pic).empty() ? ".png" : extOf(pic))); if (!pic.empty() && fs::equivalent(pic, to, ec)) return; if (!pic.empty()) { fs::path t = to; t += ".tmp"; ec.clear(); fs::copy_file(pic, t, fs::copy_options::overwrite_existing, ec); if (ec) { toast("That picture couldn't be copied"); return; } for (auto e : {".png", ".jpg", ".jpeg", ".bmp"}) fs::remove(dir / upath(n + e), ec); fs::rename(t, to, ec); } else for (auto e : {".png", ".jpg", ".jpeg", ".bmp"}) fs::remove(dir / upath(n + e), ec);
  auto i = info.find(infoKey(*g)); if (i != info.end()) { i->second.ours = false; if (pic.empty()) i->second.done |= 8; saveInfo(); }      // from here on the cover is the user's choice
  for (auto& a : arts) if (a.second) SDL_DestroyTexture(a.second); arts.clear(); scan();
}
// Tidies loose files in the app's own roms folder into one folder per console. Folders the user picked elsewhere are never touched,
// nothing already in a folder is moved, and nothing is ever overwritten.
static const std::pair<int, const char*> DIRS[] = {{C_GB, "Game Boy"}, {C_GBC, "Game Boy Color"}, {C_GBA, "Game Boy Advance"}, {C_PS1, "PlayStation"}, {C_PS2, "PlayStation 2"}, {C_N64, "Nintendo 64"}, {C_GC, "GameCube"}, {C_WII, "Wii"}, {C_SWITCH, "Switch"}, {C_MD, "Mega Drive"}, {C_XBOX, "Xbox"}, {C_NDS, "Nintendo DS"}, {C_PSP, "PSP"}};
const char* consoleFolder(Console c) { for (auto& d : DIRS) if (d.first == c) return d.second; return nullptr; }
// BIOS files left in the roms folder go to the bios folder, with the parts saved beside them. Nothing is ever overwritten.
int App::sortBios() {
  std::vector<Bios> found; std::error_code ec; std::vector<std::string> have; for (auto& g : games) have.push_back(g.path); std::sort(have.begin(), have.end());
  for (fs::recursive_directory_iterator it(base / "roms", fs::directory_options::skip_permission_denied, ec), z; !ec && it != z; it.increment(ec)) { if (it.depth() > 3) it.disable_recursion_pending(); std::error_code e; if (!it->is_regular_file(e) || std::binary_search(have.begin(), have.end(), pstr(it->path()))) continue; Bios b = biosIn(it->path()); if (b.kind) found.push_back(b); }
  int n = 0; for (auto& b : found) { std::error_code e; if (!fs::exists(b.file, e)) continue; fs::create_directories(base / "bios", e); auto parts = biosParts(b); std::string add; auto to = [&](const fs::path& p) { return base / "bios" / upath(stemOf(p) + add + pstr(p.filename()).substr(stemOf(p).size())); }; bool clash = true; for (int k = 1; clash && k < 100; k++) { if (k > 1) add = fmt(" (%d)", k); clash = false; for (auto& p : parts) clash |= fs::exists(to(p), e); } if (clash) continue;
    bool ok = true; std::vector<fs::path> done; for (auto& p : parts) { e.clear(); fs::rename(p, to(p), e); if (e) { ok = false; break; } done.push_back(p); } if (!ok) { for (auto& p : done) fs::rename(to(p), p, e); continue; } n++; }
  return n;
}
void App::sortFiles() {
  fs::path root = base / "roms"; std::error_code ec; if (!sortRoms || gb) return;
  bool used = mainFolder() == root; for (auto& f : folders) used |= fs::equivalent(upath(f), root, ec); if (!used) return;
  for (auto& d : DIRS) if (d.first <= C_GC || d.first >= C_MD) fs::create_directories(root / d.second, ec);
  std::vector<fs::path> loose, inCue; ec.clear();
  for (fs::directory_iterator it(root, ec), e; !ec && it != e; it.increment(ec)) { std::error_code e2; if (it->is_regular_file(e2) && worthChecking(it->path())) loose.push_back(it->path()); }
  for (auto& p : loose) if (lower(pstr(p.extension())) == ".cue") for (auto& b : cueFiles(p)) inCue.push_back(root / upath(b));
  std::stable_sort(loose.begin(), loose.end(), [](const fs::path& a, const fs::path& b) { return (lower(pstr(a.extension())) == ".cue") > (lower(pstr(b.extension())) == ".cue"); });
  for (auto& p : loose) {
    if (!fs::exists(p, ec) || std::find(inCue.begin(), inCue.end(), p) != inCue.end()) continue; Console c = detectFile(p).console; const char* dir = nullptr; for (auto& d : DIRS) if (d.first == c) dir = d.second; if (!dir) continue;
    // a disc's files travel together, and so does a save sitting beside a game
    std::vector<fs::path> set{p}; bool ok = true; if (lower(pstr(p.extension())) == ".cue") for (auto& b : cueFiles(p)) { fs::path q = root / upath(b); if (q.parent_path() != root || !fs::is_regular_file(q, ec)) ok = false; else if (std::find(set.begin(), set.end(), q) == set.end()) set.push_back(q); }
    fs::path sv = p.parent_path() / upath(stemOf(p) + ".sav"); if (fs::is_regular_file(sv, ec)) set.push_back(sv); for (auto x : {".png", ".jpg", ".jpeg"}) { fs::path q = p.parent_path() / upath(stemOf(p) + x); if (fs::is_regular_file(q, ec)) set.push_back(q); }
    fs::path to = root / dir; fs::create_directories(to, ec); for (auto& q : set) if (fs::exists(to / q.filename(), ec)) ok = false; if (!ok) continue;
    std::vector<fs::path> done; for (auto& q : set) { std::error_code e2; fs::rename(q, to / q.filename(), e2); if (e2) { ok = false; break; } done.push_back(q); }
    if (!ok) { for (auto& q : done) { std::error_code e2; fs::rename(to / q.filename(), q, e2); } continue; }      // e.g. still being copied: put things back and try next time
    for (auto& g : games) if (g.path == pstr(p)) g.path = pstr(to / p.filename());      // keeps favourites and play time
  }
}
void App::scan() {
  { bool used = mainFolder() == base / "roms"; std::error_code e; for (auto& f : folders) used |= fs::equivalent(upath(f), base / "roms", e); if (sortRoms && !gb && used && !setup.on) if (int n = sortBios()) toast(n == 1 ? "A BIOS file was moved to the bios folder" : fmt("%d BIOS files were moved to the bios folder", n)); }
  sortFiles();
  std::string keep = cur ? cur->path : ""; std::map<std::string, size_t> idx; for (size_t i = 0; i < games.size(); i++) { games[i].present = false; idx[games[i].path] = i; }
  skipped.clear(); std::vector<fs::path> pics; std::vector<std::string> hide; std::vector<fs::path> found; std::vector<fs::path> roots{mainFolder()}; for (auto& f : folders) roots.push_back(upath(f));
  for (auto& r : roots) {
    std::error_code ec; fs::recursive_directory_iterator it(r, fs::directory_options::skip_permission_denied, ec), end;
    while (!ec && it != end) { std::error_code e2; if (it.depth() > 5) it.disable_recursion_pending(); if (isPicture(it->path())) pics.push_back(it->path()); else if (it->is_regular_file(e2) && !worthChecking(it->path()) && looksLikeGame(it->path())) skipped.push_back(pstr(it->path().filename())); else if (it->is_regular_file(e2) && worthChecking(it->path())) { found.push_back(it->path()); if (lower(pstr(it->path().extension())) == ".cue") for (auto& b : cueFiles(it->path())) hide.push_back(pstr(it->path().parent_path() / upath(b))); } it.increment(ec); }
  }
  for (auto& p : found) if (laterDisc(p)) hide.push_back(pstr(p));      // one entry for a game on several discs
  std::sort(hide.begin(), hide.end());
  for (auto& p : found) {
    std::string s = pstr(p); if (s.find('\t') != s.npos || s.find('\n') != s.npos || std::binary_search(hide.begin(), hide.end(), s)) continue; std::error_code ec; u64 sz = fs::file_size(p, ec); long long mt = (long long)fs::last_write_time(p, ec).time_since_epoch().count();
    auto f = idx.find(s); if (f != idx.end() && games[f->second].size == sz && games[f->second].mtime == mt && games[f->second].con != C_DISC) { games[f->second].present = true; continue; }
    Detected d = detectFile(p); if (d.console == C_NONE) { if (looksLikeGame(p)) skipped.push_back(pstr(p.filename())); continue; }
    bool isNew = false; if (f == idx.end()) { games.push_back({}); idx[s] = games.size() - 1; f = idx.find(s); isNew = true; }
    Game& g = games[f->second]; g.path = s; g.name = prettyName(p); g.title = d.title; for (char& c : g.title) if (c == '\t') c = ' '; g.con = d.console; g.size = sz; g.mtime = mt; g.present = true; if (isNew && consoleFolder(g.con) && !info.count(infoKey(g))) fresh++;
  }
  cur = nullptr; if (!keep.empty()) for (size_t i = 0; i < games.size(); i++) if (games[i].path == keep) { cur = &games[i]; curIdx = (int)i; }
  matchArt(pics); std::map<std::string, int> same; for (auto& g : games) if (g.present) { g.name = prettyName(upath(g.path)); same[fmt("%d/", g.con) + lower(g.name)]++; }
  for (auto& g : games) if (g.present && same[fmt("%d/", g.con) + lower(prettyName(upath(g.path)))] > 1) g.name = stemOf(upath(g.path));      // two versions of a game: show the full names
  findLogos(); saveLib(); buildView();
}
// Logos for the front page: art/consoles/PlayStation.png and so on
void App::findLogos() { logos.clear(); std::error_code e; for (int c = 1; c < C_COUNT; c++) if (auto f = consoleFolder((Console)c)) for (auto x : {".png", ".jpg", ".jpeg", ".bmp", ".svg"}) { fs::path p = base / "art" / "consoles" / upath(std::string(f) + x); if (fs::is_regular_file(p, e)) { logos[c] = pstr(p); break; } } }
void App::setLogo(int con, const fs::path& pic) {
  auto f = consoleFolder((Console)con); if (!f) return; std::error_code e; fs::path dir = base / "art" / "consoles", off = dir / upath(std::string(f) + ".none"), to = dir / upath(std::string(f) + extOf(pic)); if (!pic.empty() && fs::equivalent(pic, to, e)) return; fs::create_directories(dir, e);
  if (!pic.empty()) { fs::path t = to; t += ".tmp"; e.clear(); fs::copy_file(pic, t, fs::copy_options::overwrite_existing, e); if (e) { toast("That picture couldn't be copied"); return; } fs::remove(off, e); for (auto x : {".png", ".jpg", ".jpeg", ".bmp", ".svg"}) fs::remove(dir / upath(std::string(f) + x), e); fs::rename(t, to, e); } else { for (auto x : {".png", ".jpg", ".jpeg", ".bmp", ".svg"}) fs::remove(dir / upath(std::string(f) + x), e); std::ofstream(off) << "No logo for this console, as chosen in Settings\n"; }
  for (auto& a : arts) if (a.second) SDL_DestroyTexture(a.second); arts.clear(); plates.clear(); findLogos();
}
// Consoles with games but no logo yet, leaving out any the user took away
std::vector<std::pair<int, fs::path>> App::logosToDo() const { std::vector<std::pair<int, fs::path>> o; std::set<int> c; std::error_code e; for (auto& g : games) if (g.present && CONSOLES[g.con].playable) c.insert(g.con); for (int k : c) if (auto f = consoleFolder((Console)k)) { fs::path p = base / "art" / "consoles"; if (!logos.count(k) && !fs::exists(p / upath(std::string(f) + ".none"), e)) o.push_back({k, p / upath(std::string(f) + ".svg")}); } return o; }
// Dark logos with see-through backgrounds get a light plate behind them, so they can be read on any tile
bool App::needsPlate(const std::string& f) {
  auto i = plates.find(f); if (i != plates.end()) return i->second; extern u32* loadPicture(const fs::path&, int, int&, int&); int w, h; bool r = false; if (u32* p = loadPicture(upath(f), 96, w, h)) { double a = 0, l = 0; for (int k = 0; k < w * h; k++) { double q = (p[k] >> 24) / 255.; a += q; l += q * ((p[k] >> 16 & 255) * .3 + (p[k] >> 8 & 255) * .59 + (p[k] & 255) * .11); } r = a < w * h * .95 && (a < 1 || l / a < 200); delete[] p; } return plates[f] = r;
}
// Picks up games added while the library is on screen, by noticing when the game folder's contents change.
static std::string folderMark(const fs::path& r) {
  std::error_code ec; u64 n = 0, h = 0; int seen = 0;
  auto add = [&](const fs::path& p) { std::error_code e; h = h * 31 + (u64)fs::last_write_time(p, e).time_since_epoch().count(); n++; };
  add(r); for (fs::directory_iterator it(r, fs::directory_options::skip_permission_denied, ec), e; !ec && it != e && seen < 400; it.increment(ec), seen++) { std::error_code e2; if (it->is_directory(e2)) add(it->path()); }
  return fmt("%llu.%llu", (unsigned long long)n, (unsigned long long)h);
}
void App::watch(double dt) {
  if ((watchT += dt) < 2) return; watchT = 0; std::string m = folderMark(mainFolder()); if (lastSeen.empty()) { lastSeen = m; return; } if (m == lastSeen) return;
  auto count = [&] { int c = 0; for (auto& g : games) c += g.present; return c; }; int before = count(); bool list = tab == T_FAVS || (tab == T_LIBRARY && shelf >= 0); std::string at = view.empty() || !list ? "" : games[view[std::min<size_t>(sel[S_LIBRARY], view.size() - 1)]].path;
  scan(); lastSeen = folderMark(mainFolder()); if (list) for (size_t i = 0; i < view.size(); i++) if (games[view[i]].path == at) sel[S_LIBRARY] = (int)i; int c = count() - before; if (c > 0) toast(fmt("%d new game%s added", c, c == 1 ? "" : "s"));
}
void App::lookAgain() {
  scan(); int c = 0; for (auto& g : games) c += g.present; std::string t = c ? fmt("%d game%s in your library", c, c == 1 ? "" : "s") : "No games found";
  if (skipped.empty()) { toast(t); return; } std::string b = "These couldn't be recognised: "; for (size_t i = 0; i < skipped.size() && i < 4; i++) b += (i ? ", " : "") + skipped[i]; if (skipped.size() > 4) b += fmt(" and %d more", (int)skipped.size() - 4); b += ".";
  bool arc = false; for (auto& s : skipped) { std::string e = lower(pstr(upath(s).extension())); arc |= e == ".7z" || e == ".rar"; } if (arc) b += " Files ending in .7z or .rar need extracting first. Zip files are fine as they are."; message(t, b);
}
void App::buildView() {
  view.clear(); shelves.clear(); for (int c : {C_GB, C_GBC, C_GBA, C_NDS, C_PSP, C_MD, C_PS1, C_N64, C_PS2, C_GC, C_XBOX, C_DISC, C_WII, C_SWITCH}) for (auto& g : games) if (g.present && g.con == c) { shelves.push_back(c); break; }
  if (shelves.size() > 1) shelves.push_back(0);      // "All games"
  if (shelf >= 0 && std::find(shelves.begin(), shelves.end(), shelf) == shelves.end()) shelf = -1;
  for (int i = 0; i < (int)games.size(); i++) { auto& g = games[i]; if (g.present && (tab == T_FAVS ? g.fav : shelf <= 0 || g.con == shelf)) view.push_back(i); }
  std::stable_sort(view.begin(), view.end(), [&](int a, int b) { auto &x = games[a], &y = games[b]; if (sortBy == 0 && x.last != y.last) return x.last > y.last; if (sortBy == 2 && x.played != y.played) return x.played > y.played; return lower(x.name) < lower(y.name); });
}
// ---- saves and states
std::string App::key() const { std::string n = stemOf(upath(cur->path)); for (char& c : n) if (strchr("<>:\"/\\|?*", c)) c = '_'; while (n.size() > 80) n.pop_back(); return n + fmt(" [%08X]", cur->crc); }
fs::path App::savPath() const { return data / "saves" / upath(key() + ".sav"); }
fs::path App::statePath(int s) const { return data / "states" / upath(fmt("%08X.", cur->crc) + (ownCore ? "own." : "") + (s < 0 ? std::string("auto") : fmt("%d", s))); }
fs::path App::layoutPath() const { return data / "layouts" / upath(key() + ".txt"); }
fs::path App::cheatPath() const { return data / "cheats" / upath(key() + ".txt"); }
// A screen that's all but black, as games are while loading, says nothing about where you were
static bool blank(const u16* t) { int lit = 0; for (int i = 0; i < 160 * 144; i++) lit += (t[i] >> 11) > 3 || (t[i] >> 5 & 63) > 7 || (t[i] & 31) > 3; return lit < 160 * 144 / 100; }
struct StHead { char id[4]; u32 ver, size, crc; u64 when; u16 thumb[160 * 144]; };
const u32 STATE_VER = 1;
bool App::saveState(int slot) {
  StHead* h = new StHead; memcpy(h->id, "RBS1", 4); h->ver = STATE_VER; h->crc = cur->crc; h->when = time(nullptr);
  int pw, ph; const u32* pic = gb->picture(pw, ph); for (int i = 0; i < 160 * 144; i++) { u32 p = pic[(i / 160 * ph / 144) * pw + i % 160 * pw / 160]; h->thumb[i] = (p >> 8 & 0xF800) | (p >> 5 & 0x7E0) | (p >> 3 & 31); }
  if (slot < 0 && blank(h->thumb)) { std::ifstream o(statePath(slot), std::ios::binary); auto w = std::make_unique<StHead>(); if (o.read((char*)w.get(), sizeof(StHead)) && !memcmp(w->id, "RBS1", 4) && !blank(w->thumb)) memcpy(h->thumb, w->thumb, sizeof h->thumb); }      // keep the last one worth seeing
  std::vector<u8> s(gb->stateSize()); gb->saveState(s.data());
  for (int i = 0; slot < 0 && gb->realTime() && !gb->saved() && i < 150; i++) { gb->muted = true; gb->runFrame(); gb->audio.clear(); SDL_Delay(16); if (i % 25 == 24) gb->saveState(s.data()); gb->muted = false; }      // it can't be done while the game is writing to its disk, so when closing, give it a moment
  if (!gb->saved()) { delete h; gameLog.line("A save state couldn't be made"); if (slot >= 0) toast(gb->realTime() ? "The game is using its disk. Try again in a moment" : "That couldn't be saved. Try again in a moment"); return false; }
  h->size = (u32)gb->stateUsed(s.data()); s.resize(h->size); mz_ulong n = mz_compressBound(h->size); std::vector<u8> out(sizeof *h + n); memcpy(out.data(), h, sizeof *h); delete h;
  if (mz_compress2(out.data() + sizeof(StHead), &n, s.data(), (mz_ulong)s.size(), gb->big() ? 1 : 3) != MZ_OK) return false;
  bool ok = writeFile(statePath(slot), out.data(), sizeof(StHead) + n);
  if (slot < 0) { auto it = thumbs.find(cur->crc); if (it != thumbs.end()) { if (it->second) SDL_DestroyTexture(it->second); thumbs.erase(it); } }
  if (!ok) toast("Couldn't save. Is the disk full?"); return ok;
}
bool App::loadState(int slot, bool quiet) {
  std::vector<u8> f; if (!readFile(statePath(slot), f, 400u << 20) || f.size() < sizeof(StHead)) { if (!quiet) toast("Nothing saved there yet"); return false; }
  StHead* h = new StHead; memcpy(h, f.data(), sizeof *h); bool ok = !memcmp(h->id, "RBS1", 4) && h->ver == STATE_VER && (gb->big() ? h->size <= gb->stateSize() : h->size == gb->stateSize()) && h->crc == cur->crc;
  std::vector<u8> s(gb->stateSize()); mz_ulong n = (mz_ulong)s.size(); u32 want = h->size; delete h;
  if (ok) ok = mz_uncompress(s.data(), &n, f.data() + sizeof(StHead), (mz_ulong)(f.size() - sizeof(StHead))) == MZ_OK && n == want;
  if (!ok) { if (!quiet) message("Can't load this save state", "It was made by a different version of " APP_NAME " or the file is damaged. The game's own save is not affected."); return false; }
  pushRewind(); gb->loadState(s.data()); gb->sramDirty = true; return true;   // the moment before loading stays in the rewind history
}
void App::writeSav() {
  if (!gb) return; std::vector<u8> d = gb->saveData(); if (d.empty()) return;
  if (writeFile(savPath(), d.data(), d.size())) gb->sramDirty = false; else { toast("Couldn't write the game's save file"); sinceSave = -20; }
}
void App::readSlots() {
  for (int i = 0; i < 6; i++) { if (slots[i].tex) SDL_DestroyTexture(slots[i].tex); slots[i] = {}; std::ifstream f(statePath(i), std::ios::binary); if (!f) continue; auto h = std::make_unique<StHead>(); f.read((char*)h.get(), sizeof(StHead)); if (!f || memcmp(h->id, "RBS1", 4)) continue;
    slots[i].used = true; slots[i].when = h->when; slots[i].tex = SDL_CreateTexture(ui.ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STATIC, 160, 144); SDL_UpdateTexture(slots[i].tex, nullptr, h->thumb, 320); }
}
SDL_Texture* App::thumb(u32 crc) {
  if (!crc) return nullptr; auto it = thumbs.find(crc); if (it != thumbs.end()) return it->second; SDL_Texture* t = nullptr; std::ifstream f(data / "states" / fmt("%08X.auto", crc), std::ios::binary); auto h = std::make_unique<StHead>();
  if (f && f.read((char*)h.get(), sizeof(StHead)) && !memcmp(h->id, "RBS1", 4) && !blank(h->thumb)) { t = SDL_CreateTexture(ui.ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STATIC, 160, 144); SDL_UpdateTexture(t, nullptr, h->thumb, 320); } return thumbs[crc] = t;
}
