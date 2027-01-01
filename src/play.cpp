#include "app.h"
#include "bios.h"
#include "miniz.h"
#include <cstring>
#include <ctime>
#include <cmath>
static CoreOptions opts(const Profile& p) { CoreOptions o; o.look = p.look; o.region = p.region; o.sharp = p.sharp; o.bios = p.bios; o.analog = p.analog; o.quick = p.quick; return o; }
static bool outside(int con) { return con == C_PS1 || con == C_N64 || con == C_PS2 || con == C_GC || con == C_XBOX || con == C_NDS || con == C_PSP; } static bool onDisc(int con) { return con == C_PS1 || con == C_PS2 || con == C_GC || con == C_XBOX || con == C_PSP; }
extern const unsigned char CARD2[]; extern const unsigned long CARD2_N;
static void newCard2(const fs::path& p) { std::error_code e; if (fs::exists(p, e)) return; std::vector<u8> d(8650752); mz_ulong n = (mz_ulong)d.size(); if (mz_uncompress(d.data(), &n, CARD2, CARD2_N) == MZ_OK && n == d.size()) writeFile(p, d.data(), d.size()); }
// Which region a PlayStation 2 game is for: the disc says, and failing that its file name might
static char ps2Region(const fs::path& f) { char r = disc2Region(f); if (r) return r; std::string n = lower(pstr(f.filename())); auto has = [&](const char* s) { return n.find(s) != n.npos; }; return has("europe") || has("(uk") || has("pal") || has("(e)") || has("australia") ? 'E' : has("usa") || has("(us") || has("ntsc-u") || has("(u)") ? 'A' : has("japan") || has("(j)") || has("ntsc-j") ? 'J' : 0; }
// Beetle PSX wants a .cue for a bare .bin, and a list for several discs. They're made on the spot, in the app's own data folder.
static std::string discPath(const fs::path& game, const fs::path& dir, int con) {
  auto one = [&](const fs::path& p, int n) { if (con != C_PS1 && (con != C_PS2 || discFile(p).sector != 2352)) return p; DiscFile d = discFile(p); std::string e = extOf(p); if (e != ".bin" && e != ".img" && e != ".iso") return p; fs::path c = dir / upath(con == C_PS1 ? fmt("disc%d.cue", n) : stemOf(p) + ".cue"); std::string t = "FILE \"" + pstr(p) + "\" BINARY\n  TRACK 01 " + (d.sector == 2048 ? "MODE1/2048" : "MODE2/2352") + "\n    INDEX 01 00:00:00\n"; writeFile(c, t.data(), t.size()); return c; };
  if (con == C_PSP) return pstr(game); auto v = discSet(game); if (v.size() < 2) return pstr(one(game, 1)); std::string l; int n = 1; for (auto& p : v) l += pstr(one(p, n++)) + "\n"; fs::path m = dir / upath(con == C_PS1 ? std::string("discs.m3u") : stemOf(game) + ".m3u");      /* the PlayStation 2 core names its memory cards after the file */ writeFile(m, l.data(), l.size()); return pstr(m);
}
// Bigger consoles have bigger states, so rewind keeps fewer of them
void App::startRewind() { if (gb->heavy()) { scratch.clear(); rew.reset(0, 0); rewCap = 0; rewEvery = 30; return; } rewEvery = cur->con == C_N64 || cur->con == C_NDS ? 30 : gb->big() ? 12 : 2; size_t n = gb->stateSize(); if (gb->big()) { gb->saveState(scratch.data()); n = gb->stateUsed(scratch.data()) + (512 << 10); n = std::min(n, gb->stateSize()); } rewCap = n; rew.reset(n, REWIND_SECS[P().rewind] * 60 / rewEvery); }
void App::applyProfile() { if (gb) gb->setOptions(opts(P())); }
void App::open(int idx, bool sure) {
  Game& g = games[idx];
  if (!CONSOLES[g.con].playable) {
    if (g.con == C_SWITCH || g.con == C_WII) message(std::string(CONSOLES[g.con].name) + " game", std::string("This was recognised as a ") + CONSOLES[g.con].name + " game, but " APP_NAME " doesn't run that console.");
    else message(std::string(CONSOLES[g.con].name) + " isn't ready yet", "This game was recognised, but this version of " APP_NAME " plays Game Boy, Game Boy Color, Game Boy Advance, Mega Drive, PlayStation, PlayStation 2, Nintendo 64, GameCube, Xbox, Nintendo DS and PSP games.");
    return;
  }
  startLog(g); struct Shut { App& a; ~Shut() { if (!a.gb) gameLog.close(); } } shut{*this};      // stays open only if the game starts
  std::vector<u8> rom; std::string err; std::unique_ptr<Core> n; u32 crc;
  OutsidePaths where{pstr(exeDir / "cores"), pstr(base / "bios"), pstr(data / "core"), pstr(data / "discs"), ""};
  if (onDisc(g.con)) {
    fs::path f = upath(g.path); std::error_code e; if (!fs::is_regular_file(f, e)) { message("Can't open this game", "The game file couldn't be found. It may have been moved."); return; } crc = discId(f);
    if (g.con == C_PS2) {
      const fs::path sys = data / "core" / "ps2"; auto all = findBios(base / "bios"); all.erase(std::remove_if(all.begin(), all.end(), [](const Bios& b) { return b.kind != BIOS_PS2; }), all.end()); if (all.empty()) { gameLog.line("No PlayStation 2 BIOS found"); message("PlayStation 2 games need a BIOS", "It's a file from inside the console, so it can't come with " APP_NAME ". Put a copy from your own PlayStation 2 in " + pstr(base / "bios") + ". Any name is fine, and a zip works too."); return; }
      const char want = ps2Region(f); where.bios = readyBios2(all, want, sys / "pcsx2" / "bios"); where.system = pstr(sys); where.saves = pstr(sys / "saves"); fs::create_directories(sys / "saves", e); if (where.bios.empty()) { message("Can't use the BIOS", "It was found but couldn't be copied into place. The disk may be full."); return; } gameLog.line("BIOS: " + where.bios.substr(4, 5) + fmt(", %d found, disc region %c", (int)all.size(), want ? want : '?'));
    }
    if (g.con == C_PS1 && prof[C_PS1].bios) { const fs::path b1 = data / "core" / "ps1bios"; if (readyBios1(findBios(base / "bios"), b1)) where.system = pstr(b1); else gameLog.line("No PlayStation BIOS found, using the built-in one"); }
    if (g.con == C_XBOX) {
      const fs::path sys = data / "core" / "xbox"; auto all = findBios(base / "bios"); int no = readyXbox(all, sys / "xemu"); where.system = where.saves = pstr(sys); bool bad = false; for (auto& b : all) if (b.kind == BIOS_XBOOT) bad = b.bad;
      if (no) { static const char* NEED[] = {"", "the boot ROM (512 bytes) is missing", "the main BIOS is missing", "neither is there yet", "they couldn't be copied into place, so the disk may be full"}; gameLog.line(std::string("Xbox files: ") + NEED[no]); message("Xbox games need two files from an Xbox", std::string("They can't come with " APP_NAME ". It needs the boot ROM and a modified or developer main BIOS, and ") + NEED[no] + ". Put them in " + pstr(base / "bios") + ". Any names are fine, and a zip works too."); return; } if (bad) gameLog.line("The boot ROM doesn't end as it should, so it may be a bad copy");
    }
    if (g.con == C_PSP) { where.system = where.cores; where.saves = pstr(data / "core" / "psp"); fs::create_directories(data / "core" / "psp", e); }
    if (g.con == C_GC) { where.system = where.cores; where.saves = pstr(data / "core" / "gamecube"); fs::create_directories(data / "core" / "gamecube", e); }
    n = g.con == C_PS1 && prof[g.con].own ? makePs1(where) : makeOutside(g.con, where, err); if (!n) { message("Can't run this game", err); return; } n->setOptions(opts(prof[g.con])); const std::string disc = discPath(f, data / "discs", g.con); if (g.con == C_PS2) newCard2(data / "core" / "ps2" / "saves" / upath(stemOf(upath(disc)) + ".ps2")); if (n->heavy()) { ui.begin(0x000000); cur = &g; wat.spin = .4; drawWait(Core::STARTING); cur = nullptr; ui.end(); } if (!n->loadFile(disc, err)) { message("Can't run this game", err); return; }
  } else {
    if (!loadGame(upath(g.path), rom, err)) { message("Can't open this game", err); return; }
    if (g.con == C_N64 && !sure && !n64Whole(rom)) { ask("This game file may be damaged", "Its contents don't match its own checksum. That's normal for some modified games, but a file that didn't copy fully can freeze " APP_NAME ".", {"Go back", "Play it anyway"}, [=](int k) { if (k == 1 && idx < (int)games.size()) open(idx, true); }); return; }
    if (g.con == C_NDS) { if (rom.size() > 0x12 && rom[0x12] == 3) { message("This is a DSi game", "It was made only for the DSi, and " APP_NAME " plays games for the original DS. Games that work on both are fine."); return; } { auto w = [&](size_t i) { return i + 4 <= rom.size() ? rom[i] | rom[i + 1] << 8 | rom[i + 2] << 16 | (u32)rom[i + 3] << 24 : 0u; }; const u32 at = w(0x20); if (at >= 0x4000 && memcmp(&rom[12], "####", 4) && !(w(at) == 0xE7FFDEFF && w(at + 16) != 0xE7FFDEFF)) { gameLog.line("The game file is still encrypted"); message("This game file is still encrypted", "Part of it is scrambled, as it is on the cartridge, and " APP_NAME " can't unscramble it. Most copying tools have a setting to save a decrypted copy. Make one of those and it should work."); return; } } std::error_code e; where.system = where.saves = pstr(data / "core" / "ds"); fs::create_directories(data / "core" / "ds", e); }
    n = outside(g.con) ? makeOutside(g.con, where, err) : g.con == C_GBA ? makeGba() : g.con == C_MD ? makeMegaDrive() : makeGameBoy(); if (!n) { message("Can't run this game", err); return; } n->setOptions(opts(prof[g.con])); crc = (u32)mz_crc32(MZ_CRC32_INIT, rom.data(), rom.size()); if (!n->load(rom, err)) { message("Can't run this game", err); return; }
  }
  ownCore = g.con == C_PS1 && prof[g.con].own;      // its states are its own; memory cards are shared
  n->setLog([](const std::string& t) { gameLog.core(t); }); gb = std::move(n); cur = &g; curIdx = idx; g.crc = crc; applyProfile(); texW = 0;
  std::vector<u8> sv; bool have = readFile(savPath(), sv, 64 << 20); if (!have && !gb->heavy()) for (auto e : {".sav", ".srm", ".dsv", ".mcr", ".mcd"}) if (!have) have = readFile(upath(g.path).parent_path() / upath(stemOf(upath(g.path)) + e), sv, 64 << 20);   // picks up a save from another emulator
  if (have && !sv.empty()) gb->loadSave(sv); gameLog.line(fmt("Started. Game ID %08X, %s, %.2f frames a second", crc, have ? "in-game save found" : "no in-game save yet", gb->fps())); if (gb->discs() > 1) gameLog.line(fmt("%d discs", gb->discs())); wat = Watch();
  gameScreens = -1; lowerUp = false; pen = Stylus(); if (g.con == C_NDS) for (auto& l : readLines(layoutPath())) if (l.size() == 1 && l[0] >= '0' && l[0] <= '2') gameScreens = l[0] - '0';
  cheats.attach(gb.get(), g.con); cheats.load(cheatPath());
  if (!gb->heavy()) scratch.assign(gb->stateSize(), 0); startRewind();
  bool res = false;
  std::error_code e1, e2; auto ts = fs::last_write_time(statePath(-1), e1), tv = fs::last_write_time(savPath(), e2);   // never resume over a newer in-game save
  if (P().resume && !e1 && (e2 || ts >= tv)) { auto clk = gb->clock(); res = loadState(-1, true); if (res) gb->setClock(clk); startRewind(); }
  gb->sramDirty = false; speed = SPEED_1X; fastLock = false; emuAcc = playAcc = sinceSave = sinceAuto = 0; frames = 0; if (aud) SDL_ClearQueuedAudio(aud);
  g.last = time(nullptr); saveLib(); st = {S_LIBRARY}; go(S_GAME); resume(); if (outside(g.con)) { toast(ui.showPad() ? "Pause menu: back button L4, or hold View and press Menu" : "Press Esc for the pause menu"); toastT = 6; } else toast(res ? "Carrying on from where you left off" : g.name);
  if (res && !gb->heavy()) { std::vector<u8> t(gb->stateSize()); gb->saveState(t.data()); gb->muted = true; gb->runFrame(); gb->muted = false; gb->loadState(t.data()); gb->sramDirty = false; }
}
void App::closeGame() {
  if (!gb) return; logPlay(); writeSav(); saveState(-1); cheats.save(cheatPath()); std::string lastPlayed = cur->path; if (aud) SDL_ClearQueuedAudio(aud);
  cheats.attach(nullptr, C_NONE); gb.reset(); gameLog.close(); cur = nullptr; curIdx = -1; saveLib(); std::string was = lastPlayed; buildView(); st = {S_LIBRARY}; for (size_t i = 0; i < view.size(); i++) if (games[view[i]].path == was) sel[S_LIBRARY] = (int)i; ui.eat();
}
void App::resume() { ui.eat(); for (int a = 0; a < A_N; a++) suppress[a] = true; }
bool App::act(int a) { int p = P().pad[a], k = P().key[a]; const bool* now = cur->con == C_N64 || gb->heavy() || (cur->con == C_PS1 && P().analog) ? ui.flat : ui.down; bool d = (p >= 0 && now[p]) || (k > 0 && ui.key[k]); if (suppress[a]) { if (!d) suppress[a] = false; return false; } return d; }
void App::pushRewind() { if (!REWIND_SECS[P().rewind] || gb->heavy()) return; gb->saveState(scratch.data()); if (gb->stateUsed(scratch.data()) > rewCap) { startRewind(); return; } rew.push(scratch.data(), rewCap); }
void App::play(double dt) {
  bool now[A_N], hit[A_N]; const bool gbLike = cur->con == C_GB || cur->con == C_GBC; const int qs = gbLike ? B_R1 : B_R2, ql = gbLike ? B_L1 : B_L2; bool combo = ui.down[B_VIEW] && (ui.down[qs] || ui.down[ql]);      // consoles that use L1 and R1 themselves quick save with the triggers
  for (int a = 0; a < A_N; a++) { now[a] = act(a); if (!actUsed(cur->con, a) || (combo && a >= A_FAST && a <= A_QLOAD && (P().pad[a] == qs || P().pad[a] == ql))) now[a] = false; hit[a] = now[a] && !prevAct[a]; prevAct[a] = now[a]; }
  const bool full = outside(cur->con);      // every button belongs to the game, so View + a shoulder button does the extras
  if (full && ui.down[B_VIEW]) { if (ui.hit[B_R1]) { hit[A_FASTLOCK] = true; } if (ui.down[B_L1]) now[A_REWIND] = true; for (int a = 0; a < A_N; a++) for (int b : {B_L1, B_R1, B_L2, B_R2}) if (P().pad[a] == b) now[a] = a == A_REWIND && now[a]; if (ui.down[B_L1] || ui.down[B_R1] || ui.down[B_L2] || ui.down[B_R2] || ui.down[B_START]) viewUsed = true; } if (!ui.down[B_VIEW]) viewUsed = false; if (viewUsed) now[A_SELECT] = now[A_START] = false;
  // the back buttons do the extras on every console, unless they've been given another job
  auto spare = [&](int b) { for (int a = 0; a < A_N; a++) if (actUsed(cur->con, a) && P().pad[a] == b) return false; return true; };
  if (spare(B_P2) && ui.hit[B_P2]) hit[A_MENU] = true; if (spare(B_P1) && ui.hit[B_P1]) hit[A_FASTLOCK] = true; if (spare(B_P4) && ui.down[B_P4]) now[A_REWIND] = true; if (spare(B_P3) && ui.hit[B_P3]) hit[A_QSAVE] = true;
  if (ui.quit) return;
  if (hit[A_MENU] || (ui.down[B_VIEW] && ui.hit[B_START] && !ui.down[B_A] && !ui.down[B_B])) { rewinding = false; if (aud) SDL_ClearQueuedAudio(aud); sel[S_PAUSE] = 0; go(S_PAUSE); gameLog.line("Pause menu opened"); snapshot(""); if (gb->heavy()) writeSav(); else if (gb->big()) { writeSav(); saveState(-1); } return; }
  if (hit[A_QSAVE] || (ui.down[B_VIEW] && ui.hit[qs])) { if (saveState(0)) toast("Quick saved"); }
  if (hit[A_QLOAD] || (ui.down[B_VIEW] && ui.hit[ql])) { if (loadState(0)) toast("Quick loaded"); }
  if (gb->realTime()) { if (hit[A_FASTLOCK] || hit[A_FAST]) toast(std::string(CONSOLES[cur->con].name) + " games can't be sped up"); hit[A_FASTLOCK] = now[A_FAST] = now[A_SLOW] = false; speed = SPEED_1X; }
  if (hit[A_FASTLOCK]) { fastLock = !fastLock; toast(fastLock ? std::string("Fast-forward on: ") + SPEED_NAMES[P().fast] : "Fast-forward off"); }
  u32 keys = 0; static const int MAP[18] = {A_RIGHT, A_LEFT, A_UP, A_DOWN, A_A, A_B, A_SELECT, A_START, A_L, A_R, A_C, A_X, A_Y, A_Z, A_L2, A_R2, A_L3, A_R3}; for (int i = 0; i < 18; i++) if (now[MAP[i]]) keys |= 1 << i;
  if (full) { s16 st4[4]; for (int k = 0; k < 2; k++) { float x = ui.axis[k * 2], y = ui.axis[k * 2 + 1], m = std::hypot(x, y), dead = 3800; float z = m <= dead ? 0 : std::min(32767.f, (m - dead) / (32000 - dead) * 32767) / m; st4[k * 2] = (s16)(x * z); st4[k * 2 + 1] = (s16)(y * z); } gb->setSticks(st4); if (gb->heavy()) { bool off = ui.down[B_VIEW]; const int tl = cur->con == C_XBOX ? A_L2 : A_L, tr = cur->con == C_XBOX ? A_R2 : A_R; gb->setTriggers(off || P().pad[tl] != B_L2 ? 0 : ui.trig[0], off || P().pad[tr] != B_R2 ? 0 : ui.trig[1]); } }
  if (cur->con == C_NDS && touchPlay(now, hit, dt)) keys &= ~(1u << K_R2);
  gb->setKeys(keys); playAcc += dt; if (playAcc >= 1) { cur->played += (u32)playAcc; playAcc -= (u32)playAcc; }
  rewinding = now[A_REWIND] && REWIND_SECS[P().rewind] && !gb->heavy();
  if (rewinding) {
    rewAcc += dt * 120 / rewEvery; bool any = false; while (rewAcc >= 1) { rewAcc -= 1; if (rew.pop(scratch.data(), rewCap)) any = true; }      // 60 steps of 2 frames a second: runs back at double speed
    if (any) { gb->loadState(scratch.data()); gb->muted = true; gb->runFrame(); gb->muted = false; gb->loadState(scratch.data()); gb->sramDirty = true; gb->audio.clear(); frames = 0; }
    emuAcc = 0; if (aud) SDL_ClearQueuedAudio(aud); return;
  }
  int sp = now[A_SLOW] ? P().slow : (now[A_FAST] || fastLock) ? P().fast : speed; double f = SPEEDS[sp]; bool flat = f == 0; Uint32 t0 = SDL_GetTicks(); int n;
  if (flat) { n = 1000; f = 1; emuAcc = 0; } else { emuAcc += dt * f * gb->fps(); n = std::min((int)emuAcc, 40); emuAcc -= (int)emuAcc; }
  double q = aud ? SDL_GetQueuedAudioSize(aud) / 4.0 : 0; gb->setSampleRate(48000.0 / f * (1 + std::max(-.006, std::min(.006, (2600 - q) / 2600 * .006)))); gb->muted = flat || P().volume == 0; Uint64 c0 = SDL_GetPerformanceCounter(); int ran = 0;
  // Nothing to see or hear while a game loads, so run as fast as the machine allows until there is
  hurrying = (P().hurry || gb->heavy()) && !gb->realTime() && f == 1 && !flat && gb->waiting(); if (hurrying) n = 40;
  for (int i = 0; i < n; i++) { size_t had = gb->audio.size(); if (hurrying && !gb->waiting()) { emuAcc = 0; break; } cheats.apply(); gb->runFrame(); ran++; cheats.apply(); if (hurrying && gb->waiting() && q > 2400) gb->audio.resize(had); if (++frames % rewEvery == 0) pushRewind(); if (SDL_GetTicks() - t0 > (flat || hurrying ? 12u : 60u)) break; }
  gb->muted = false; for (size_t i = 0; i < gb->audio.size(); i += 16) wat.peak = std::max(wat.peak, std::abs((int)gb->audio[i])); watchGame(dt, ran, (double)(SDL_GetPerformanceCounter() - c0) * 1000 / (double)SDL_GetPerformanceFrequency(), f == 1 && !flat && !hurrying);
  if (gb->waiting()) { wat.darkT += dt; wat.darkN += ran; } else if (wat.darkN) { double c = (wat.darkN + ran) / gb->fps(); if (c > 2) gameLog.line(fmt("Loading: %.1f s of console time, done in %.1f s", c, wat.darkT + dt)); wat.darkN = 0; wat.darkT = 0; }
  if (aud) { double v = P().volume / 10.0; v *= v; if (f > 1) v *= .6; for (auto& x : gb->audio) x = (s16)(x * v); if (q < 7200) { if (q == 0) { static const s16 z[2 * 1600] = {}; SDL_QueueAudio(aud, z, sizeof z); } SDL_QueueAudio(aud, gb->audio.data(), (Uint32)gb->audio.size() * 2); } }
  gb->audio.clear();
  sinceSave += dt; if (gb->sramDirty && sinceSave > 2) { sinceSave = 0; writeSav(); }
  sinceAuto += dt; if (sinceAuto > 60) { sinceAuto = 0; writeSav(); if (!gb->big()) saveState(-1); saveLib(); }
}
// ---- the game's log
fs::path App::logPath(const Game& g) const { const char* c = consoleFolder(g.con); std::string n = stemOf(upath(g.path)); if (g.con == C_PSP && lower(n) == "eboot") { n = g.name; for (char& x : n) if (strchr("<>:\"/\\|?*", x)) x = '_'; } while (!n.empty() && (n.back() == '.' || n.back() == ' ')) n.pop_back(); return base / "logs" / upath(c ? c : CONSOLES[g.con].name) / upath(n.empty() ? "Game" : n) / "logs.txt"; }
std::string App::settingsLine(int con) const {
  const Profile& p = prof[con]; static const char* RG[] = {"automatic", "Europe", "America", "Japan"}; std::string s = fmt("Settings: rewind %d s, resume %s, smoothing %s", REWIND_SECS[p.rewind], p.resume ? "on" : "off", p.smooth ? "on" : "off");
  if (con == C_PS1) s += fmt(", core %s, sticks %s, disc speed %s, BIOS %s", p.own ? "Ours (early)" : "Beetle PSX", p.analog ? "on" : "off", p.quick ? "faster" : "original", p.bios ? "your own" : "built in"); if (con == C_XBOX) s += p.quick ? ", start-up animation skipped" : ""; if (con == C_PS2 || con == C_GC) s += p.quick ? ", disc speed faster" : ", disc speed original"; if (con == C_NDS) { static const char* LY[] = {"side by side", "stacked", "one at a time"}; s += std::string(", screens ") + LY[p.screens]; } if (outside(con)) s += fmt(", 3D detail %dx", 1 << p.sharp); if (con == C_PS1 || con == C_MD) s += fmt(", region %s", RG[p.region & 3]); return s;
}
void App::startLog(const Game& g) {
  gameLog.open(logPath(g)); std::error_code e; fs::path p = upath(g.path); u64 z = fs::file_size(p, e); if (e) z = 0;
#ifdef _WIN32
  const char* os = "Windows";
#else
  const char* os = ui.deck ? "Steam Deck" : "Linux";
#endif
  gameLog.line(fmt(APP_NAME " %s on %s", APP_VERSION, os)); gameLog.line("Game: " + pstr(p.filename()) + fmt(" (%s, %llu bytes)", CONSOLES[g.con].name, (unsigned long long)z)); auto set = onDisc(g.con) ? discSet(p) : std::vector<fs::path>(); for (size_t i = 1; i < set.size(); i++) gameLog.line("Also: " + pstr(set[i].filename())); gameLog.line(settingsLine(g.con));
}
void App::snapshot(const std::string& why) { if (wat.shots >= 12) return; std::string r = gb->report(); if (r.empty()) { if (!why.empty()) gameLog.line(why); return; } wat.shots++; gameLog.line((why.empty() ? "" : why + "\n") + r); }
void App::logPlay() { if (wat.frames) gameLog.line(fmt("Played %.0f s. Each frame took %.1f ms on average, and has to stay under %.1f ms for full speed.", wat.secs, wat.busy / wat.frames, 1000 / gb->fps())); }
// Looks for the picture going blank or stopping, and for the game running slowly
void App::watchGame(double dt, int n, double ms, bool normal) {
  Watch& w = wat; w.secs += dt; w.busy += ms; w.frames += n; if (normal) { w.slowT += dt; w.slowN += n; w.want += dt * gb->fps(); if (w.slowT >= 10) { double k = w.slowN / w.want; if (k < .95 && w.slowLines < 30) { w.slowLines++; gameLog.line(fmt("Running slowly: %.0f%% of full speed over the last 10 seconds", k * 100)); } w.slowT = w.want = 0; w.slowN = 0; } } else { w.slowT = w.want = 0; w.slowN = 0; }
  if ((w.t += dt) < .5) return; double gone = w.t; w.t = 0; int pw, ph; const u32* p = gb->picture(pw, ph); if (pw < 8 || ph < 8) return; u32 h = 2166136261u, first = p[(size_t)(ph / 16) * pw + pw / 16] & 0xF8F8F8; bool one = true; for (int y = ph / 16; y < ph; y += 3) for (int x = pw / 16; x < pw - pw / 16; x += 3) { u32 c = p[(size_t)y * pw + x]; h = (h ^ c) * 16777619; one &= (c & 0xF8F8F8) == first; }
  static const double AT[3] = {5, 20, 60}; const char* snd = w.peak > 200 ? "with sound" : "silent";
  if (one) { w.blank += gone; if (w.said < 3 && w.blank >= AT[w.said]) { w.said++; snapshot(fmt("The picture has been one plain colour (%06X) for %.0f seconds, %s", first, w.blank, snd)); w.peak = 0; } } else { if (w.said) gameLog.line(fmt("The picture came back after %.0f seconds", w.blank)); w.blank = 0; w.said = 0; }
  if (h == w.was && !one) { w.still += gone; if (w.still >= 30 && !w.stillSaid) { w.stillSaid = 1; snapshot(fmt("The picture hasn't changed for 30 seconds, %s. That's normal on some menus.", snd)); } } else { w.still = 0; w.stillSaid = 0; } w.was = h; if (!w.said && !w.stillSaid && w.still + w.blank == 0) w.peak = 0;
}
// Shown while there's no picture yet: a turning disc, and what's being loaded
void App::drawWait(int what) {
  const double T = wat.spin; auto dot = [&](float x, float y, float r, u32 c, int a = 255) { ui.round({x - r, y - r, r * 2, r * 2}, r, c, a); }; std::string dots(1 + (int)(T * 2.5) % 3, '.');
  if (what != Core::STARTING) { std::string t = "Loading"; float tw = ui.width(F_BODY, 20, t + "..."), x = ui.W - tw - 88, y = ui.H - 60; ui.round({x, y, tw + 64, 38}, 19, col::night, 225); for (int k = 0; k < 6; k++) { double a = T * 5 - k * .55; dot(x + 24 + 9 * (float)std::cos(a), y + 19 + 9 * (float)std::sin(a), 3, col::white, 255 - k * 40); } ui.text(F_BODY, 20, x + 48, y + 7, t + dots, col::white); return; }
  float cx = ui.W / 2, cy = ui.H / 2 - 60; dot(cx, cy, 78, 0x2C2A3E); dot(cx, cy, 74, 0xC9C6DB); dot(cx, cy, 60, 0xB5B1CC); dot(cx, cy, 58, 0xC9C6DB); dot(cx, cy, 42, 0xB5B1CC); dot(cx, cy, 40, 0xC9C6DB);
  for (int side = 0; side < 2; side++) for (int k = 0; k < 9; k++) { double a = T * 3 + side * 3.14159265 + k * .09; for (int q = 0; q < 4; q++) dot(cx + (float)std::cos(a) * (34 + q * 11), cy + (float)std::sin(a) * (34 + q * 11), 5, col::white, 70 + k * 12); }
  dot(cx, cy, 24, 0x8F8AAE); dot(cx, cy, 11, 0x000000); ui.text(F_HEAD, 34, cx, cy + 108, "Loading", col::white, 1); ui.text(F_BODY, 20, cx, cy + 156, ui.fit(F_BODY, 20, cur->name, ui.W - 160), 0xB5B1CC, 1);
  float w = 220, x = cx - w / 2, y = cy + 204; ui.round({x, y, w, 6}, 3, 0x2C2A3E); double p = std::fmod(T * .8, 1.0); float a = (float)std::max(0.0, p * 1.4 - .4) * w, b = (float)std::min(1.0, p * 1.4) * w; if (b - a > 6) ui.round({x + a, y, b - a, 6}, 3, col::white);
}
// Where a DS game's screens go. One with no width isn't being shown.
void App::dsScreens(Rect& t, Rect& b) {
  const int l = dsLayout(); const float gap = l == 2 ? 0 : 8, cols = l == 0 ? 2 : 1, rows = l == 1 ? 2 : 1, aw = ui.W - (cols - 1) * gap, ah = ui.H - (rows - 1) * gap; float k = std::min(aw / (256 * cols), ah / (192 * rows)); if (P().size == 0 && k * ui.S >= 1) k = std::floor(k * ui.S) / ui.S; float w = 256 * k, h = 192 * k; if (P().size == 2) { w = aw / cols; h = ah / rows; }
  auto snap = [&](float v) { return std::round(v * ui.S) / ui.S; }; t = {snap((ui.W - w * cols - gap * (cols - 1)) / 2), snap((ui.H - h * rows - gap * (rows - 1)) / 2), w, h}; b = t; if (l == 0) b.x = snap(t.x + w + gap); if (l == 1) b.y = snap(t.y + h + gap); if (l == 2) (lowerUp ? t : b) = {0, 0, 0, 0};
}
// The lower screen, touched with a finger, the mouse, or a pointer moved by the right stick. True if the touch button isn't the game's to see.
bool App::touchPlay(const bool* now, const bool* hit, double dt) {
  if (hit[A_R3]) { if (dsLayout() == 2) lowerUp = !lowerUp; else toast("Both screens are showing. Change that in the pause menu"); } if (hit[A_R2] && dsLayout() == 2 && !lowerUp) lowerUp = true;
  Rect t, b; dsScreens(t, b); if (b.w <= 0) { pen.drag = false; pen.tap = pen.seen = 0; gb->setTouch(false, 0, 0); return true; }
  auto in = [](float v) { return std::max(0.f, std::min(1.f, v)); }; if (ui.click && b.has(ui.mx, ui.my)) { pen.drag = true; pen.tap = .07f; } if (pen.drag || pen.tap > 0) { pen.x = in((ui.mx - b.x) / b.w); pen.y = in((ui.my - b.y) / b.h); pen.seen = 0; if (!ui.mheld && !ui.click && pen.tap <= 0) pen.drag = false; } pen.tap = std::max(0.f, pen.tap - (float)dt); if (ui.mouse && (ui.mx != pen.mx || ui.my != pen.my) && !pen.drag && b.has(ui.mx, ui.my)) { pen.x = in((ui.mx - b.x) / b.w); pen.y = in((ui.my - b.y) / b.h); pen.seen = 0; } pen.mx = ui.mx; pen.my = ui.my;      // so the touch button works wherever the mouse or trackpad has taken the pointer
  float x = ui.axis[2] / 32767.f, y = ui.axis[3] / 32767.f, m = std::hypot(x, y); if (m > .15f) { float v = std::min(1.f, (m - .15f) / .8f); v = v * v * 1.5f * (float)dt / m; pen.x = in(pen.x + x * v); pen.y = in(pen.y + y * v * 4 / 3); pen.seen = 3; } if (now[A_R2]) pen.seen = 3; pen.seen = std::max(0.f, pen.seen - (float)dt);
  gb->setTouch(pen.drag || now[A_R2], pen.x, pen.y); return true;
}
void App::drawGame(bool dim) {
  int pw, ph; const u32* pic = gb->picture(pw, ph); if (pw != texW || ph != texH || !tex) { if (tex) SDL_DestroyTexture(tex); tex = SDL_CreateTexture(ui.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, pw, ph); texW = pw; texH = ph; bigK = 0; if (big) { SDL_DestroyTexture(big); big = nullptr; } }
  SDL_UpdateTexture(tex, nullptr, pic, pw * 4);
  if (cur->con == C_NDS) {
    Rect q[2]; dsScreens(q[0], q[1]); const float w0 = std::max(q[0].w, q[1].w); SDL_Texture* from = tex; int m = 1; const bool even = std::fabs(std::round(w0 * ui.S / pw) - w0 * ui.S / pw) < .01f && w0 * ui.S >= pw; SDL_SetTextureScaleMode(tex, P().smooth ? SDL_ScaleModeLinear : SDL_ScaleModeNearest);
    if (!P().smooth && !even) { m = std::max(1, std::min(8, (int)std::ceil(w0 * ui.S / pw))); if (m != bigK) { if (big) SDL_DestroyTexture(big); big = SDL_CreateTexture(ui.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, pw * m, ph * m); if (big) SDL_SetTextureScaleMode(big, SDL_ScaleModeLinear); bigK = m; } if (big) { SDL_SetRenderTarget(ui.ren, big); SDL_RenderCopy(ui.ren, tex, nullptr, nullptr); SDL_SetRenderTarget(ui.ren, nullptr); from = big; } else m = 1; }
    for (int i = 0; i < 2; i++) if (q[i].w > 0) { SDL_Rect s{0, i * ph / 2 * m, pw * m, ph / 2 * m}; SDL_FRect d = ui.px(q[i]); SDL_RenderCopyF(ui.ren, from, &s, &d); }
    if (!dim && pen.seen > 0 && q[1].w > 0) { float x = q[1].x + pen.x * q[1].w, y = q[1].y + pen.y * q[1].h; int a = (int)(std::min(1.f, pen.seen) * 255); bool on = prevAct[A_R2]; ui.round({x - 13, y - 13, 26, 26}, 13, col::night, a * 3 / 4); ui.round({x - 10, y - 10, 20, 20}, 10, on ? col::berry : col::white, a); if (!on) ui.round({x - 4, y - 4, 8, 8}, 4, col::berry, a); }
  } else {
  float h = ph, w = h * gb->aspect(), k = std::min(ui.W / w, ui.H / h); bool square = std::fabs(w - pw) < .5f; if (P().size == 0 && k * ui.S >= 1) k = std::floor(k * ui.S) / ui.S;
  Rect r{0, 0, w * k, h * k}; if (P().size == 2) r = {0, 0, ui.W, ui.H}; r.x = (ui.W - r.w) / 2; r.y = (ui.H - r.h) / 2; r.x = std::round(r.x * ui.S) / ui.S; r.y = std::round(r.y * ui.S) / ui.S;
  if (P().smooth || (P().size == 0 && square)) { SDL_SetTextureScaleMode(tex, P().smooth ? SDL_ScaleModeLinear : SDL_ScaleModeNearest); ui.image(tex, r); }
  else {    // enlarge by a whole number first, then fit: keeps pixels crisp and even
    int m = std::max(1, std::min(10, (int)std::ceil(r.w * ui.S / pw))); if (m != bigK) { if (big) SDL_DestroyTexture(big); big = SDL_CreateTexture(ui.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, pw * m, ph * m); if (big) SDL_SetTextureScaleMode(big, SDL_ScaleModeLinear); bigK = m; }
    SDL_SetTextureScaleMode(tex, SDL_ScaleModeNearest); if (big) { SDL_SetRenderTarget(ui.ren, big); SDL_RenderCopy(ui.ren, tex, nullptr, nullptr); SDL_SetRenderTarget(ui.ren, nullptr); ui.image(big, r); } else ui.image(tex, r);
  }
  }
  if (dim) { ui.rect({0, 0, ui.W, ui.H}, col::night, 190); return; }
  { int w = gb->waiting(); wat.spin += ui.dt; wat.dark = w ? wat.dark + ui.dt : 0; if (w == Core::STARTING || (w && wat.dark > .5)) drawWait(w); }
  std::string b; if (rewinding) b = rew.steps() ? fmt("Rewinding  %d s left", (int)(rew.steps() * rewEvery / 60)) : "Start of the rewind history"; else { int sp = prevAct[A_SLOW] ? P().slow : (prevAct[A_FAST] || fastLock) ? P().fast : speed; if (sp != SPEED_1X) b = sp == SPEED_N - 1 ? "Max speed" : SPEED_NAMES[sp]; }
  if (!b.empty()) { float tw = ui.width(F_BODY, 20, b); ui.round({ui.W - tw - 48, 16, tw + 32, 38}, 19, rewinding ? col::berry : col::night, 225); ui.text(F_BODY, 20, ui.W - tw - 32, 23, b, col::white); }
}
