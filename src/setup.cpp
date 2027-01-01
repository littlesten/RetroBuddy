// The installer: Install, or Update / Reinstall / Uninstall when a copy is already there. On Windows, ~ is the user's own folder.
//   ~/RetroBuddy/app    the program, replaced as a whole by an update
//   ~/RetroBuddy/roms   games, one folder per console, never touched by an update
//   saves, save states, cheats and settings stay in ~/.local/share/RetroBuddy, or %APPDATA%\RetroBuddy on Windows
#include "app.h"
#include "steam.h"
using namespace col;
#ifdef _WIN32
#include "setup_win.h"
#else
#include <unistd.h>
#include <sys/stat.h>
#include <signal.h>
#include <sys/wait.h>
static fs::path home() { auto h = getenv("HOME"); return h && *h ? fs::path(h) : fs::path("/tmp"); }
static fs::path shareDir() { auto x = getenv("XDG_DATA_HOME"); return x && *x ? fs::path(x) : home() / ".local/share"; }
static std::vector<fs::path> shortcuts() { return {shareDir() / "applications/retrobuddy.desktop", home() / "Desktop/retrobuddy.desktop"}; }
static bool portable(const fs::path& p) { std::error_code e; return fs::is_regular_file(p / "retrobuddy", e) && !fs::is_symlink(p / "retrobuddy", e) && fs::is_directory(p / "lib", e) && fs::is_directory(p / "licenses", e); }
// ---- Steam. Its files can only be changed safely while it's closed, so it's asked to close, and opened again afterwards.
static fs::path steamDir() { std::error_code e; for (auto p : {home() / ".local/share/Steam", home() / ".steam/steam"}) if (fs::is_directory(p / "userdata", e)) return fs::canonical(p, e); return {}; }
static bool steamRunning() {
  std::error_code e; for (fs::directory_iterator it("/proc", e), z; !e && it != z; it.increment(e)) { std::string n = pstr(it->path().filename()); if (n.find_first_not_of("0123456789") != n.npos) continue; struct stat s; if (stat(it->path().c_str(), &s) || s.st_uid != getuid()) continue; std::ifstream f(it->path() / "comm"); std::string c; if (!std::getline(f, c) || c != "steam") continue; std::ifstream g(it->path() / "stat"); std::getline(g, c); size_t k = c.rfind(')'); if (k + 2 < c.size() && c[k + 2] != 'Z') return true; /* a finished process waiting to be tidied up doesn't count */ } return false;
}
static void launch(std::vector<std::string> a) { if (fork() == 0) { setsid(); if (fork()) _exit(0); for (int f = 3; f < 256; f++) close(f); std::vector<char*> v; for (auto& s : a) v.push_back(&s[0]); v.push_back(nullptr); execvp(v[0], v.data()); _exit(1); } }
void App::writeShortcuts() {
  std::error_code e; std::string p = pstr(setup.root / "app"), run = setup.gameId ? fmt("steam steam://rungameid/%llu", (unsigned long long)setup.gameId) : "\"" + p + "/retrobuddy\"";      // through Steam, so the real controller buttons arrive in Desktop Mode too
  std::string d = "[Desktop Entry]\nType=Application\nName=" APP_NAME "\nComment=Play your retro games\nExec=" + run + "\nPath=" + p + "\nIcon=" + p + "/icon.png\nCategories=Game;Emulator;\nTerminal=false\nActions=Uninstall;\n\n[Desktop Action Uninstall]\nName=Uninstall " APP_NAME "\nExec=\"" + p + "/retrobuddy\" --uninstall\n";
  fs::create_directories(shareDir() / "applications", e); for (auto& f : shortcuts()) if (fs::is_directory(f.parent_path(), e)) { writeFile(f, d.data(), d.size()); fs::permissions(f, fs::perms::owner_exec, fs::perm_options::add, e); }
}
// The controller layout that lets the back buttons through. Steam lists what's in this folder under Templates.
static void layout(const fs::path& steam, const fs::path& root, bool remove) {
  std::error_code e; fs::path dir = steam / "controller_base/templates", to = dir / "retrobuddy_controller_steamdeck.vdf"; if (remove) { fs::remove(to, e); return; } if (!fs::is_directory(steam / "controller_base", e)) return; fs::create_directories(dir, e); fs::copy_file(root / "app/steamart/deck_layout.vdf", to, fs::copy_options::overwrite_existing, e);
}
void App::steamStart(bool remove) {
  Setup& s = setup; s.removing = remove; s.steamNote.clear(); fs::path st = steamDir(); if (st.empty()) { s.steamNote = remove ? "" : "Steam wasn't found. Open Steam and sign in once, then run this installer again and choose Reinstall to add " APP_NAME " to it."; s.steam = 0; return; }
  auto ac = steamAccounts(st); bool has = false; for (auto& a : ac) has |= steamHas(a); if (ac.empty() || (remove && !has)) { if (!remove) s.steamNote = "Sign in to Steam once, then run this installer again and choose Reinstall to add " APP_NAME " to it."; return; }
  layout(st, s.root, remove); if (!steamRunning()) { steamFinish(); return; }
  if (!remove) { bool need = false; u64 id = 0; for (auto& a : ac) { SteamResult r = steamAdd(a, APP_NAME, s.root / "app/retrobuddy", s.root / "app/icon.png", s.root / "app/steamart", data / "steam-pictures.txt", true); if (!r.ok) { s.steam = 4; s.steamNote = r.why; return; } need |= r.changed; id = r.gameId; } if (!need) { s.steam = 3; s.gameId = id; writeShortcuts(); s.steamNote = "Its Steam entry is already up to date."; return; } }
  if (getenv("SteamGameId") || getenv("GAMESCOPE_WAYLAND_DISPLAY")) { s.steam = 4; s.steamNote = "Steam can't be changed while it's running this installer. Run the installer from Desktop Mode, not from Steam, to finish that part."; return; }
  ask(remove ? "Remove it from Steam too?" : "Add it to Steam?", std::string("Steam has to close for a moment, and will open again by itself. Finish any game or download first. ") + (remove ? "" : "This adds " APP_NAME " to your library with all its pictures."), {"Restart Steam now", "Not now"}, [this](int i) {
    if (i) { setup.steam = 4; setup.steamNote = setup.removing ? "Its Steam entry is still there." : "It isn't in Steam yet."; return; } setup.steam = 2; setup.wait = 0; launch({"steam", "-shutdown"}); });
}
void App::steamStep() {      // waiting for Steam to close
  Setup& s = setup; double b = s.wait; s.wait += ui.dt; if ((int)(b * 2) == (int)(s.wait * 2)) return;
  if (!steamRunning()) { if (s.wait > 1.5) { steamFinish(); launch({"steam"}); } return; }
  if (s.wait > 45) { s.steam = 4; s.steamNote = "Steam didn't close, so nothing in it was changed. Close it yourself, then try again."; }
}
void App::steamFinish() {
  Setup& s = setup; bool ok = true; std::string why; fs::path rec = data / "steam-pictures.txt"; std::error_code e; fs::create_directories(data, e);
  for (auto& a : steamAccounts(steamDir())) { SteamResult r = s.removing ? steamRemove(a, rec) : steamAdd(a, APP_NAME, s.root / "app/retrobuddy", s.root / "app/icon.png", s.root / "app/steamart", rec); ok &= r.ok; if (!r.ok) why = r.why; if (r.gameId) s.gameId = r.gameId; }
  s.steam = ok ? 3 : 4; if (s.removing) { s.steamNote = ok ? "Its Steam entry and pictures are gone too." : why; if (ok) fs::remove(data, e); return; }
  writeShortcuts(); s.steamNote = ok ? "It's in your Steam library with its own pictures. The desktop icon opens it through Steam too, so the controls work." : why;
}
// Starting the program again after an update. Steam's own settings for the programs it starts were put aside so they didn't upset the installer.
static void reopen(const fs::path& app, const char* arg) { for (auto n : {"LD_LIBRARY_PATH", "LD_PRELOAD"}) { std::string k = std::string("RB_KEEP_") + n; if (auto v = getenv(k.c_str())) setenv(n, v, 1); unsetenv(k.c_str()); } unsetenv("RB_UPDATE"); launch({pstr(app / "retrobuddy"), arg}); }
static bool gone(long pid) { return pid <= 1 || kill((pid_t)pid, 0) != 0; }
bool App::startUpdate(const fs::path& f, std::string& err) {
  fs::path dir = f.parent_path(); setenv("RB_UPDATE", std::to_string((long)getpid()).c_str(), 1); for (auto n : {"LD_LIBRARY_PATH", "LD_PRELOAD"}) { if (auto v = getenv(n)) setenv((std::string("RB_KEEP_") + n).c_str(), v, 1); }
  // if the installer can't even start, the version that was here opens again
  std::string sh = "unset LD_LIBRARY_PATH LD_PRELOAD; cd \"$1\" && tar xzf \"$2\" && rm -f \"$2\" && bash 'RetroBuddy Installer.sh' && exit; sleep 1; unset RB_UPDATE; [ -n \"$RB_KEEP_LD_LIBRARY_PATH\" ] && export LD_LIBRARY_PATH=\"$RB_KEEP_LD_LIBRARY_PATH\"; [ -n \"$RB_KEEP_LD_PRELOAD\" ] && export LD_PRELOAD=\"$RB_KEEP_LD_PRELOAD\"; exec \"$3\" --update-failed";
  if (access("/bin/bash", X_OK)) { err = "This system is missing something the installer needs."; return false; } launch({"/bin/bash", "-c", sh, "update", pstr(dir), pstr(f.filename()), pstr(exeDir / "retrobuddy")}); return true;
}
#define HOMEWORD "home folder"
static const int WAITS = 1; static const char* const UNTEXT = "It can be taken out of Steam as well."; static const char* const EXE = "retrobuddy"; static const std::vector<const char*> PARTS{"retrobuddy", "lib", "cores", "licenses", "steamart", "icon.png", "README.txt"}, LOOSE{"lib", "licenses", "icon.png", "README.txt", "install.sh", "retrobuddy"};
static void removeShortcuts(const fs::path& root) { std::error_code e; for (auto& f : shortcuts()) { bool ours = false; for (auto& l : readLines(f)) ours |= l == "Path=" + pstr(root / "app") || l == "Path=" + pstr(root); if (ours) fs::remove(f, e); } }
void markOpen() {} static bool appOpen(const fs::path&, const std::vector<fs::path>&) { return false; } static bool setupMoved(bool) { return false; } static std::string looseVersion(const fs::path&) { return "0.1"; }
#endif
int cmpVer(const std::string& a, const std::string& b) { auto x = split(a, '.'), y = split(b, '.'); for (size_t i = 0; i < 4; i++) { int p = i < x.size() ? atoi(x[i].c_str()) : 0, q = i < y.size() ? atoi(y[i].c_str()) : 0; if (p != q) return p < q ? -1 : 1; } return 0; }
static int countFiles(const fs::path& p) { std::error_code e; int n = 0; for (fs::recursive_directory_iterator it(p, fs::directory_options::skip_permission_denied, e), z; !e && it != z; it.increment(e)) { std::error_code q; std::string f = pstr(it->path().filename()); if (it->is_regular_file(q) && f != "README.txt") n++; } return n; }
// Renames, trying again for a moment: on Windows a virus checker may still be looking at new files
static bool move(const fs::path& a, const fs::path& b) { std::error_code e; for (int i = 0; i < WAITS; i++) { e.clear(); fs::rename(a, b, e); if (!e) return true; SDL_Delay(250); } return false; }
static void clear(const fs::path& p) { std::error_code e; for (int i = 0; i < WAITS; i++) { e.clear(); fs::remove_all(p, e); if (!e) return; SDL_Delay(250); } }
void App::setupLook() {
  Setup& s = setup; std::error_code e; s.have.clear(); s.old.clear(); auto v = readLines(s.root / "app/version.txt"); if (!v.empty() && fs::exists(s.root / "app" / EXE, e)) s.have = v[0]; else if (portable(s.root)) s.have = looseVersion(s.root);
  // copies of the first versions, which could be extracted anywhere
  std::vector<fs::path> c; 
#ifdef _WIN32
  for (auto& l : readLines(data / "library.txt")) { size_t p = l.find("\\roms\\"); if (p != l.npos && l.size() > 2 && l[1] == ':') c.push_back(upath(l.substr(0, p))); }
#else
  for (auto& d : shortcuts()) for (auto& l : readLines(d)) if (l.rfind("Path=", 0) == 0) c.push_back(l.substr(5));
  for (auto& l : readLines(data / "library.txt")) { size_t p = l.find("/roms/"); if (p != l.npos && l[0] == '/') c.push_back(l.substr(0, p)); }
#endif
  for (auto& p : c) if (p != s.root && p != s.root / "app" && p != exeDir && portable(p) && std::find(s.old.begin(), s.old.end(), p) == s.old.end()) s.old.push_back(p);
}
bool App::installedCopy() { std::error_code e; return fs::exists(exeDir / "version.txt", e) && fs::equivalent(exeDir, home() / "RetroBuddy" / "app", e); }
// Run by the app itself: no questions, just the swap, then the app opens again
void App::quietSetup() {
  Setup& s = setup; frameUI("Updating " APP_NAME, s.have.empty() || s.have == APP_VERSION ? "Just a moment." : "Going from " + s.have + " to " APP_VERSION ". It will open again by itself.", false); s.wait += ui.dt; if (s.phase++ < 3) return;      // so this is on the screen first
  if (!gone(s.parent) && s.wait < 15) return; if (appOpen(s.root, s.old) && s.wait < 25) return;
  std::string e; bool ok = doInstall(e); reopen(s.root / "app", ok ? "--updated" : "--update-failed"); ui.quit = true;
}
void App::initSetup(bool un) { if (setupMoved(un)) { ui.quit = true; return; } setup.on = true; setup.root = home() / "RetroBuddy"; std::error_code e; setup.uninstallOnly = un || fs::equivalent(exeDir, setup.root / "app", e); setupLook(); if (auto u = SDL_getenv("RB_UPDATE")) if (!un && *u && !setup.have.empty()) { setup.quiet = true; setup.parent = atol(u); setup.old.clear(); } st = {S_SETUP}; }
bool App::doInstall(std::string& err) {
  Setup& s = setup; std::error_code e; fs::path app = s.root / "app", neu = s.root / "app.new", was = s.root / "app.old"; bool hadPortable = portable(s.root);
  clear(neu); e.clear(); fs::create_directories(neu, e); if (e) { err = "The folder " + pstr(s.root) + " couldn't be created."; return false; }
  for (auto n : PARTS) { fs::copy(exeDir / n, neu / n, fs::copy_options::recursive, e); if (e) { err = std::string("Couldn't copy ") + n + ". Is the disk full?"; fs::remove_all(neu, e); return false; } }
  fs::permissions(neu / EXE, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add, e); std::string v = APP_VERSION "\n"; if (!writeFile(neu / "version.txt", v.data(), v.size())) { err = "Couldn't write to the disk. Is it full?"; fs::remove_all(neu, e); return false; }
  // swap the new program in; if that fails, the old one goes straight back
  clear(was); if (fs::exists(app, e)) { if (!move(app, was)) { err = "The old version couldn't be replaced. If " APP_NAME " is open, close it and try again."; clear(neu); return false; } }
  if (!move(neu, app)) { move(was, app); clear(neu); err = "The new version couldn't be put in place."; return false; } clear(was);
  if (hadPortable) for (auto n : LOOSE) fs::remove_all(s.root / n, e);
#ifndef _WIN32
  if (hadPortable) { e.clear(); fs::create_symlink("app/retrobuddy", s.root / "retrobuddy", e); }      // an existing Steam entry keeps working
#endif
  for (Console c : {C_GB, C_GBC, C_GBA, C_PS1, C_PS2, C_N64, C_GC, C_MD, C_XBOX, C_NDS, C_PSP}) fs::create_directories(s.root / "roms" / consoleFolder(c), e);
  // bring games over from an older copy kept somewhere else
  for (auto& o : s.old) {
    std::string a = pstr(o / "roms"), b = pstr(s.root / "roms"); bool left = false; std::vector<fs::path> fl; e.clear(); for (fs::recursive_directory_iterator it(o / "roms", e), z; !e && it != z; it.increment(e)) { std::error_code q; if (it->is_regular_file(q) && it->path() != o / "roms/README.txt") fl.push_back(it->path()); }
    for (auto& f : fl) { fs::path t = s.root / "roms" / f.lexically_relative(o / "roms"); std::error_code q; fs::create_directories(t.parent_path(), q); if (fs::exists(t, q)) { left = true; continue; } q.clear(); fs::rename(f, t, q); if (q) left = true; }
    for (auto n : {"library.txt", "settings.ini"}) { std::vector<u8> d; if (!readFile(data / n, d)) continue; std::string x(d.begin(), d.end()); for (size_t p = 0; (p = x.find(a, p)) != x.npos; p += b.size()) x.replace(p, a.size(), b); if (left && std::string(n) == "settings.ini") { size_t g = x.find("[gb]"); x.insert(g == x.npos ? x.size() : g, "folder=" + a + "\n"); } writeFile(data / n, x.data(), x.size()); }
#ifdef _WIN32
    for (auto n : {"bios", "art"}) for (fs::directory_iterator it(o / n, e), z; !e && it != z; it.increment(e)) { std::error_code q; fs::create_directories(s.root / n, q); fs::path t = s.root / n / it->path().filename(); if (it->is_regular_file(q) && !fs::exists(t, q)) fs::copy_file(it->path(), t, q); }
#else
    fs::remove(o / "retrobuddy", e); e.clear(); fs::create_symlink(app / "retrobuddy", o / "retrobuddy", e);
#endif
  }
#ifndef _WIN32
  if (s.quiet) { layout(steamDir(), s.root, false); return true; }      // its shortcuts and Steam entry already point here
#endif
  s.gameId = 0; writeShortcuts();
  return true;
}
void App::doUninstall(bool all) {
  Setup& s = setup; std::error_code e; removeShortcuts(s.root);
  if (portable(s.root)) for (auto n : LOOSE) fs::remove_all(s.root / n, e);
  for (auto n : {"app", "app.old", "app.new", "browser"}) clear(s.root / n); fs::remove(data / "browser.log", e); if (fs::is_symlink(s.root / "retrobuddy", e)) fs::remove(s.root / "retrobuddy", e);
  if (all) { fs::remove_all(s.root / "logs", e); fs::remove_all(s.root / "roms", e); fs::remove_all(s.root / "art", e); fs::remove_all(s.root / "downloads", e); for (auto n : {"downloads.txt", "saves", "states", "cheats", "settings.ini", "library.txt", "gameinfo.txt", "gameinfo", "core", "discs", "layouts", "update"}) fs::remove_all(data / n, e); fs::remove(data, e); }
  fs::remove(s.root / "art", e); fs::remove(s.root / "bios", e); fs::remove(s.root / "downloads", e); fs::remove(s.root, e);      // only goes if it's empty
}
void App::setupScreen() {
  Setup& s = setup; auto quit = [this] { ui.quit = true; }; if (s.quiet) { quietSetup(); return; }
  if (s.steam == 2) { steamStep(); Rect a = frameUI("One moment", "Waiting for Steam to close. It will open again by itself.", false); ui.round({a.x, a.y + 10, a.w, 16}, 8, panel); ui.round({a.x, a.y + 10, a.w * (float)std::min(1.0, .05 + s.wait / 12), 16}, 8, berry); hints({}); return; }
  if (s.done) {
    Rect a = frameUI(s.title, s.text + (s.steamNote.empty() ? "" : " " + s.steamNote), false); std::vector<Row> r; std::vector<int> id; auto add = [&](int k, const char* l) { r.push_back({l, ""}); id.push_back(k); }; if (!s.have.empty()) add(0, "Open " APP_NAME); if (s.steam == 4) add(1, s.removing ? "Remove it from Steam" : "Add it to Steam"); add(2, "Close");
    int i = rows(S_SETUP, a, r); hints({{B_A, "Choose"}}); if (i < 0) return; int k = id[i]; if (k == 1) { s.steam = 0; steamStart(s.removing); return; }
    if (k == 0) { if (s.gameId) launch({"steam", fmt("steam://rungameid/%llu", (unsigned long long)s.gameId)}); else launch({pstr(s.root / "app" / EXE)}); } quit(); return; }
  bool had = !s.have.empty(); int c = had ? cmpVer(s.have, APP_VERSION) : 0; std::vector<Row> r; std::vector<int> id; auto add = [&](int k, const char* l, const std::string& sub) { Row q; q.label = l; q.sub = sub; r.push_back(q); id.push_back(k); };
  std::string shown = s.have == "0.1" ? "an early version" : "version " + s.have;
  std::string t = !had ? "Version " APP_VERSION " will go in a " APP_NAME " folder in your " HOMEWORD ", with a folder inside for each console." : s.uninstallOnly ? "You have version " + s.have + "." : c < 0 ? "You have " + shown + ". This will update it to " APP_VERSION "." : c > 0 ? "You have version " + s.have + ", which is newer than this installer (" APP_VERSION ")." : "You have version " + s.have + ", the same as this installer.";
  if (!s.old.empty() && !s.uninstallOnly) { int n = 0; for (auto& o : s.old) n += countFiles(o / "roms"); if (n) t += fmt(" Games in your old copy (%d file%s) will be moved into the new folder.", n, n == 1 ? "" : "s"); }
  if (!had) add(0, "Install", pstr(s.root)); else { if (!s.uninstallOnly) { if (c < 0) add(0, "Update", "Games, saves and settings are kept"); add(1, "Reinstall", c > 0 ? "Goes back to version " APP_VERSION : "Puts a fresh copy of the app in. Games, saves and settings are kept"); } add(2, "Uninstall", "You can choose to keep your games and saves"); } add(3, "Close", "Make no changes");
  Rect a = frameUI(APP_NAME " Setup", t, false); int i = rows(S_SETUP, a, r, nullptr, 72); hints({{B_B, "Close"}, {B_A, "Choose"}}); if (ui.hit[B_B]) { quit(); return; } if (i < 0) return; int k = id[i];
  if (k == 3) quit(); else if (appOpen(s.root, s.old)) { message(APP_NAME " is open", "Close it first, then choose again."); return; }
  if (k < 2) { std::string e; bool was = had; auto old = s.old; if (!doInstall(e)) { message("That didn't work", e + " Nothing has been lost."); return; } setupLook(); s.done = true; sel[S_SETUP] = 0; s.title = std::string(APP_NAME " " APP_VERSION) + (k == 0 && was ? " is up to date" : was ? " has been reinstalled" : " is installed"); s.text = "Your games go in " + pstr(s.root / "roms") + ".";
#ifdef _WIN32
    if (!old.empty()) s.text += " Your old copy in " + pstr(old[0]) + " isn't needed any more.";
#endif
    steamStart(false); }
  if (k == 2) { int g = countFiles(s.root / "roms"); ask("Uninstall " APP_NAME "?", UNTEXT, {"Keep my games and saves", "Delete everything", "Cancel"}, [this, g](int q) {
      auto fin = [this](bool all) { doUninstall(all); setupLook(); setup.done = true; setup.uninstallOnly = false; sel[S_SETUP] = 0; steamStart(true); setup.title = APP_NAME " has been uninstalled"; setup.text = all ? "Its games, saves and settings have been deleted too." : "Your games are still in " + pstr(setup.root / "roms") + ", and your saves are ready if you install it again."; };
      if (q == 0) fin(false); if (q == 1) ask("Delete your games and saves?", fmt("This deletes %d file%s from the games folder, plus every save, save state and cheat. It can't be undone.", g, g == 1 ? "" : "s"), {"Cancel", "Delete everything"}, [fin](int z) { if (z == 1) fin(true); }); }); }
}
