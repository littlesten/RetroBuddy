#include "app.h"
#include <cmath>
#include <chrono>
bool App::init(int argc, char** argv) {
  char* b = SDL_GetBasePath(); base = b ? upath(b) : fs::current_path(); SDL_free(b); if (base.filename().empty()) base = base.parent_path(); exeDir = base;
  { std::error_code e; if (base.filename() == "app" && fs::exists(base / "version.txt", e)) base = base.parent_path(); }      // installed layout: the program is in app, games sit beside it
  if (auto d = SDL_getenv("RETROBUDDY_DATA")) data = upath(d); else { char* p = SDL_GetPrefPath("", APP_NAME); data = p ? upath(p) : base / "data"; SDL_free(p); }
  int upNews = 0; for (int i = 1; i < argc; i++) { std::string s = argv[i]; if (s == "--updated") upNews = 1; if (s == "--update-failed") upNews = 2; if (s == "--setup" || s == "--uninstall") { if (!ui.init(APP_NAME " Setup", SDL_getenv("GAMESCOPE_WAYLAND_DISPLAY") != nullptr)) return false; initSetup(s == "--uninstall"); return true; } }
  extern void markOpen(); markOpen(); std::error_code ec; for (auto s : {"saves", "states", "cheats", "core", "discs"}) fs::create_directories(data / s, ec);
  fs::create_directories(base / "roms", ec); fs::create_directories(base / "art", ec); fs::create_directories(base / "bios", ec); fs::create_directories(base / "downloads", ec); fs::remove_all(base / "downloads" / ".unpacking", ec); fs::remove_all(base / "downloads" / ".incoming", ec);
  loadConfig(); bool deck = SDL_getenv("SteamDeck") || SDL_getenv("SteamGamepadUI") || SDL_getenv("GAMESCOPE_WAYLAND_DISPLAY"); if (!ui.init(APP_NAME, fullscreen || deck)) { SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, APP_NAME, SDL_GetError(), nullptr); return false; }
  SDL_DisableScreenSaver(); SDL_AudioSpec w{}, g; w.freq = 48000; w.format = AUDIO_S16SYS; w.channels = 2; w.samples = 512; aud = SDL_OpenAudioDevice(nullptr, 0, &w, &g, 0); if (aud) SDL_PauseAudioDevice(aud, 0);
  loadLib(); loadInfo(); loadSeen(); scan(); fs::remove_all(data / "update", ec);
  if (upNews == 1) toast("Updated to " APP_NAME " " APP_VERSION); if (upNews == 2) message("The update didn't work", "You still have version " APP_VERSION ", and nothing has been lost. You can try again in Settings."); bool look = installedCopy() && !upNews;
#ifdef RB_TEST
  look = look && SDL_getenv("RB_FEED");
#endif
  if (look) checkUpdate(false); return true;
}
void App::frame(double dt) {
  ui.dt = (float)dt; ui.poll(); if (clickedHint >= 0) { ui.hit[clickedHint] = true; clickedHint = -1; }
  if (ui.keyHit[SDL_SCANCODE_F11] && !setup.on) { fullscreen = !fullscreen; SDL_SetWindowFullscreen(ui.win, fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0); saveConfig(); }
  if (!ui.dropped.empty() && !gb && !setup.on && !job.on && !scraper.on) { for (auto& f : ui.dropped) { std::error_code ec; std::string d = fs::is_directory(upath(f), ec) ? f : pstr(upath(f).parent_path()); if (std::find(folders.begin(), folders.end(), d) == folders.end()) folders.push_back(d); } saveConfig(); scan(); for (size_t i = 0; i < games.size(); i++) if (games[i].path == ui.dropped[0]) { open((int)i); break; } }
  if (ui.deck && deckNote && !noteShown && ui.keyNoPad && !ui.padSeen && st.back() == S_LIBRARY && dlg.empty() && !kp.on) {
    noteShown = true; ask("Open " APP_NAME " from Steam", "The Deck's controls are reaching the app as a keyboard and mouse, so L1, R1, L2, R2 and others won't work properly in games. Close this, then open " APP_NAME " from your Steam library. That works in Desktop Mode too.", {"OK", "Don't show this again"}, [this](int i) { if (i) { deckNote = false; saveConfig(); } });
  }
  artBudget = 2; Screen s = st.back(); ui.aside = WEB_BARS && webNow && s == S_BROWSER && web.on(); ui.begin(s == S_GAME ? 0x000000 : gb ? col::night : col::shell);
  ui.pointer(s == S_GAME && dlg.empty() && !kp.on);
  UI::BlockInput block(ui, !dlg.empty() || kp.on || job.on || scraper.on || upShow || kitShow); stepUpdate(); stepDownloads(dt); s = st.back(); if (fresh && !gb && !setup.on && st.back() == S_LIBRARY && dlg.empty() && !kp.on && !job.on && !scraper.on && !upShow && !kitShow && !intake.on) offerCovers();
  chipW = 0; chipTap = false;
  switch (s) {
    case S_LIBRARY: library(); if (!gb && st.back() == S_LIBRARY && dlg.empty() && !job.on && !scraper.on) watch(dt); break; case S_GAME: play(dt); if (gb && st.back() == S_GAME) drawGame(false); else if (gb) drawGame(true); break; case S_PAUSE: pause(); break; case S_STATES: states(); break; case S_CHEATS: cheatList(); break; case S_SEARCH: search(); break;
    case S_PROFILES: case S_PROFILE: profile(); break; case S_BUTTONS: buttons(); break; case S_SETTINGS: settings(); break; case S_FOLDER: folder(); break; case S_FIND: findScreen(); break; case S_SETUP: setupScreen(); break; case S_INFO: infoScreen(); break; case S_SETUP2: break; case S_BROWSER: browserScreen(); break; case S_DOWNLOADS: downloadsScreen(); break;
  }
  if (chipTap && dlg.empty() && !kp.on && s == st.back() && (s == S_LIBRARY || s == S_BROWSER || s == S_SETTINGS || s == S_PAUSE || s == S_INFO)) { sel[S_DOWNLOADS] = 0; go(S_DOWNLOADS); }
  block.release(); if (job.on) { stepJob(); if (job.on) drawJob(); } else if (scraper.on) { stepInfo(); if (scraper.on) drawInfo(); } else if (upShow) drawUpdate(); else if (kitShow) drawKit(); else if (kp.on) { if (kp.mode == 3) drawWebKeys(); else drawKeypad(); } else if (!dlg.empty()) drawDialog();
  if (toastT > 0) { toastT -= (float)dt; int a = (int)(std::min(1.f, toastT / .3f) * 235); if (a > 0) { std::string m = ui.fit(F_BODY, 20, toastMsg, st.back() == S_BROWSER ? ui.W - (ui.showPad() ? 780 : 420) - chipW : ui.W - 120); float w = ui.width(F_BODY, 20, m) + 40; float ty = (!gb && st.back() == S_LIBRARY) ? ui.H - 118 : st.back() == S_BROWSER ? ui.H - 53 : 16; float tx = st.back() == S_BROWSER && chipW > 0 ? chipW + 12 : 24; ui.round({tx, ty, w, 42}, 21, col::night, a); ui.text(F_BODY, 20, tx + 20, ty + 9, m, col::white, 0, a); } }
#ifdef RB_TEST
  extern void testShot(UI&); testShot(ui);
#endif
  if (ui.quit && !sureQuit && !setup.on && (dlBusy() || intake.on)) {      // closing now would lose what's on its way
    sureQuit = true;
#ifdef RB_TEST
    if (SDL_getenv("RB_ASKQUIT"))
#endif
    { ui.quit = false; ask("Close " APP_NAME "?", dlBusy() ? "Downloads that haven't finished will stop, and need starting again." : "A game is still being added. It stays in the downloads folder for next time.", {"Stay", "Close anyway"}, [this](int k) { if (k == 1) ui.quit = true; else sureQuit = false; }); dlg.back().cb = [this](int k) { if (k == 1) ui.quit = true; else sureQuit = false; }; }
  }
  if (ui.asideT && st.back() == S_BROWSER && webShown) sendBars();
  ui.end();
}
void App::run() {
  using C = std::chrono::steady_clock; auto last = C::now();
  while (!ui.quit) {
    auto n = C::now(); double dt = std::min(.1, std::chrono::duration<double>(n - last).count()); last = n;
#ifdef RB_TEST
    dt = 1 / 60.;
#endif
    frame(dt);
    double spent = std::chrono::duration<double>(C::now() - n).count(); if (spent < .004) SDL_Delay(4);   // in case the display doesn't pace us
  }
  upd.end(); kit.end(); intake.finish(); web.end(); if (scraper.on) { scraper.finish(); stepInfo(); } if (gb) closeGame(); if (job.on) { job.cancel = true; while (job.on) stepJob(); } if (!setup.on) saveConfig(); SDL_Quit();
}
int main(int argc, char** argv) { static App a; if (!a.init(argc, argv)) return 1; a.run(); return 0; }
