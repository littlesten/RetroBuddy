// Updates. A small text file online says what the newest version is, and where each installer is with its size and checksum:
//   version=0.12.0
//   note=What's new, in a sentence
//   deck=<address> <bytes> <sha256>
//   windows=<address> <bytes> <sha256>
// The app reads it, fetches the installer, checks it, then hands over to it. The installer does the swap without asking anything (RB_UPDATE is set) and opens the app again.
#include "app.h"
#include "net.h"
#include "miniz.h"
using namespace col;
#define HOME_PAGE "https://github.com/littlesten/RetroBuddy"
static const char* const FEED = "https://raw.githubusercontent.com/littlesten/RetroBuddy/main/update.txt";
#ifdef _WIN32
static const char* const MINE = "windows";
#else
static const char* const MINE = "deck";
#endif
std::string sha256(const fs::path& p) {
  static const u32 K[64] = {0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
  u32 h[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19}; std::ifstream f(p, std::ios::binary); if (!f) return "";
  auto rot = [](u32 v, int n) { return v >> n | v << (32 - n); }; auto block = [&](const u8* b) {
    u32 w[64]; for (int i = 0; i < 16; i++) w[i] = (u32)b[i * 4] << 24 | b[i * 4 + 1] << 16 | b[i * 4 + 2] << 8 | b[i * 4 + 3]; for (int i = 16; i < 64; i++) w[i] = w[i - 16] + (rot(w[i - 15], 7) ^ rot(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (rot(w[i - 2], 17) ^ rot(w[i - 2], 19) ^ w[i - 2] >> 10);
    u32 s[8]; memcpy(s, h, 32); for (int i = 0; i < 64; i++) { u32 x = s[7] + (rot(s[4], 6) ^ rot(s[4], 11) ^ rot(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + K[i] + w[i], y = (rot(s[0], 2) ^ rot(s[0], 13) ^ rot(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2])); memmove(s + 1, s, 28); s[4] += x; s[0] = x + y; } for (int i = 0; i < 8; i++) h[i] += s[i]; };
  std::vector<u8> b(1 << 16); u64 n = 0; for (;;) { f.read((char*)b.data(), b.size()); size_t g = (size_t)f.gcount(); n += g; size_t i = 0; for (; i + 64 <= g; i += 64) block(&b[i]); if (g == b.size()) continue; u8 t[128] = {}; size_t r = g - i; memcpy(t, &b[i], r); t[r] = 0x80; size_t z = r < 56 ? 64 : 128; for (int k = 0; k < 8; k++) t[z - 1 - k] = (u8)(n * 8 >> (k * 8)); block(t); if (z == 128) block(t + 64); break; }
  std::string o; for (u32 v : h) o += fmt("%08x", v); return o;
}
static std::string feed() {
#ifdef RB_TEST
  if (auto f = SDL_getenv("RB_FEED")) return f;
#endif
  return FEED;
}
static bool trusted(const std::string& u) {      // only ever from the same place as the update file
#ifdef RB_TEST
  if (SDL_getenv("RB_FEED")) return true;
#endif
  return u.rfind(HOME_PAGE "/", 0) == 0 || u.rfind("https://raw.githubusercontent.com/littlesten/RetroBuddy/", 0) == 0;
}
bool Updater::busy() const { return state == U_CHECKING || state == U_GETTING; }
void Updater::end() { stop = true; if (th.joinable()) th.join(); stop = false; }
void Updater::check(const fs::path& d) {
  if (busy()) return; end(); dir = d; err.clear(); state = U_CHECKING;
  th = std::thread([this] {
    std::error_code e; fs::create_directories(dir, e); fs::path t = dir / "update.txt"; bool none = false; NetReply r = fetch(feed(), t, stop, &none); ver = note = url = sha = ""; size = 0;
    if (!r.ok()) { err = none ? "The part of the system that downloads things (curl) is missing." : r.dead() ? "The update page couldn't be reached. Check you're online, then try again." : r.status == 404 ? "There's no update page to check yet." : fmt("The update page isn't answering properly (%d). Try again later.", r.status); state = U_BAD; return; }
    for (auto& l : readLines(t)) { size_t p = l.find('='); if (p == l.npos) continue; std::string k = l.substr(0, p), v = l.substr(p + 1); if (k == "version") ver = v; if (k == "note") note = v.substr(0, 300); if (k == MINE) { auto q = split(v, ' '); if (q.size() == 3) { url = q[0]; size = strtoull(q[1].c_str(), nullptr, 10); sha = q[2]; } } }
    if (ver.empty() || ver.size() > 20 || ver.find_first_not_of("0123456789.") != ver.npos || sha.size() != 64 || !size || size > (600u << 20) || !trusted(url)) { err = "The update page couldn't be understood. Try again later."; state = U_BAD; return; }
    state = cmpVer(APP_VERSION, ver) < 0 ? U_FOUND : U_NONE;
  });
}
void Updater::get() {
  if (busy()) return; end(); err.clear(); file = dir / (std::string(MINE) == "deck" ? "update.tar.gz" : "update.zip"); state = U_GETTING;
  th = std::thread([this] {
    std::error_code e; fs::space_info sp = fs::space(dir, e); auto bad = [&](const char* w) { err = w; std::error_code q; fs::remove(file, q); state = U_BAD; };
    if (!e && sp.available < size * 6 + (100u << 20)) return bad("There isn't enough free space on the disk to update.");
    NetReply r = fetch(url, file, stop, nullptr, size + 1, 3600); if (stop) { fs::remove(file, e); state = U_FOUND; return; }
    if (!r.ok()) return bad("The download didn't finish. Check you're online, then try again."); if (fs::file_size(file, e) != size || sha256(file) != sha) return bad("The download was damaged, so it wasn't used. Try again.");
#ifdef _WIN32
    std::vector<u8> z; fs::path exe = dir / "RetroBuddy Setup.exe"; mz_zip_archive a{}; bool ok = readFile(file, z, 600u << 20) && mz_zip_reader_init_mem(&a, z.data(), z.size(), 0); if (ok) { size_t n = 0; void* d = mz_zip_reader_extract_file_to_heap(&a, "RetroBuddy Setup.exe", &n, 0); ok = d && writeFile(exe, d, n); mz_free(d); mz_zip_reader_end(&a); } if (!ok) return bad("The update couldn't be unpacked. Is the disk full?"); fs::remove(file, e); file = exe;
#endif
    state = U_READY;
  });
}
float Updater::progress() const { std::error_code e; u64 n = state == U_GETTING ? fs::file_size(file.empty() ? dir : file, e) : 0; return e || !size ? 0 : std::min(1.f, (float)n / size); }

// From the Settings row, or by itself when the app opens
void App::checkUpdate(bool asked) { upAsked = asked; upd.check(data / "update"); }
void App::offerUpdate() {
  ask(APP_NAME " " + upd.ver + " is ready", (upd.note.empty() ? "" : upd.note + " ") + fmt("You have %s. It's a %d MB download, and " APP_NAME " closes and opens again by itself. Games, saves and settings are kept.", APP_VERSION, (int)((upd.size + 999999) / 1000000)), {"Update now", "Not now"}, [this](int i) { if (i) { upLater = upd.ver; saveConfig(); } else { upShow = true; upd.get(); } });
}
void App::stepUpdate() {
  if (setup.on) return; int s = upd.state; bool free = !gb && (st.back() == S_LIBRARY || st.back() == S_SETTINGS) && dlg.empty() && !kp.on && !job.on && !scraper.on && !kitShow && !intake.on && !dlBusy();
  if (s == U_CHECKING || s == U_GETTING) return;
  if (s == U_BAD && (upAsked || upShow) && !upd.err.empty()) { message(upShow ? "The update didn't work" : "Couldn't check for updates", upd.err + (upShow ? " You still have the version you had." : "")); upAsked = upShow = false; return; }
  if (s == U_NONE && upAsked) { message("You're up to date", "Version " APP_VERSION " is the newest."); upAsked = false; return; }
  if (s == U_FOUND) {
    upShow = false; if (!upAsked && !autoUpdate && upd.ver == upLater) return;      // already said not now to this one
    if (!installedCopy()) { if (upAsked) message(APP_NAME " " + upd.ver + " is out", "This copy wasn't put here by the installer, so it can't update itself. Get the new one from " HOME_PAGE "/releases"); upAsked = false; return; }
    if (autoUpdate && !upAsked) { if (!upTried) { upTried = true; upd.get(); } return; }
    if (free && !upOffered) { upOffered = true; offerUpdate(); } upAsked = false; return; }
  if (s == U_READY && free) { if (!upShow && upWait < 2.5f) { if (upWait == 0) toast("Updating to " + upd.ver + ". " APP_NAME " will open again by itself"); upWait += ui.dt; return; } std::string e; if (startUpdate(upd.file, e)) ui.quit = true; else { upd.err = e; upShow = true; upd.state = U_BAD; } }
}
void App::drawUpdate() {
  ui.rect({0, 0, ui.W, ui.H}, night, 150); Rect r{(ui.W - 620) / 2, (ui.H - 230) / 2, 620, 230}; ui.round(r, 20, raise); float f = upd.progress(); bool got = upd.state == U_READY;
  ui.text(F_HEAD, 28, r.x + 40, r.y + 30, got ? "Installing the update" : "Downloading " APP_NAME " " + upd.ver, ink); ui.round({r.x + 40, r.y + 84, 540, 20}, 10, shell); if (got) f = 1; if (f > .02f) ui.round({r.x + 40, r.y + 84, 540 * f, 20}, 10, berry);
  ui.text(F_BODY, 18, r.x + 40, r.y + 114, f >= 1 ? "Checking it" : fmt("%d of %d MB", (int)(f * upd.size / 1e6), (int)((upd.size + 999999) / 1000000)), soft); if (got) return; Rect b{r.x + 210, r.y + 160, 200, 46}; ui.round(b, 12, ink); ui.text(F_BODY, 20, b.x + 100, b.y + 10, "Stop  (" + btnLabel(B_B) + ")", white, 1); if (ui.clicked(b) || ui.hit[B_B]) { upd.end(); upShow = false; upLater = upd.ver; }
}
