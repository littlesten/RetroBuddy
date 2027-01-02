#include "app.h"
#include "bios.h"
#include <ctime>
#include <cmath>
using namespace col;
bool isPicture(const fs::path& p);
static std::string when(u64 t) { time_t x = (time_t)t; char b[64]; tm* m = localtime(&x); if (!m) return ""; strftime(b, sizeof b, "%d %b %Y, %H:%M", m); return b[0] == '0' ? b + 1 : b; }
static std::string playedFor(u32 s) { if (!s) return "Not played yet"; if (s < 60) return "Under a minute"; if (s < 3600) return fmt("%u min", s / 60); return fmt("%u h %u min", s / 3600, s / 60 % 60); }
std::string App::btnLabel(int b) {
  if (ui.showPad()) return BTN_NAMES[b];
  switch (b) { case B_A: return "Enter"; case B_B: return "Esc"; case B_START: return "F1"; case B_R2: return "F2"; case B_L2: return "F3"; case B_R3: return "F4"; case B_VIEW: return "F5"; case B_L1: return "Q"; case B_R1: return "E"; case B_RIGHT: return "Right"; default: return BTN_NAMES[b]; }
}
// ---- shared pieces
Rect App::frameUI(const std::string& title, const std::string& sub, bool game) {
  if (game && gb) { drawGame(true); }
  float pw = std::min(ui.W - 80, 940.f); Rect p = game ? Rect{(ui.W - pw) / 2, 36, pw, ui.H - 36 - 76} : Rect{(ui.W - pw) / 2, 0, pw, ui.H - 64};
  if (game) ui.round(p, 20, shell);
  float y = p.y + 24; ui.text(F_HEAD, 34, p.x + 32, y, title, ink); y += 46; if (!sub.empty()) for (auto& l : ui.wrap(F_BODY, 18, sub, p.w - 64)) { ui.text(F_BODY, 18, p.x + 32, y, l, soft); y += 25; }
  y += 14; return {p.x + 24, y, p.w - 48, p.y + p.h - y - 16};
}
// Each control is a raised button with the key or controller button set into it.
// How downloads and installs are getting on, in the bottom left corner of every menu
float App::progressChip(bool dark, bool live) {
  if (setup.on) return 0; std::string t; auto part = [&](const char* w, int k, int n, const std::string& how) { if (!t.empty()) t += "     "; t += w; if (n > 1) t += fmt(" %d/%d", std::min(k, n), n); t += " " + how; };
  const Download* now = nullptr; auto rank = [](const Download& d) { return d.state == "on" ? 3 : d.state == "waiting" ? 2 : d.state == "held" || d.state == "paused" ? 1 : 0; }; for (auto& d : dls) if (rank(d) > (now ? rank(*now) : 0)) now = &d;
  if (now) part("Download", dlEnded + 1, (int)dlBatch.size(), rank(*now) == 1 ? std::string("paused") : now->total ? fmt("%d%%", (int)std::min<u64>(100, now->got * 100 / now->total)) : fmt("%d MB", (int)(now->got / 1000000)));
  if (intake.on) { u64 all = intake.total, d = intake.done; int at = std::min((int)intake.at, std::max(0, intake.count - 1)); part("Install", inBase + at + 1, std::max(inBase + intake.count, dlAuto ? (int)dlBatch.size() - dlBroke : 0), intake.hold ? std::string("paused") : fmt("%d%%", all ? (int)std::min<u64>(100, d * 100 / all) : 0)); }
  if (t.empty()) return 0; const float w = ui.width(F_BODY, 19, t); Rect box{24, ui.H - 60, w + 16, 56}; const bool over = live && ui.mouse && box.has(ui.mx, ui.my);
  ui.text(F_BODY, 19, 32, ui.H - 43, t, dark ? white : over ? berry : ink); if (live && ui.clicked(box)) { ui.click = false; chipTap = true; } return box.x + box.w;
}
void App::hints(const std::vector<std::pair<int, std::string>>& h) {
  bool dark = gb && st.back() != S_LIBRARY, live = dlg.empty() && !kp.on; ui.rect({0, ui.H - 64, ui.W, 64}, dark ? night : shell); if (!dark) ui.rect({0, ui.H - 64, ui.W, 1}, line); chipW = progressChip(dark, live);
  float x = ui.W - 24; for (auto it = h.rbegin(); it != h.rend(); ++it) {
    int b = it->first; std::string k = btnLabel(b); bool lead = b == B_A; float kw = std::max(32.f, ui.width(F_HEAD, 17, k) + 20), w = 8 + kw + 10 + ui.width(F_BODY, 19, it->second) + 18; x -= w; Rect r{x, ui.H - 57, w, 45};
    bool over = live && ui.mouse && r.has(ui.mx, ui.my), dn = live && ((over && ui.mheld) || ui.down[b]);
    u32 face = lead ? (over ? 0xB52A68 : berry) : dark ? (over ? 0x4D5080 : 0x3B3D63) : (over ? white : raise), edge = lead ? 0x5E0F32 : dark ? 0x07081A : 0x8F897D;
    u32 word = lead || dark ? white : ink, chip = lead || dark ? raise : ink, chipEdge = lead ? 0x5E0F32 : dark ? 0x1B1D3B : 0x0D0E22, chipWord = lead ? berry : dark ? ink : white; float d = dn ? 4 : 0;
    if (!dn) ui.round({r.x, r.y + 4, r.w, r.h}, 13, edge);
    ui.round({r.x, r.y + d, r.w, r.h}, 13, face); ui.round({r.x + 8, r.y + d + 8, kw, 30}, 8, chipEdge); ui.round({r.x + 8, r.y + d + 6, kw, 30}, 8, chip);
    ui.text(F_HEAD, 17, r.x + 8 + kw / 2, r.y + d + 10, k, chipWord, 1); ui.text(F_BODY, 19, r.x + 8 + kw + 10, r.y + d + 10, it->second, word);
    if (live && ui.clicked({r.x, r.y - 4, r.w, r.h + 14})) { ui.click = false; clickedHint = b; } x -= 14;
  }
}
int App::rows(int id, Rect a, const std::vector<Row>& r, int* adj, float rh) {
  int& s = sel[id]; float& sc = scr[id]; int n = (int)r.size(); if (adj) *adj = 0; if (!n) return -1; s = std::max(0, std::min(s, n - 1));
  if (ui.rep[B_DOWN]) s = ui.hit[B_DOWN] ? (s + 1) % n : std::min(s + 1, n - 1); if (ui.rep[B_UP]) s = ui.hit[B_UP] ? (s + n - 1) % n : std::max(s - 1, 0);
  float total = n * rh, want = sc; if (ui.rep[B_UP] || ui.rep[B_DOWN] || ui.click) { want = std::min(want, s * rh); want = std::max(want, (s + 1) * rh - a.h); } if (a.has(ui.mx, ui.my)) want -= ui.wheel * rh; sc = std::max(0.f, std::min(want, std::max(0.f, total - a.h)));
  int act = -1; if (ui.click && a.has(ui.mx, ui.my)) { int i = (int)((ui.my - a.y + sc) / rh); if (i >= 0 && i < n) { s = i; if (r[i].on) { act = i; if (r[i].adj && adj) *adj = ui.mx < a.x + a.w - 230 ? 1 : ui.mx < a.x + a.w - 120 ? -1 : 1; } } }
  if (ui.hit[B_A] && r[s].on) { act = s; if (r[s].adj && adj) *adj = 1; } if (r[s].adj && adj && r[s].on) { if (ui.rep[B_LEFT]) { act = s; *adj = -1; } if (ui.rep[B_RIGHT]) { act = s; *adj = 1; } }
  ui.clip(&a);
  for (int i = 0; i < n; i++) {
    Rect q{a.x, a.y + i * rh - sc + 3, a.w, rh - 6}; if (q.y > a.y + a.h || q.y + q.h < a.y) continue; bool f = i == s; ui.round(q, 12, f ? ink : panel); u32 c = f ? white : r[i].on ? ink : line; float ty = q.y + (q.h - 27) / 2, lx = q.x + 20;
    if (r[i].state >= 0) { ui.round({lx, q.y + q.h / 2 - 13, 46, 26}, 13, r[i].state ? berry : line); ui.round({lx + (r[i].state ? 23 : 3), q.y + q.h / 2 - 10, 20, 20}, 10, white); lx += 62; }
    float vw = r[i].value.empty() ? 0 : ui.width(F_BODY, 20, r[i].value); if (!r[i].sub.empty()) { ui.text(F_BODY, 20, lx, q.y + 7, ui.fit(F_BODY, 20, r[i].label, q.x + q.w - lx - vw - 60), c); ui.text(F_BODY, 16, lx, q.y + 32, ui.fit(F_BODY, 16, r[i].sub, q.x + q.w - lx - vw - 60), f ? 0xC9C8DA : soft); }
    else ui.text(F_BODY, 21, lx, ty, ui.fit(F_BODY, 21, r[i].label, q.x + q.w - lx - vw - 60), c);
    float vx = q.x + q.w - 20; if (r[i].adj) { ui.text(F_HEAD, 22, vx, ty - 1, ">", f ? white : soft, 2); vx -= 26; ui.text(F_BODY, 20, vx, ty + 1, r[i].value, f ? white : berry, 2); vx -= vw + 14; ui.text(F_HEAD, 22, vx, ty - 1, "<", f ? white : soft, 2); } else if (vw) ui.text(F_BODY, 20, vx, ty + 1, r[i].value, f ? 0xE9C4D3 : berry, 2);
  }
  ui.clip(nullptr); if (total > a.h) { float bh = a.h * a.h / total; ui.round({a.x + a.w + 6, a.y + sc / total * a.h, 6, bh}, 3, soft); } return act;
}
void App::drawDialog() {
  Dialog& d = dlg.back(); ui.rect({0, 0, ui.W, ui.H}, night, 150); auto l = ui.wrap(F_BODY, 20, d.body, 540); int n = (int)d.opts.size(); float h = 96 + l.size() * 28 + 20 + n * 56 + 16; Rect r{(ui.W - 620) / 2, (ui.H - h) / 2, 620, h}; ui.round(r, 20, raise);
  ui.text(F_HEAD, 28, r.x + 40, r.y + 32, ui.fit(F_HEAD, 28, d.title, 540), ink); float y = r.y + 84; for (auto& s : l) { ui.text(F_BODY, 20, r.x + 40, y, s, soft); y += 28; } y += 18; int pick = -2;
  if (ui.rep[B_DOWN]) d.sel = (d.sel + 1) % n; if (ui.rep[B_UP]) d.sel = (d.sel + n - 1) % n;
  for (int i = 0; i < n; i++) { Rect b{r.x + 32, y, r.w - 64, 48}; if (ui.clicked(b)) { d.sel = i; pick = i; } ui.round(b, 12, i == d.sel ? ink : panel); ui.text(F_BODY, 21, b.x + b.w / 2, b.y + 11, d.opts[i], i == d.sel ? white : ink, 1); y += 56; }
  if (ui.hit[B_A]) pick = d.sel; if (ui.hit[B_B]) pick = -1; if (pick > -2) { auto cb = d.cb; dlg.pop_back(); ui.eat(); if (cb && pick >= 0) cb(pick); }
}
// ---- on-screen keypad. mode 0 numbers, 1 cheat codes, 2 names
void App::enter(const std::string& t, const std::string& h, int mode, int max, const std::string& start, std::function<void(const std::string&)> cb) { kp = {true, t, h, start, mode, max, mode == 3 ? 10 : 0, 0, false, std::move(cb)}; ui.eat(); }
void App::drawKeypad() {
  static const char* K[3] = {"7894561230", "0123456789ABCDEF", "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 -"}; static const int C[3] = {3, 6, 10}; std::string ks = K[kp.mode]; int c = C[kp.mode], n = (int)ks.size() + 2;
  ui.rect({0, 0, ui.W, ui.H}, night, 150); float bw = kp.mode == 2 ? 72 : 86, bh = 60; int rw = (n + c - 1) / c; float w = std::max(c * bw + 64, 600.f); auto hl = ui.wrap(F_BODY, 18, kp.hint, w - 64); float h = 176 + hl.size() * 25 + rw * bh + 24; Rect r{(ui.W - w) / 2, (ui.H - h) / 2, w, h}; ui.round(r, 20, raise);
  ui.text(F_HEAD, 28, r.x + 32, r.y + 26, ui.fit(F_HEAD, 28, kp.title, w - 64), ink); float y = r.y + 70; for (auto& s : hl) { ui.text(F_BODY, 18, r.x + 32, y, s, soft); y += 25; } y += 8; ui.round({r.x + 32, y, w - 64, 56}, 12, white); ui.text(F_BODY, 28, r.x + 50, y + 10, kp.text + (SDL_GetTicks() / 500 % 2 ? "|" : ""), ink); y += 74;
  float x0 = r.x + (w - c * bw) / 2; bool typing = !ui.typed.empty();
  auto put = [&](char ch) { if ((int)kp.text.size() < kp.max && ks.find(ch) != ks.npos) { if (kp.mode == 0 && kp.text == "0") kp.text.clear(); kp.text += ch; } };
  for (char ch : ui.typed) put(kp.mode == 2 && ch >= 'a' && ch <= 'z' ? ch - 32 : (char)toupper(ch)); bool del = ui.keyHit[SDL_SCANCODE_BACKSPACE], ok = ui.keyHit[SDL_SCANCODE_RETURN] || ui.keyHit[SDL_SCANCODE_KP_ENTER]; int hitk = -1;
  if (!typing) { if (ui.rep[B_RIGHT]) kp.sel = (kp.sel + 1) % n; if (ui.rep[B_LEFT]) kp.sel = (kp.sel + n - 1) % n; if (ui.rep[B_DOWN]) kp.sel = kp.sel + c < n ? kp.sel + c : kp.sel / c < (n - 1) / c ? n - 1 : kp.sel % c; if (ui.rep[B_UP]) kp.sel = kp.sel >= c ? kp.sel - c : std::min(n - 1, (rw - 1) * c + kp.sel); if (ui.hit[B_A] && !ui.keyHit[SDL_SCANCODE_RETURN]) hitk = kp.sel; if (ui.hit[B_X]) del = true; if (ui.hit[B_START]) ok = true; }
  for (int i = 0; i < n; i++) { Rect b{x0 + i % c * bw + 4, y + i / c * bh + 4, bw - 8, bh - 8}; if (ui.clicked(b)) { kp.sel = i; hitk = i; } bool f = i == kp.sel; ui.round(b, 12, i == n - 1 ? berry : f ? ink : shell); if (f && i == n - 1) ui.outline(b, 12, 3, ink, berry); std::string l = i == n - 1 ? "OK" : i == n - 2 ? "Del" : ks[i] == ' ' ? "Space" : std::string(1, ks[i]); ui.text(F_BODY, l.size() > 2 ? 18 : 23, b.x + b.w / 2, b.y + (l.size() > 2 ? 14 : 10), l, f || i == n - 1 ? white : ink, 1); }
  if (hitk >= 0) { if (hitk == n - 1) ok = true; else if (hitk == n - 2) del = true; else put(ks[hitk]); } if (del && !kp.text.empty()) kp.text.pop_back();
  if (ui.hit[B_B]) { kp.on = false; ui.eat(); } else if (ok) { auto cb = kp.cb; std::string t = kp.text; kp.on = false; ui.eat(); if (!t.empty() || kp.mode == 2) cb(t); }
}
// ---- library
void App::topBar() {
  static const char* T[T_N] = {"Library", "Favourites", "Settings"}; ui.rect({0, 0, ui.W, 84}, panel); ui.rect({0, 84, ui.W, 1}, line); float x = 40; x += ui.text(F_HEAD, 32, x, 21, APP_NAME, berry) + 22; int nt = tab;
  for (int i = 0; i < T_N; i++) { float w = ui.width(F_BODY, 20, T[i]) + 28; Rect r{x, 21, w, 42}; bool over = ui.mouse && dlg.empty() && r.has(ui.mx, ui.my); if (i == tab) ui.round(r, 21, ink); else if (over) ui.round(r, 21, raise); ui.text(F_BODY, 20, x + 14, 29, T[i], i == tab ? white : ink); if (ui.clicked(r)) { nt = i; ui.click = false; if (i == T_LIBRARY) shelf = -1; if (i == tab) { sel[S_LIBRARY] = 0; buildView(); } } x += w + 4; }
  if (ui.hit[B_R1]) nt = (tab + 1) % T_N; if (ui.hit[B_L1]) nt = (tab + T_N - 1) % T_N; 
  // right-hand side: Refresh at the very end, Install games beside it
  struct { int b; const char* t; } R[4] = {{B_VIEW, "Refresh"}, {B_R2, "Install games"}, {B_L2, "Search"}, {B_R3, "Browser"}}; x = ui.W - 24; int hit = -1;
  for (auto& q : R) {
    std::string k = btnLabel(q.b); float kw = std::max(32.f, ui.width(F_HEAD, 16, k) + 18), w = 8 + kw + 10 + ui.width(F_BODY, 19, q.t) + 18; x -= w; Rect r{x, 18, w, 44}; bool over = dlg.empty() && ui.mouse && r.has(ui.mx, ui.my), dn = dlg.empty() && ((over && ui.mheld) || ui.down[q.b]); float d = dn ? 4 : 0;
    if (!dn) ui.round({r.x, r.y + 4, r.w, r.h}, 13, 0x8F897D); ui.round({r.x, r.y + d, r.w, r.h}, 13, over ? white : raise); ui.round({r.x + 8, r.y + d + 8, kw, 30}, 8, 0x0D0E22); ui.round({r.x + 8, r.y + d + 6, kw, 30}, 8, ink); ui.text(F_HEAD, 16, r.x + 8 + kw / 2, r.y + d + 11, k, white, 1); ui.text(F_BODY, 19, r.x + 8 + kw + 10, r.y + d + 10, q.t, ink);
    if (ui.clicked(r)) { hit = q.b; ui.click = false; } if (ui.hit[q.b]) hit = q.b; x -= 14;
  }
  if (nt != tab) { tab = nt; sel[S_LIBRARY] = 0; scr[S_LIBRARY] = 0; buildView(); ui.eat(); }
  if (hit == B_VIEW) lookAgain(); if (hit == B_R2) chooseFolder(PICK_INSTALL); if (hit == B_L2) openFind(); if (hit == B_R3) openBrowser();
}
void App::library() {
  topBar(); if (st.back() != S_LIBRARY) return;
  if (tab == T_SETTINGS) { settings(); return; }
  bool none = true; for (auto& g : games) none &= !g.present; if (none) { emptyShelf(); return; }
  if (tab == T_FAVS && view.empty()) { ui.text(F_HEAD, 34, ui.W / 2, 250, "No favourites yet", ink, 1); ui.text(F_BODY, 21, ui.W / 2, 304, "Pick a game in the Library, then press " + btnLabel(B_X) + " to add it here.", soft, 1); hints({{B_B, "Library"}}); if (ui.hit[B_B]) { tab = T_LIBRARY; buildView(); } return; }
  if (tab == T_LIBRARY && shelf < 0) consoles(); else gameGrid();
}
void App::emptyShelf() {
  std::error_code ec; bool there = fs::is_directory(mainFolder(), ec); float y = 176; ui.text(F_HEAD, 34, ui.W / 2, y, there ? "Your shelf is empty" : "Can't find your game folder", ink, 1); y += 56;
  auto l = ui.wrap(F_BODY, 21, there ? "Install games moves them in from any folder and sorts them by console. You can also put them in this folder yourself." : "If it's on a memory card or another drive, check that it's plugged in, then choose Refresh.", 640); for (auto& q : l) { ui.text(F_BODY, 21, ui.W / 2, y, q, soft, 1); y += 30; }
  std::string p = pstr(mainFolder()); while (ui.width(F_BODY, 19, p) > ui.W - 200 && p.size() > 8) p = "..." + p.substr(p.find_first_not_of('.') + 4); float pw = ui.width(F_BODY, 19, p) + 48; y += 14; ui.round({(ui.W - pw) / 2, y, pw, 46}, 12, raise); ui.text(F_BODY, 19, ui.W / 2, y + 11, p, ink, 1); y += 78;
  static const char* L[] = {"Install games", "Choose another folder", "Refresh"}; static const float W[] = {230, 290, 170}; if (ui.rep[B_RIGHT]) emptySel = (emptySel + 1) % 3; if (ui.rep[B_LEFT]) emptySel = (emptySel + 2) % 3; int pick = ui.hit[B_A] ? emptySel : -1; float x = (ui.W - 730) / 2;
  for (int i = 0; i < 3; i++) { Rect r{x, y, W[i], 56}; if (ui.clicked(r)) emptySel = pick = i; bool f = emptySel == i; ui.round(r, 16, f ? ink : panel); ui.text(F_BODY, 21, r.x + r.w / 2, y + 14, L[i], f ? white : ink, 1); x += W[i] + 20; }
  hints({{B_A, L[emptySel]}}); if (pick == 0) chooseFolder(PICK_INSTALL); if (pick == 1) chooseFolder(PICK_MAIN); if (pick == 2) lookAgain(); if (ui.hit[B_B]) ask("Close " APP_NAME "?", "", {"Stay", "Close"}, [this](int i) { if (i) ui.quit = true; });
}
// The first thing you see: one tile for each console you have games for
// Pictures of where you left off are stored small and square-ish; this shows them in the console's own shape
void App::showThumb(SDL_Texture* t, int con, Rect r) { float a = con == C_NDS ? 2 / 3.f : con == C_PSP ? 480 / 272.f : con == C_GBA ? 1.5f : con >= C_PS1 ? 4 / 3.f : 10 / 9.f, w = r.w, h = w / a; if (h > r.h) { h = r.h; w = h * a; } if (w < r.w - 1 || h < r.h - 1) ui.rect(r, 0x101018); SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear); ui.image(t, {r.x + (r.w - w) / 2, r.y + (r.h - h) / 2, w, h}); }
static std::string ago(u64 t) { u64 n = time(nullptr), d = n > t ? n - t : 0; auto f = [](u64 v, const char* w) { return fmt("%d %s%s ago", (int)v, w, v == 1 ? "" : "s"); }; return d < 120 ? "Just now" : d < 3600 ? f(d / 60, "minute") : d < 86400 ? f(d / 3600, "hour") : d < 86400 * 14 ? f(d / 86400, "day") : f(d / 604800, "week"); }
// A picture as big as fits, without stretching it. alignX: 0 left, 1 middle, 2 right
void App::fitImage(SDL_Texture* t, Rect r, int alignX) { int w0, h0; SDL_QueryTexture(t, nullptr, nullptr, &w0, &h0); if (w0 < 1 || h0 < 1) return; float k = std::min(r.w / w0, r.h / h0), w = w0 * k, h = h0 * k; ui.image(t, {r.x + (r.w - w) * alignX / 2, r.y + (r.h - h) / 2, w, h}); }
// Our own little drawing for each console, on a 40 by 40 grid. They show what sort of machine it is rather than copy any one of them.
void App::consoleIcon(int con, Rect r, u32 back) {
  float k = std::min(r.w, r.h) / 40; auto b = [&](float x, float y, float w, float h, float rad, u32 c) { ui.round({r.x + x * k, r.y + y * k, w * k, h * k}, rad * k, c); }; const u32 w = white;
  auto pad = [&](float x, float y, float s, u32 c) { b(x + s / 3, y, s / 3, s, 0, c); b(x, y + s / 3, s, s / 3, 0, c); };
  switch (con) {
    case C_GB: case C_GBC: b(9, 1, 22, 38, 4, w); b(12, 5, 16, 13, 1.5f, back); pad(12, 23, 7.5f, back); b(22, 27, 4, 4, 2, con == C_GBC ? 0xFFC94D : back); b(26, 23, 4, 4, 2, con == C_GBC ? 0xFF7A8A : back); if (con == C_GBC) { b(13, 34, 4, 2, 1, 0x6FD3A0); b(19, 34, 4, 2, 1, 0x6FB6FF); } break;
    case C_GBA: b(2, 8, 8, 5, 2.5f, w); b(30, 8, 8, 5, 2.5f, w); b(0, 10, 40, 21, 8, w); b(11, 13, 18, 14, 1.5f, back); pad(2.5f, 17, 7, back); b(30.5f, 20, 3.5f, 3.5f, 1.75f, back); b(34.5f, 17, 3.5f, 3.5f, 1.75f, back); break;
    case C_PSP: b(0, 11, 40, 19, 9, w); b(9, 13.5f, 22, 14, 1, back); pad(1.8f, 16, 6, back); b(33, 15.5f, 2.6f, 2.6f, 1.3f, back); b(33, 21, 2.6f, 2.6f, 1.3f, back); b(30.9f + 4.9f, 18.2f, 2.6f, 2.6f, 1.3f, back); b(3.3f, 23.5f, 3, 3, 1.5f, back); break;
    case C_NDS: b(4, 2, 32, 17, 3, w); b(12, 4.5f, 16, 12, 1, back); b(4, 21, 32, 17, 3, w); b(12, 23.5f, 16, 12, 1, back); pad(5.2f, 26.5f, 5.5f, back); b(30, 27, 4, 4, 2, back); b(10, 18, 20, 4, 1, w); break;
    case C_MD: b(0, 11, 17, 19, 8.5f, w); b(23, 11, 17, 19, 8.5f, w); b(6, 11, 28, 13, 5, w); pad(4, 15, 9, back); b(22, 20, 4.5f, 4.5f, 2.25f, back); b(27.5f, 18, 4.5f, 4.5f, 2.25f, back); b(33, 16, 4.5f, 4.5f, 2.25f, back); break;
    case C_N64: b(5, 5, 30, 31, 6, w); b(5, 24, 30, 12, 1, w); b(9, 10, 22, 15, 1.5f, back); for (int i = 0; i < 5; i++) b(9 + i * 5, 30, 2, 6, 0, back); break;
    case C_PS1: b(2, 2, 36, 36, 18, w); b(4.5f, 4.5f, 31, 31, 15.5f, back); b(6, 6, 28, 28, 14, w); b(14.5f, 14.5f, 11, 11, 5.5f, back); b(17.5f, 17.5f, 5, 5, 2.5f, w); break;
    case C_PS2: b(9, 1, 13, 36, 1.5f, w); b(6, 36, 19, 3, 1, w); b(11.5f, 5, 2, 20, 0, back); b(15, 5, 1, 20, 0, back); b(17.5f, 5, 1, 20, 0, back); b(11.5f, 29, 8, 3, 1, back); b(21, 20, 18, 18, 9, back); b(22.5f, 21.5f, 15, 15, 7.5f, w); b(27.5f, 26.5f, 5, 5, 2.5f, back); break;
    case C_GC: b(12, 1, 16, 8, 4, w); b(15, 4, 10, 6, 2, back); b(4, 7, 32, 30, 4, w); b(11, 10, 18, 14, 7, back); b(13, 12, 14, 10, 5, w); for (int i = 0; i < 4; i++) b(7.5f + i * 6.5f, 29, 5, 5, 1.5f, back); break;
    case C_XBOX: b(1, 8, 38, 24, 3, w); b(3, 31, 6, 3, 1, w); b(31, 31, 6, 3, 1, w); b(13, 11, 14, 14, 7, back); b(16, 14, 8, 8, 4, w); b(4, 17, 7, 2, 1, back); b(29, 17, 7, 2, 1, back); for (int i = 0; i < 4; i++) b(9 + i * 6, 27.5f, 3, 2.5f, 1, back); break;
    default: for (int i = 0; i < 4; i++) b(4 + i % 2 * 17, 4 + i / 2 * 17, 15, 15, 3, w);
  }
}
void App::consoles() {
  int last = -1; for (int i = 0; i < (int)games.size(); i++) { auto& g = games[i]; if (g.present && g.last && CONSOLES[g.con].playable && (last < 0 || g.last > games[last].last)) last = i; }
  const int c0 = last >= 0; int n = (int)shelves.size() + c0, cols = std::max(3, (int)((ui.W - 60) / 300)); float cw = (ui.W - 64) / cols, ch = 214, head = c0 ? 226 : 0; int& s = sel[S_SETUP + 1]; s = std::max(0, std::min(s, n - 1)); int o = s, m = n - c0;
  if (c0 && s == 0) { if (ui.rep[B_DOWN] || ui.rep[B_RIGHT]) s = 1; }
  else { int k = s - c0; if (ui.rep[B_RIGHT]) k = std::min(m - 1, k + 1); if (ui.rep[B_LEFT]) k = std::max(0, k - 1); if (ui.rep[B_DOWN]) k = k + cols < m ? k + cols : k / cols < (m - 1) / cols ? m - 1 : k; bool up = false; if (ui.rep[B_UP]) { if (k >= cols) k -= cols; else up = c0; } s = up ? 0 : k + c0; }
  Rect a{0, 85, ui.W, ui.H - 85 - 64}; float& sc = scr[S_SETUP + 1]; float total = head + ((m - 1) / cols + 1) * ch + 34, top = c0 && !s ? 0 : head + (s - c0) / cols * ch, bot = c0 && !s ? head : top + ch + 34; if (s != o) { sc = std::min(sc, top); sc = std::max(sc, bot - a.h); } sc -= ui.wheel * 80; sc = std::max(0.f, std::min(sc, std::max(0.f, total - a.h))); int openI = -1; ui.clip(&a);
  if (c0) {      // Continue: straight back to where you were
    Game& g = games[last]; Rect c{42, 85 + 24 - sc, ui.W - 84, head - 24}; if (ui.clicked(c) && a.has(ui.mx, ui.my)) { s = 0; openI = 0; } bool f = s == 0; if (f) ui.round({c.x - 6, c.y - 6, c.w + 12, c.h + 12}, 24, berry); ui.round(c, 18, night); float h = c.h - 32, w = h / .9f, x = c.x + 16; ui.clip(&a);
    SDL_Texture *t = thumb(g.crc), *box = artTex(g.art); if (box) fitImage(box, {x, c.y + 16, w, h}); else if (t) showThumb(t, g.con, {x, c.y + 16, w, h}); else { ui.round({x, c.y + 16, w, h}, 8, CONSOLES[g.con].colour); consoleIcon(g.con, {x + (w - 88) / 2, c.y + 16 + (h - 88) / 2, 88, 88}, CONSOLES[g.con].colour); } float tx = x + w + 30, tw = c.w - w - 80;
    if (box && t && c.w > 700) { float h2 = 126, w2 = h2 / .9f; showThumb(t, g.con, {c.x + c.w - w2 - 26, c.y + (c.h - h2) / 2, w2, h2}); tw -= w2 + 26; }      // the cover, with where you left off beside it
    ui.text(F_BODY, 20, tx, c.y + 30, "Continue", 0xE98BAC); ui.text(F_HEAD, 38, tx, c.y + 58, ui.fit(F_HEAD, 38, g.name, tw), white); ui.text(F_BODY, 20, tx, c.y + 114, std::string(CONSOLES[g.con].name) + " \xE2\x80\xA2 " + playedFor(g.played) + " played", 0xC9C8DA); ui.text(F_BODY, 18, tx, c.y + 144, ago(g.last), 0x9C9BB5);
  }
  for (int i = 0; i < m; i++) {
    int con = shelves[i], num = 0; const Game* lg = nullptr; for (auto& g : games) if (g.present && (!con || g.con == con)) { num++; if (g.crc && g.last && (!lg || g.last > lg->last)) lg = &g; }
    float gx = 32 + i % cols * cw, gy = 85 + 24 + head + i / cols * ch - sc; Rect c{gx + 10, gy, cw - 20, ch - 24}; if (c.y > ui.H || c.y + c.h < 85) continue; if (ui.clicked(c) && a.has(ui.mx, ui.my)) { s = i + c0; openI = i + c0; } bool f = i + c0 == s, over = ui.mouse && c.has(ui.mx, ui.my);
    if (f) ui.round({c.x - 6, c.y - 6, c.w + 12, c.h + 12}, 24, berry); ui.round(c, 18, con ? CONSOLES[con].colour : ink); if (over && !f) ui.round(c, 18, white, 24);
    float tw = c.w - 40; auto lo = logos.find(con); SDL_Texture* logo = lo == logos.end() ? nullptr : artTex(lo->second); const float top0 = logo ? 88 : 18; const Game* ag = nullptr; for (auto& g : games) if (g.present && !g.art.empty() && (!con || g.con == con) && (!ag || g.last > ag->last)) ag = &g; SDL_Texture *box = ag && (!lg || ag->last || !thumb(lg->crc)) ? artTex(ag->art) : nullptr, *t = !box && lg ? thumb(lg->crc) : nullptr; if (box) { fitImage(box, {c.x + c.w - 122, c.y + top0, 104, c.h - top0 - (logo ? 12 : 18)}, 2); tw -= 112; } if (t) { float h = logo ? 78 : 94, w = h / .9f; if (logo) { ui.round({c.x + c.w - w - 20, c.y + 88, w + 8, h + 8}, 8, 0, 70); showThumb(t, lg->con, {c.x + c.w - w - 16, c.y + 92, w, h}); } else { ui.round({c.x + c.w - w - 24, c.y + 20, w + 8, h + 8}, 8, 0, 70); showThumb(t, lg->con, {c.x + c.w - w - 20, c.y + 24, w, h}); tw -= w + 16; } }
    if (logo) { Rect p{c.x + 12, c.y + 12, c.w - 24, 68}; if (needsPlate(lo->second)) ui.round(p, 12, 0xF4F2EC); fitImage(logo, {p.x + 12, p.y + 9, p.w - 24, p.h - 18}); } std::string tn = logo ? "" : con ? CONSOLES[con].name : "All games"; float y = c.y + 20, ts = 27; for (auto& q : split(tn, ' ')) while (ts > 17 && ui.width(F_HEAD, ts, q) > tw) ts -= 1; for (auto& q : ui.wrap(F_HEAD, ts, tn, tw)) { ui.text(F_HEAD, ts, c.x + 22, y, q, white); y += ts + 5; }
    consoleIcon(con, {c.x + 20, c.y + c.h - 58, 40, 40}, con ? CONSOLES[con].colour : ink); ui.text(F_BODY, 18, c.x + 70, c.y + c.h - 50, fmt("%d game%s", num, num == 1 ? "" : "s"), white); if (con && !CONSOLES[con].playable) ui.text(F_BODY, 16, c.x + c.w - 22, c.y + c.h - 40, "Not playable yet", white, 2, 200);
  }
  ui.clip(nullptr); bool cont = c0 && s == 0; hints({{B_B, "Close"}, {B_A, cont ? "Continue" : "Open"}});
  if (openI >= 0 || ui.hit[B_A]) { if (cont) { open(last); return; } shelf = shelves[s - c0]; sel[S_LIBRARY] = 0; scr[S_LIBRARY] = 0; buildView(); ui.eat(); return; }
  if (ui.hit[B_B]) ask("Close " APP_NAME "?", "", {"Stay", "Close"}, [this](int i) { if (i) ui.quit = true; });
}
void App::gameGrid() {
  int n = (int)view.size(); static const char* SB[] = {"Sort: last played", "Sort: name", "Sort: most played"}; float topY = 85;
  if (tab == T_LIBRARY) { ui.text(F_HEAD, 28, 42, 100, shelf ? CONSOLES[shelf].name : "All games", ink); ui.text(F_BODY, 19, ui.W - 42, 106, fmt("%d game%s", n, n == 1 ? "" : "s"), soft, 2); topY = 140; }
  if (!n) { shelf = -1; buildView(); return; }
  int cols = std::max(3, (int)((ui.W - 60) / 236)); float cw = (ui.W - 64) / cols, ch = 292; int& s = sel[S_LIBRARY]; s = std::min(s, n - 1); int o = s; bool nav = false;
  if (ui.rep[B_RIGHT]) s = std::min(n - 1, s + 1); if (ui.rep[B_LEFT]) s = std::max(0, s - 1); if (ui.rep[B_DOWN]) s = s + cols < n ? s + cols : s / cols < (n - 1) / cols ? n - 1 : s; if (ui.rep[B_UP] && s >= cols) s -= cols; nav = s != o;
  Rect a{0, topY, ui.W, ui.H - topY - 64}; float& sc = scr[S_LIBRARY]; float total = ((n - 1) / cols + 1) * ch + 28, top = s / cols * ch; if (nav) { sc = std::min(sc, top); sc = std::max(sc, top + ch + 28 - a.h); } sc -= ui.wheel * 80; sc = std::max(0.f, std::min(sc, std::max(0.f, total - a.h))); int openI = -1;
  ui.clip(&a);
  for (int i = 0; i < n; i++) {
    float gx = 32 + i % cols * cw, gy = topY + (topY > 100 ? 10 : 22) + i / cols * ch - sc; if (gy > ui.H || gy + ch < topY) continue; Game& g = games[view[i]]; auto& ci = CONSOLES[g.con]; bool f = i == s; Rect c{gx + (cw - 204) / 2, gy, 204, 206}; Rect all{gx, gy, cw, ch};
    if (ui.clicked(all) && a.has(ui.mx, ui.my)) { if (s == i) openI = i; s = i; }
    if (SDL_Texture* pic = artTex(g.art)) {      // box art, kept in proportion
      int w0, h0; SDL_QueryTexture(pic, nullptr, nullptr, &w0, &h0); float k = std::min(204.f / w0, 206.f / h0), w = w0 * k, h = h0 * k; Rect b{gx + (cw - w) / 2, gy + 206 - h, w, h}; if (f) ui.round({b.x - 6, b.y - 6, b.w + 12, b.h + 12}, 10, berry); else ui.rect({b.x + 3, b.y + 4, b.w, b.h}, 0, 60); ui.image(pic, b);
    } else {
    // otherwise it's drawn as a cartridge; its label is the last thing you saw when you played it
    if (f) { ui.round({c.x - 6, c.y - 6, c.w + 12, c.h + 12}, 20, berry); }
    ui.round(c, 14, ci.colour); ui.rect({c.x, c.y + c.h - 16, c.w, 16}, ci.colour); for (int k = 0; k < 5; k++) ui.rect({c.x + 58 + k * 20, c.y + 11, 8, 6}, 0, 60);
    Rect lb{c.x + 16, c.y + 27, 172, 155}; ui.round({lb.x - 4, lb.y - 4, lb.w + 8, lb.h + 8}, 8, 0, 60); SDL_Texture* t = thumb(g.crc);
    if (t) { showThumb(t, g.con, lb); } else { ui.round(lb, 5, raise); auto l = ui.wrap(F_HEAD, 21, g.name, 150); if (l.size() > 4) { l.resize(4); l[3] += "\xE2\x80\xA6"; } float ty = lb.y + (lb.h - l.size() * 27) / 2; for (auto& q : l) { ui.text(F_HEAD, 21, lb.x + lb.w / 2, ty, ui.fit(F_HEAD, 21, q, 156), ink, 1); ty += 27; } }
    ui.text(F_HEAD, 12, c.x + c.w / 2, c.y + c.h - 19, ci.name, white, 1, 200); }
    ui.text(F_BODY, 20, gx + cw / 2, gy + 219, ui.fit(F_BODY, 20, g.name, cw - 24), ink, 1); std::string m = ci.playable ? playedFor(g.played) : "Not playable yet"; ui.text(F_BODY, 16, gx + cw / 2, gy + 246, g.fav ? "Favourite \xE2\x80\xA2 " + m : m, g.fav ? berry : soft, 1);
  }
  ui.clip(nullptr); Game& g = games[view[s]];
  hints({{B_START, "Details"}, {B_Y, SB[sortBy]}, {B_X, g.fav ? "Unfavourite" : "Favourite"}, {B_B, tab == T_FAVS ? "Library" : "Consoles"}, {B_A, "Play"}});
  if (ui.hit[B_START]) { openInfo(view[s]); return; }
  if (openI >= 0 || ui.hit[B_A]) { open(view[s]); return; } if (ui.hit[B_X]) { g.fav = !g.fav; saveLib(); buildView(); } if (ui.hit[B_Y]) { sortBy = (sortBy + 1) % 3; saveConfig(); buildView(); s = 0; sc = 0; }
  if (ui.hit[B_B]) { tab = T_LIBRARY; shelf = -1; buildView(); ui.eat(); }
}
SDL_Texture* App::artTex(const std::string& f) {
  if (f.empty()) return nullptr; auto it = arts.find(f); if (it != arts.end()) return it->second; if (artBudget <= 0) return nullptr; artBudget--;
  if (arts.size() > 150) { for (auto& a : arts) if (a.second) SDL_DestroyTexture(a.second); arts.clear(); }
  extern u32* loadPicture(const fs::path&, int, int&, int&); int w, h; SDL_Texture* t = nullptr; if (u32* p = loadPicture(upath(f), 420, w, h)) { t = SDL_CreateTexture(ui.ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h); if (t) { SDL_UpdateTexture(t, nullptr, p, w * 4); SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear); } delete[] p; } return arts[f] = t;
}
// ---- search: a keyboard on the left, results on the right as you type
void App::openFind() { fnd = Find(); runFind(); go(S_FIND); }
void App::runFind() {
  fnd.hits.clear(); fnd.row = 0; scr[S_FIND] = 0; auto words = split(lower(fnd.text), ' '); bool any = false; for (auto& w : words) any |= !w.empty(); if (!any) return;
  for (int i = 0; i < (int)games.size(); i++) { if (!games[i].present) continue; std::string h = lower(games[i].name + " " + CONSOLES[games[i].con].name), t; for (char c : h) if (c != '\'' && c != ':' && c != '.') t += c; bool ok = true; for (auto& w : words) ok &= w.empty() || t.find(w) != t.npos; if (ok) fnd.hits.push_back(i); }
  std::string q = lower(fnd.text); std::stable_sort(fnd.hits.begin(), fnd.hits.end(), [&](int a, int b) { std::string x = lower(games[a].name), y = lower(games[b].name); bool p = x.rfind(q, 0) == 0, r = y.rfind(q, 0) == 0; return p != r ? p : x < y; });
}
void App::findScreen() {
  static const std::string K = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"; const int C = 6, N = (int)K.size() + 2; Find& f = fnd; std::string was = f.text; ui.rect({0, 0, 500, ui.H - 64}, panel); ui.text(F_HEAD, 34, 40, 24, "Search", ink);
  Rect box{40, 82, 420, 56}; ui.round(box, 12, white); std::string sh = f.text; while (ui.width(F_BODY, 26, sh) > 370) sh.erase(0, 1); ui.text(F_BODY, 26, 58, 93, sh + (SDL_GetTicks() / 500 % 2 ? "|" : ""), ink);
  bool typing = !ui.typed.empty(), enter = ui.keyHit[SDL_SCANCODE_RETURN] || ui.keyHit[SDL_SCANCODE_KP_ENTER], phys = typing || ui.keyHit[SDL_SCANCODE_BACKSPACE]; auto put = [&](char c) { if (f.text.size() < 30 && !(c == ' ' && f.text.empty())) f.text += c; };
  for (char c : ui.typed) if ((c & 0x80) == 0 && c >= 32) put(c); if (ui.keyHit[SDL_SCANCODE_BACKSPACE] && !f.text.empty()) f.text.pop_back(); int hitk = -1, openI = -1, n = (int)f.hits.size();
  if (!phys) {
    if (f.list) { if (ui.rep[B_DOWN]) f.row = std::min(n - 1, f.row + 1); if (ui.rep[B_UP]) f.row = std::max(0, f.row - 1); if (ui.rep[B_LEFT]) f.list = false; if (ui.hit[B_A]) openI = f.row; }
    else { int o = f.key; if (ui.rep[B_RIGHT]) { if (o % C == C - 1 || o == N - 1) f.list = n > 0; else f.key++; } if (ui.rep[B_LEFT] && o % C) f.key--; if (ui.rep[B_DOWN]) f.key = o + C < K.size() ? o + C : o < (int)K.size() ? (int)K.size() + (o % C >= 3) : o; if (ui.rep[B_UP]) f.key = o >= (int)K.size() ? (int)K.size() - C + (o == N - 1 ? 3 : 0) : std::max(o % C, o - C);
      if (ui.hit[B_A]) { if (enter) { if (n) openI = 0; } else hitk = f.key; } }
    if (ui.hit[B_X] && ui.pad && !f.text.empty()) f.text.pop_back();
  }
  for (int i = 0; i < N; i++) { bool wide = i >= (int)K.size(); int r = i / C; Rect b{40 + (wide ? (i - (int)K.size()) * 213.f : i % C * 71.f), 158 + (wide ? 6 : r) * 60.f, wide ? 207.f : 65.f, 54}; if (ui.clicked(b)) { f.key = i; f.list = false; hitk = i; } bool on = !f.list && i == f.key; ui.round(b, 12, on ? ink : shell); ui.text(F_BODY, wide ? 19 : 23, b.x + b.w / 2, b.y + (wide ? 14 : 11), wide ? (i == N - 1 ? "Delete" : "Space") : std::string(1, K[i]), on ? white : ink, 1); }
  if (hitk >= 0) { if (hitk == N - 1) { if (!f.text.empty()) f.text.pop_back(); } else put(hitk == N - 2 ? ' ' : K[hitk]); }
  if (f.text != was) { runFind(); n = (int)f.hits.size(); if (!n) f.list = false; }
  Rect a{530, 84, ui.W - 570, ui.H - 84 - 80}; ui.text(F_BODY, 20, 534, 42, f.text.empty() ? "Type part of a name. You can add a console too, such as \"zelda advance\"." : n ? fmt("%d game%s", n, n == 1 ? "" : "s") : "No games match", soft); float rh = 84; float& sc = scr[S_FIND]; if (f.list && (ui.rep[B_UP] || ui.rep[B_DOWN])) { sc = std::min(sc, f.row * rh); sc = std::max(sc, (f.row + 1) * rh - a.h); } if (a.has(ui.mx, ui.my)) sc -= ui.wheel * rh; sc = std::max(0.f, std::min(sc, std::max(0.f, n * rh - a.h))); ui.clip(&a);
  for (int i = 0; i < n; i++) { Rect q{a.x, a.y + i * rh - sc, a.w, rh - 8}; if (q.y > a.y + a.h || q.y + q.h < a.y) continue; Game& g = games[f.hits[i]]; if (ui.clicked(q) && a.has(ui.mx, ui.my)) { f.row = i; f.list = true; openI = i; } bool on = f.list && i == f.row; ui.round(q, 12, on ? ink : panel); Rect im{q.x + 10, q.y + 8, 68, 60}; SDL_Texture* t = artTex(g.art); if (t) { int w0, h0; SDL_QueryTexture(t, nullptr, nullptr, &w0, &h0); float k = std::min(im.w / w0, im.h / h0); ui.image(t, {im.x + (im.w - w0 * k) / 2, im.y + (im.h - h0 * k) / 2, w0 * k, h0 * k}); } else if ((t = thumb(g.crc))) showThumb(t, g.con, im); else { ui.round(im, 8, CONSOLES[g.con].colour); ui.text(F_HEAD, 16, im.x + im.w / 2, im.y + 20, CONSOLES[g.con].shortName, white, 1); }
    ui.text(F_BODY, 21, q.x + 94, q.y + 13, ui.fit(F_BODY, 21, g.name, q.w - 110), on ? white : ink); ui.text(F_BODY, 16, q.x + 94, q.y + 43, std::string(CONSOLES[g.con].name) + (CONSOLES[g.con].playable ? "" : " \xE2\x80\xA2 Not playable yet"), on ? 0xC9C8DA : soft); }
  ui.clip(nullptr); hints({{B_X, "Delete"}, {B_B, f.list ? "Keyboard" : "Back"}, {B_A, f.list ? "Play" : "Type"}}); if (ui.hit[B_B]) { if (f.list) f.list = false; else back(); return; } if (openI >= 0 && openI < n) { int g = f.hits[openI]; if (CONSOLES[games[g].con].playable) back(); open(g); }
}
// ---- while playing
static const char* LAYOUTS[] = {"Side by side", "Stacked", "One at a time"};
void App::pause() {
  int on = 0; for (auto& c : cheats.list) on += c.on; Rect a = frameUI(cur->name, std::string(CONSOLES[cur->con].name) + " \xE2\x80\xA2 " + playedFor(cur->played), true); int adj;
  std::vector<Row> r{{"Carry on playing", ""}, {"Save state", ""}, {"Load state", ""}, {"Cheats", on ? fmt("%d on", on) : ""}, {"Game speed", gb->realTime() ? "Can't change" : SPEED_NAMES[speed], !gb->realTime()}, {std::string(CONSOLES[cur->con].name) + " settings", ""}}; std::vector<int> id{0, 1, 2, 3, 4, 5}; const int nd = gb->discs(); if (nd > 1) { r.push_back({"Disc in the console", fmt("%d of %d", gb->disc() + 1, nd), true}); id.push_back(8); } if (cur->con == C_NDS) { r.insert(r.begin() + 1, {"Screen layout", LAYOUTS[dsLayout()], true}); id.insert(id.begin() + 1, 9); r.push_back({"Close the lid for a moment", ""}); id.push_back(10); } r.push_back({"Restart game", ""}); id.push_back(6); if (dlBusy() || intake.on || dlWaiting) { r.push_back({"Downloads", dlBusy() ? fmt("%d on the way", dlBusy()) : intake.on ? intake.hold ? "Waiting" : "Adding" : fmt("%d ready", dlWaiting)}); id.push_back(11); } r.push_back({"Save and close game", ""}); id.push_back(7);
  int i = rows(S_PAUSE, a, r, &adj, 56);
  hints({{B_B, "Carry on"}, {B_A, "Choose"}}); if (ui.hit[B_B] || ui.hit[B_P2] || i == 0) { back(); resume(); return; } if (i < 0) return; i = id[i];
  if (i == 1 || i == 2) { saving = i == 1; readSlots(); go(S_STATES); } if (i == 3) go(S_CHEATS); if (i == 4 && adj && !gb->realTime()) speed = std::max(0, std::min(SPEED_N - 1, speed + adj)); if (i == 5) { editCon = cur->con; sel[S_PROFILE] = 0; go(S_PROFILE); }
  if (i == 6) ask("Restart " + cur->name + "?", std::string("The game goes back to its title screen. In-game saves are kept") + (rew.steps() ? ", and rewinding will undo it." : "."), {"Keep playing", "Restart"}, [this](int k) { if (k) { gameLog.line("Game restarted"); pushRewind(); gb->reset(); cheats.refresh(); back(); resume(); } }); if (i == 7) { closeGame(); return; }
  if (i == 9) { int l = (dsLayout() + (adj < 0 ? 2 : 1)) % 3; std::error_code e; if (l == P().screens) { gameScreens = -1; fs::remove(layoutPath(), e); } else { gameScreens = l; fs::create_directories(data / "layouts", e); std::string s = std::to_string(l) + "\n"; writeFile(layoutPath(), s.data(), s.size()); } }      // kept for this game, unless it's what the settings say anyway
  if (i == 11) { sel[S_DOWNLOADS] = 0; go(S_DOWNLOADS); return; } if (i == 10) { back(); resume(); gb->shutLid(); toast("The lid is closed for a couple of seconds"); return; }
  if (i == 8 && nd > 1) { int d = (gb->disc() + (adj < 0 ? nd - 1 : 1)) % nd; if (gb->setDisc(d)) toast(fmt("Disc %d is in", d + 1)); else toast("That disc couldn't be read"); }
}
void App::states() {
  Rect a = frameUI(saving ? "Save state" : "Load state", saving ? "Pick a slot. The first one is also used by quick save." : gb->heavy() ? "Pick the moment to go back to." : "Loading can be undone: hold rewind straight afterwards.", true); int& s = sel[S_STATES]; if (ui.rep[B_RIGHT]) s = (s + 1) % 6; if (ui.rep[B_LEFT]) s = (s + 5) % 6; if (ui.rep[B_DOWN] || ui.rep[B_UP]) s = (s + 3) % 6;
  float cw = a.w / 3, h = std::min(a.h / 2, 270.f), iw = std::min(cw - 36, (h - 66) / .9f); int pick = -1;
  for (int i = 0; i < 6; i++) { Rect c{a.x + i % 3 * cw + 8, a.y + i / 3 * h + 6, cw - 16, h - 12}; if (ui.clicked(c)) { s = i; pick = i; } bool f = i == s; ui.round(c, 14, f ? ink : panel); Rect im{c.x + (c.w - iw) / 2, c.y + 10, iw, iw * .9f}; if (slots[i].tex) showThumb(slots[i].tex, cur->con, im); else { ui.rect(im, f ? 0x3B3D63 : shell); ui.text(F_BODY, 18, im.x + im.w / 2, im.y + im.h / 2 - 12, "Empty", f ? white : soft, 1); }
    ui.text(F_BODY, 17, c.x + c.w / 2, c.y + c.h - 32, (i ? fmt("%d", i + 1) : "Quick") + (slots[i].used ? " \xE2\x80\xA2 " + when(slots[i].when) : ""), f ? white : ink, 1); }
  hints({{B_B, "Back"}, {B_A, saving ? "Save here" : "Load"}}); if (ui.hit[B_B]) { back(); return; } if (ui.hit[B_A]) pick = s; if (pick < 0) return;
  auto save = [this](int p) { if (saveState(p)) { toast("Saved"); st = {S_LIBRARY, S_GAME}; resume(); } };
  if (saving) { if (slots[pick].used) ask("Replace this save?", "Saved " + when(slots[pick].when) + ".", {"Replace", "Cancel"}, [=](int k) { if (!k) save(pick); }); else save(pick); }
  else if (slots[pick].used && loadState(pick)) { toast("Loaded"); st = {S_LIBRARY, S_GAME}; resume(); }
}
void App::cheatList() {
  Rect a = frameUI("Cheats", "Find something like lives or money in the game's memory and change it, or type in a cheat code.", true); std::vector<Row> r{{"Find a value in the game", cheats.started ? fmt("%d left", (int)cheats.hits.size()) : ""}, {"Add a code", ""}};
  for (auto& c : cheats.list) { Row q; q.label = c.name; q.state = c.on; q.sub = c.genie ? std::string(CONSOLES[cur->con].playable && cur->con == C_MD && c.code.size() == 10 ? "Action Replay " : "Game Genie ") + c.code : c.code.empty() ? "Held at " + std::to_string(c.value) + ", memory " + cheats.label(c.addr) : std::string(cur->con == C_MD ? "Action Replay " : cur->con == C_GBA && c.code.size() == 12 ? "CodeBreaker " : "GameShark ") + c.code; r.push_back(q); }
  int i = rows(S_CHEATS, a, r, nullptr, 64), s = sel[S_CHEATS] - 2; bool isC = s >= 0 && s < (int)cheats.list.size();
  if (isC) { bool ed = cheats.list[s].code.empty(); if (ed) hints({{B_X, "Delete"}, {B_Y, "Change"}, {B_B, "Back"}, {B_A, "On/off"}}); else hints({{B_X, "Delete"}, {B_Y, "Rename"}, {B_B, "Back"}, {B_A, "On/off"}}); } else hints({{B_B, "Back"}, {B_A, "Choose"}});
  if (ui.hit[B_B]) { back(); return; } auto store = [this] { cheats.syncPatches(); cheats.save(cheatPath()); };
  if (i == 0) { go(S_SEARCH); return; }
  if (i == 1) { enter("Add a code", cheats.codeHelp(), cheats.hexCodes() ? 1 : 2, 17, "", [=](const std::string& t) { std::string e; if (!cheats.addCode(t, "", e)) { message("That code didn't work", e); return; } store(); sel[S_CHEATS] = (int)cheats.list.size() + 1; enter("Name this cheat", "So you can tell what it does later.", 2, 24, "", [=](const std::string& n) { if (!n.empty()) cheats.list.back().name = n; store(); }); }); return; }
  if (i >= 2) { cheats.list[i - 2].on ^= 1; store(); }
  if (isC && ui.hit[B_X]) { std::string n = cheats.list[s].name; ask("Delete " + n + "?", "", {"Delete", "Cancel"}, [=](int k) { if (!k && s < (int)cheats.list.size()) { cheats.list.erase(cheats.list.begin() + s); store(); } }); }
  if (isC && ui.hit[B_Y]) { Cheat& c = cheats.list[s]; auto ren = [=](const std::string& n) { if (!n.empty()) cheats.list[s].name = n; store(); }; if (!c.code.empty()) enter("Name this cheat", "", 2, 24, c.name, ren); else enter("Hold it at what value?", fmt("Up to %u.", valMax(c.type)), 0, 9, std::to_string(c.value), [=](const std::string& v) { cheats.list[s].value = std::min<u32>(valMax(cheats.list[s].type), strtoul(v.c_str(), nullptr, 10)); store(); enter("Name this cheat", "", 2, 24, cheats.list[s].name, ren); }); }
}
void App::search() {
  int nh = (int)cheats.hits.size(); std::string sub = !cheats.started ? "Type the number you can see in the game. If there's no number, such as a health bar, start with \"I can't see the number\"." : nh == 0 ? "Nothing matches any more. Start again, perhaps with a different kind of number." : nh <= 40 ? fmt("%d possible place%s. Pick one to change it, or narrow it down further.", nh, nh == 1 ? "" : "s") : fmt("%d possible places. Go back and play until the value changes, then come back here and say what happened to it.", nh);
  Rect a = frameUI("Find a value", sub, true); std::vector<Row> r; std::vector<int> id; auto add = [&](int k, const std::string& l, const std::string& v = "", bool adj = false) { r.push_back({l, v, adj}); id.push_back(k); };
  if (!cheats.started) { add(0, "It is exactly..."); add(1, "I can't see the number"); add(2, "Kind of number", cheats.typeName(cheats.type), true); }
  else { if (nh) { add(0, "It is now exactly..."); add(3, "It went up"); add(4, "It went down"); add(5, "It changed"); add(6, "It stayed the same"); add(8, "Go back and play"); } add(7, "Start again"); }
  int base = (int)r.size(); if (cheats.started && nh <= 200) for (u32 h : cheats.hits) { Row q; q.label = "Memory " + cheats.label(h); q.value = fmt("now %u", cheats.get(h, cheats.type)); r.push_back(q); id.push_back(100); }
  int adj, i = rows(S_SEARCH, a, r, &adj, 54); hints({{B_B, "Back"}, {B_A, "Choose"}}); if (ui.hit[B_B]) { back(); return; } if (i < 0) return;
  auto done = [this] { sel[S_SEARCH] = 0; scr[S_SEARCH] = 0; };
  switch (id[i]) {
    case 0: enter("What is the number?", fmt("Up to %u.", valMax(cheats.type)), 0, 9, "", [=](const std::string& t) { u32 v = strtoul(t.c_str(), nullptr, 10); if (v > valMax(cheats.type)) { message("That's too big for this kind of number", "Start again and choose a bigger kind of number."); return; } cheats.filter(CMP_EQ, v); done(); }); break;
    case 1: cheats.begin(); done(); break; case 2: cheats.nextType(adj); break;
    case 3: cheats.filter(CMP_UP, 0); done(); break; case 4: cheats.filter(CMP_DOWN, 0); done(); break; case 5: cheats.filter(CMP_CHANGED, 0); done(); break; case 6: cheats.filter(CMP_SAME, 0); done(); break; case 7: cheats.restart(); done(); break; case 8: done(); st = {S_LIBRARY, S_GAME}; resume(); break;
    default: { u32 h = cheats.hits[i - base]; int ty = cheats.type; u32 now = cheats.get(h, ty); enter("Hold it at what value?", fmt("It is %u now. You can go up to %u.", now, valMax(ty)), 0, 9, "", [=](const std::string& t) { Cheat c; c.type = ty; c.addr = h; c.value = std::min<u32>(valMax(ty), strtoul(t.c_str(), nullptr, 10)); c.name = "Memory " + cheats.label(h); cheats.list.push_back(c); cheats.save(cheatPath()); enter("Name this cheat", "For example LIVES or MONEY.", 2, 24, "", [=](const std::string& n) { if (!n.empty()) cheats.list.back().name = n; cheats.save(cheatPath()); back(); sel[S_CHEATS] = (int)cheats.list.size() + 1; toast("Cheat is on"); }); }); }
  }
}
// ---- settings
void App::settings() {
  static const char* LB[] = {"Automatic", "Controller", "Keyboard"};
  float pw = std::min(ui.W - 80, 940.f); Rect a{(ui.W - pw) / 2 + 24, 104, pw - 48, ui.H - 104 - 80}; std::vector<Row> r; static const int CS[] = {C_GB, C_GBC, C_GBA, C_NDS, C_PSP, C_MD, C_PS1, C_N64, C_PS2, C_GC, C_XBOX}; const int NC = 11; int todo = infoToDo(); Row gi; gi.label = "Update game info"; gi.sub = "Covers, details and descriptions for your games, and console logos"; int lgs = todo ? 0 : (int)logosToDo().size(); gi.value = todo ? fmt("%d to do", todo) : lgs ? fmt("%d logo%s to get", lgs, lgs == 1 ? "" : "s") : "Up to date"; r.push_back(gi); { int u = upd.state; Row q; q.label = "Check for updates"; q.sub = "You have version " APP_VERSION; q.value = u == U_CHECKING ? "Checking" : u == U_GETTING ? "Downloading" : u == U_FOUND || u == U_READY ? upd.ver + " is ready" : u == U_NONE ? "Up to date" : ""; r.push_back(q); Row v; v.label = "Install updates automatically"; v.sub = "When " APP_NAME " opens, never during a game"; v.value = autoUpdate ? "On" : "Off"; v.adj = true; r.push_back(v); Row d; d.label = "Downloads"; d.sub = "The browser, and how what you download is added"; int n = dlBusy(); d.value = n ? fmt("%d on the way", n) : intake.on ? "Adding" : dlWaiting ? fmt("%d ready", dlWaiting) : ""; r.push_back(d); } for (int c : CS) r.push_back({std::string(CONSOLES[c].name) + " settings", ""}); { int k1 = 0, k2 = 0, kx = 0; for (auto& b : findBios(base / "bios")) { k1 |= b.kind == BIOS_PS1; k2 |= b.kind == BIOS_PS2; kx |= b.kind == BIOS_XBOOT ? 1 : b.kind == BIOS_XBOX ? 2 : 0; } std::string v; for (auto& q : {std::make_pair(k1 != 0, "PS1"), std::make_pair(k2 != 0, "PS2"), std::make_pair(kx == 3, "Xbox")}) if (q.first) v += (v.empty() ? "" : ", ") + std::string(q.second); r.push_back({"BIOS files", v.empty() ? "None" : v}); } r.push_back({"Full screen", fullscreen ? "On" : "Off", true}); r.push_back({"Button labels", LB[ui.labels], true});
  Row g; g.label = "Game folder"; g.value = "Change"; g.sub = pstr(mainFolder()); r.push_back(g); r.push_back({"Add another folder", ""}); r.push_back({"Sort the roms folder by console", sortRoms ? "On" : "Off", true}); for (auto& f : folders) r.push_back({f, "Remove"});
  int adj, i = rows(S_SETTINGS, a, r, &adj, 64); hints({{B_B, "Library"}, {B_A, "Choose"}}); ui.text(F_BODY, 16, chipW > 0 ? chipW + 16 : 32, ui.H - 42, APP_NAME " " APP_VERSION, soft); if (ui.hit[B_B]) { tab = T_LIBRARY; sel[S_LIBRARY] = 0; buildView(); return; }
  if (i < 0) return; if (i == 0) { askInfo(); return; } if (i == 1) { if (upd.busy()) return; upOffered = false; if (upd.state == U_FOUND && installedCopy()) offerUpdate(); else if (upd.state != U_READY) checkUpdate(true); return; } if (i == 2) { autoUpdate = !autoUpdate; saveConfig(); return; } if (i == 3) { sel[S_DOWNLOADS] = 0; go(S_DOWNLOADS); return; } i -= 4; if (i < NC) { editCon = CS[i]; sel[S_PROFILE] = 0; go(S_PROFILE); return; } i -= NC; if (i == 0) { showBios(); return; } i += 3; if (i == 4) { fullscreen = !fullscreen; SDL_SetWindowFullscreen(ui.win, fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0); saveConfig(); }
  if (i == 5) { ui.labels = (ui.labels + (adj < 0 ? 2 : 1)) % 3; saveConfig(); } if (i == 6) chooseFolder(PICK_MAIN); if (i == 7) chooseFolder(PICK_EXTRA); if (i == 8) { sortRoms = !sortRoms; saveConfig(); if (sortRoms) scan(); }
  if (i >= 9) { int k = i - 9; ask("Remove this folder?", "Its games leave the library, but no files are deleted. Your saves and play time are kept.", {"Remove", "Cancel"}, [=](int q) { if (!q) { folders.erase(folders.begin() + k); saveConfig(); scan(); } }); }
}
void App::showBios() {
  auto all = findBios(base / "bios"); std::string t; bool boot = false, mb = false; for (auto& b : all) { t += (t.empty() ? "Found: " : "; ") + biosName(b); boot |= b.kind == BIOS_XBOOT; mb |= b.kind == BIOS_XBOX; } if (!t.empty()) t += ". "; if (boot != mb) t += boot ? "Xbox still needs a main BIOS. " : "Xbox still needs its boot ROM (512 bytes). ";
  message(all.empty() ? "No BIOS files yet" : fmt("%d BIOS file%s", (int)all.size(), all.size() == 1 ? "" : "s"), t + "PlayStation 2 and Xbox need them, from your own consoles. Put them in " + pstr(base / "bios") + ", or in the roms folder and they're moved there for you. Any names are fine.");
}
// Opens the folder picker in the current game folder
void App::chooseFolder(int what) { pickFor = what; std::error_code ec; fs::path p = mainFolder(); if (what == PICK_ART) p = artDir; browse = what != PICK_INSTALL && fs::is_directory(p, ec) ? p : fs::path(); listDirs(); sel[S_FOLDER] = 0; scr[S_FOLDER] = 0; go(S_FOLDER); }
void App::profile() {
  Profile& p = prof[editCon]; bool c = editCon != C_GB, md = editCon == C_MD, ps = editCon == C_PS1, n64 = editCon == C_N64, xb = editCon == C_XBOX, ds = editCon == C_NDS, psp = editCon == C_PSP, big2 = editCon == C_PS2 || editCon == C_GC || xb; Rect a = frameUI(std::string(CONSOLES[editCon].name) + " settings", "These apply to every " + std::string(CONSOLES[editCon].name) + " game.", gb != nullptr);
  static const char *SZ[] = {"Sharpest", "Fill height", "Stretch"}, *LK[] = {"Grey", "Pea green", "Berry", "Lagoon", "Night"}, *LC[] = {"Like the real screen", "Vivid"}, *RW[] = {"Off", "30 seconds", "1 minute", "3 minutes", "5 minutes"};
  std::vector<Row> r{{"Picture size", SZ[p.size], true}, {"Smooth picture", p.smooth ? "On" : "Off", true}, {"Fast-forward speed", SPEED_NAMES[p.fast], true}, {"Slow motion speed", SPEED_NAMES[p.slow], true}, {"Volume", p.volume ? fmt("%d%%", p.volume * 10) : "Off", true}, {"Rewind history", RW[p.rewind], true}, {"Carry on where I left off", p.resume ? "On" : "Off", true}, {"Buttons", ""}, {"Back to standard settings", ""}}; static const char* RG[] = {"Automatic", "Europe (50 Hz)", "America", "Japan"}; std::vector<int> id{0, 1, 3, 4, 5, 6, 7, 8, 9}; auto put = [&](int at, int k, const Row& q) { r.insert(r.begin() + at, q); id.insert(id.begin() + at, k); };
  if (big2) { r.erase(r.begin() + 5); id.erase(id.begin() + 5); static const char* SH[] = {"Original", "2x", "4x"}; put(2, 11, {"3D detail", SH[p.sharp], true}); put(3, 13, xb ? Row{"Skip the start-up animation", p.quick ? "On" : "Off", true} : Row{"Disc speed", p.quick ? "Faster" : "Original", true}); if (xb) for (int k : {3, 4}) { size_t i = std::find(id.begin(), id.end(), k) - id.begin(); r.erase(r.begin() + i); id.erase(id.begin() + i); } }
  if (ds || psp) { static const char* SH[] = {"Original", "2x", "4x"}; if (psp) { r.erase(r.begin() + 5); id.erase(id.begin() + 5); } put(2, 11, {"3D detail", SH[p.sharp], true}); if (ds) put(0, 17, {"Screen layout", LAYOUTS[p.screens], true}); }
  if (!ps && !n64 && !big2 && !ds && !psp) put(2, 2, {"Colours", c ? LC[p.look != 0] : LK[p.look], true}); if (md) { r.push_back({"Region", RG[p.region], true}); id.push_back(10); }
  if (n64) { static const char* SH[] = {"Original", "2x", "4x"}; put(2, 11, {"3D detail", SH[p.sharp], true}); }
  if (ps) { static const char* SH[] = {"Original", "2x", "4x"}; put(2, 11, {"3D detail", SH[p.sharp], true}); put(3, 12, {"Analogue sticks", p.analog ? "On" : "Off", true}); put(4, 13, {"Disc speed", p.quick ? "Faster" : "Original", true}); put(5, 14, {"BIOS", p.bios ? "Your own" : "Built in", true}); put(0, 15, {"Core", p.own ? "Ours (early)" : "Beetle PSX", true}); if (p.own) for (auto& q : r) if (q.label == "3D detail") { q.value = "Original only"; q.adj = false; } if (p.own) put(6, 16, {"Shorten black loading screens", p.hurry ? "On" : "Off", true}); }
  if (!gb && consoleFolder((Console)editCon)) { r.push_back({"Logo picture", logos.count(editCon) ? extOf(upath(logos[editCon])) == ".svg" ? "On" : "Your own" : "None"}); id.push_back(18); }
  int d, i = rows(S_PROFILE, a, r, &d, 56); hints({{B_B, "Back"}, {B_A, "Change"}}); if (ui.hit[B_B]) { saveConfig(); back(); return; } if (i < 0) return; i = id[i]; auto cyc = [&](int& v, int lo, int hi) { v += d; if (v > hi) v = lo; if (v < lo) v = hi; };
  switch (i) { case 0: cyc(p.size, 0, 2); break; case 1: p.smooth ^= 1; break; case 2: if (c) p.look = !p.look; else cyc(p.look, 0, 4); break; case 3: cyc(p.fast, 4, SPEED_N - 1); break; case 4: cyc(p.slow, 0, 2); break; case 5: p.volume = std::max(0, std::min(10, p.volume + d)); break; case 6: cyc(p.rewind, 0, 4); if (gb && editCon == cur->con) startRewind(); break; case 7: p.resume ^= 1; break; case 10: cyc(p.region, 0, 3); break; case 11: if (!(ps && p.own)) cyc(p.sharp, 0, 2); if ((big2 || ds || psp) && gb && editCon == cur->con) toast("Changes next time you start a game"); break; case 12: p.analog ^= 1; break; case 13: p.quick ^= 1; if (xb && gb && editCon == cur->con) toast("Changes next time you start a game"); break; case 16: p.hurry ^= 1; break; case 18: { auto pick = [this] { artFor = "\1"; chooseFolder(PICK_ART); }; const bool on = logos.count(editCon), std1 = on && extOf(upath(logos[editCon])) == ".svg"; std::vector<std::string> o; std::vector<int> what; if (!std1) { o.push_back("Get the console's own logo"); what.push_back(2); } o.push_back(on && !std1 ? "Choose another picture" : "Choose a picture"); what.push_back(0); if (on) { o.push_back("Show its name instead"); what.push_back(1); } o.push_back("Cancel"); what.push_back(3);
      ask("Logo picture", "It's shown on this console's tile in the library.", o, [this, pick, what](int k) { if (what[k] == 0) pick(); if (what[k] == 1) setLogo(editCon, {}); if (what[k] == 2) getLogo(editCon); }); break; } case 17: cyc(p.screens, 0, 2); if (gb && editCon == cur->con && gameScreens >= 0) toast("This game keeps its own layout. Change it in the pause menu"); break;
    case 15: p.own ^= 1; if (gb && editCon == cur->con && (p.own != 0) != ownCore) message("Changes next time you start a game", "Save in the game itself first. Memory cards work in both cores, but each has its own save states."); else if (p.own) message("Our own PlayStation core", "It's early, so expect some games to crash, glitch or not start. Switch back to Beetle PSX for those. Memory cards work in both, but each core has its own save states."); break;
    case 14: { p.bios ^= 1; if (p.bios) { bool any = false; for (auto& b : findBios(base / "bios")) any |= b.kind == BIOS_PS1; message(any ? "Using your own BIOS" : "No PlayStation BIOS found yet", any ? "It's used from the next time you start a game. If there are several, the one for the game's region is chosen." : "Until there is one, the built-in one is used. Put a copy from your own PlayStation in " + pstr(base / "bios") + ". Any name is fine, and a zip works too."); } break; } case 8: sel[S_BUTTONS] = 0; go(S_BUTTONS); break;
    case 9: ask("Go back to standard settings?", "This also resets the buttons for " + std::string(CONSOLES[editCon].name) + ".", {"Reset", "Cancel"}, [this](int k) { if (!k) { prof[editCon] = Profile(editCon); saveConfig(); applyProfile(); if (gb && editCon == cur->con) startRewind(); } }); }
  if (i != 8 && i != 9) { applyProfile(); saveConfig(); if (gb && i == 2 && !gb->big()) { std::vector<u8> t(gb->stateSize()); bool dirty = gb->sramDirty; gb->saveState(t.data()); gb->muted = true; gb->runFrame(); gb->runFrame(); gb->muted = false; gb->loadState(t.data()); gb->sramDirty = dirty; } }
}
void App::buttons() {
  Profile& p = prof[editCon]; Rect a = frameUI(std::string(CONSOLES[editCon].name) + " buttons", bindAct >= 0 ? "Press the button or key you want. Wait to leave it as it is." : editCon == C_GB || editCon == C_GBC ? "View + R1 always quick saves, View + L1 quick loads, and View + Menu pauses." : editCon == C_N64 ? "The right stick is the C buttons. Hold View for the extras: R1 fast-forward, L1 rewind, R2 quick save, L2 quick load, Menu pause." : editCon == C_NDS ? "The right stick moves the pointer. You can also touch the lower screen. Hold View for the extras: R1 fast-forward, L1 rewind, R2 quick save, L2 quick load, Menu pause." : editCon == C_XBOX ? "Hold View for the extras: R2 quick save, L2 quick load, Menu pause." : editCon == C_PS2 || editCon == C_GC || editCon == C_PSP ? "Hold View for the extras: R1 fast-forward, R2 quick save, L2 quick load, Menu pause." : editCon == C_PS1 ? "Hold View for the extras: R1 fast-forward, L1 rewind, R2 quick save, L2 quick load, Menu pause." : "View + R2 always quick saves, View + L2 quick loads, and View + Menu pauses.", gb != nullptr);
  if (bindAct >= 0) {
    bindWait -= ui.dt; int k = ui.lastKey, b = ui.lastBtn; auto ev = [&](int* m, int v) { for (int i = 0; i < A_N; i++) if (i != bindAct && actUsed(editCon, i) && m[i] == v) m[i] = m[bindAct]; m[bindAct] = v; }; if (k > 0 && k != SDL_SCANCODE_ESCAPE) ev(p.key, k); if (b >= 0) ev(p.pad, b); if (k > 0 || b >= 0 || bindWait <= 0) { bindAct = -1; saveConfig(); ui.eat(); }
  }
  std::vector<Row> r; static const int ORD[A_N] = {A_UP, A_DOWN, A_LEFT, A_RIGHT, A_A, A_B, A_C, A_X, A_Y, A_Z, A_L, A_R, A_L2, A_R2, A_L3, A_R3, A_START, A_SELECT, A_FAST, A_FASTLOCK, A_SLOW, A_REWIND, A_MENU, A_QSAVE, A_QLOAD}; std::vector<int> id; for (int i : ORD) if (actUsed(editCon, i)) { id.push_back(i); std::string v = i == bindAct ? fmt("Press a button or key... %d", (int)std::ceil(bindWait)) : (p.pad[i] < 0 ? std::string() : std::string(BTN_NAMES[p.pad[i]]) + "  /  ") + SDL_GetScancodeName((SDL_Scancode)p.key[i]); r.push_back({actName(editCon, i), v}); }
  a.h -= 34; ui.text(F_BODY, 17, a.x + 8, a.y + a.h + 10, editCon == C_XBOX ? "Back buttons: L4 pause menu, R5 quick save." : editCon == C_PS2 || editCon == C_GC || editCon == C_PSP ? "Back buttons: L4 pause menu, R4 fast-forward, R5 quick save." : "Back buttons: L4 pause menu, R4 fast-forward, L5 rewind, R5 quick save.", soft);
  int keep = sel[S_BUTTONS]; int i = rows(S_BUTTONS, a, r, nullptr, 50); if (bindAct >= 0) { sel[S_BUTTONS] = keep; hints({}); return; } hints({{B_B, "Back"}, {B_A, "Change"}}); if (ui.hit[B_B]) { back(); return; } if (i >= 0) { bindAct = id[i]; bindWait = 5; ui.eat(); }
}
void App::listDirs() {
  dirs.clear(); std::error_code ec; auto addIf = [&](const fs::path& p) { std::error_code e; if (!p.empty() && fs::is_directory(p, e) && std::find(dirs.begin(), dirs.end(), p) == dirs.end()) dirs.push_back(p); };
  if (browse.empty()) {
#ifdef _WIN32
    if (auto h = getenv("USERPROFILE")) for (auto s : {"Downloads", "Documents", "Desktop", ""}) addIf(upath(h) / s); for (char c = 'A'; c <= 'Z'; c++) addIf(std::string(1, c) + ":\\");
#else
    if (auto h = getenv("HOME")) for (auto s : {"Downloads", "Emulation/roms", "Games", "Documents", ""}) addIf(upath(h) / s); if (auto u = getenv("USER")) for (auto r : {"/run/media/", "/media/"}) { for (fs::directory_iterator it(std::string(r) + u, ec), e; !ec && it != e; it.increment(ec)) addIf(it->path()); } for (fs::directory_iterator it("/run/media", ec), e; !ec && it != e; it.increment(ec)) addIf(it->path()); addIf("/");
#endif
    return;
  }
  for (fs::directory_iterator it(browse, fs::directory_options::skip_permission_denied, ec), e; !ec && it != e; it.increment(ec)) { std::string n = pstr(it->path().filename()); if (!n.empty() && n[0] != '.' && n[0] != '$') addIf(it->path()); }
  std::error_code ed; if (pickFor == PICK_ART) for (fs::directory_iterator it(browse, fs::directory_options::skip_permission_denied, ed), e; !ed && it != e; it.increment(ed)) if (isPicture(it->path()) && pstr(it->path().filename())[0] != '.') dirs.push_back(it->path());
  std::sort(dirs.begin(), dirs.end(), [](const fs::path& x, const fs::path& y) { return lower(pstr(x)) < lower(pstr(y)); });
}
void App::folder() {
  Rect a = frameUI(pickFor == PICK_ART ? artFor[0] == 1 ? "Choose a logo picture" : "Choose box art" : pickFor == PICK_INSTALL ? "Install games" : pickFor == PICK_MAIN ? "Choose your game folder" : "Add another folder", browse.empty() && pickFor == PICK_ART ? "Find a picture, such as a PNG or JPG file." : browse.empty() && pickFor == PICK_INSTALL ? "Find the folder your games are in now. Folders inside it are included." : browse.empty() ? "Pick a place to start. Folders inside the one you choose are included." : pstr(browse), false); std::vector<Row> r; if (!browse.empty() && pickFor != PICK_ART) r.push_back({pickFor == PICK_INSTALL ? "Install the games in this folder" : "Use this folder", ""}); const int dn = pickFor == PICK_INSTALL && browse.empty() && dlWaiting ? dlWaiting : 0; if (dn) r.push_back({"Your downloads", fmt("%d ready", dn)}); int o = (int)r.size(); for (auto& d : dirs) { std::string n = browse.empty() ? pstr(d) : pstr(d.filename()); while (n.size() > 3 && n.back() == '/') n.pop_back(); r.push_back({n, pickFor == PICK_ART && isPicture(d) ? "Use" : ">"}); }
  if (pickFor == PICK_ART) { a.w -= 330; int k = sel[S_FOLDER]; Rect pv{a.x + a.w + 20, a.y, 300, 300}; ui.round(pv, 12, panel); SDL_Texture* t = k < (int)dirs.size() && isPicture(dirs[k]) ? artTex(pstr(dirs[k])) : nullptr; if (t) { int w0, h0; SDL_QueryTexture(t, nullptr, nullptr, &w0, &h0); float z = std::min(280.f / w0, 280.f / h0); ui.image(t, {pv.x + (300 - w0 * z) / 2, pv.y + (300 - h0 * z) / 2, w0 * z, h0 * z}); } else ui.text(F_BODY, 18, pv.x + 150, pv.y + 136, "Preview", line, 1); }
  int i = rows(S_FOLDER, a, r, nullptr, 54); hints({{B_B, browse.empty() ? "Cancel" : "Up a level"}, {B_A, "Choose"}});
  auto to = [&](fs::path p) { browse = p; listDirs(); sel[S_FOLDER] = 0; scr[S_FOLDER] = 0; };
  if (ui.hit[B_B]) { if (browse.empty()) { back(); return; } fs::path u = browse; if (u.filename().empty()) u = u.parent_path(); fs::path q = u.parent_path(); to(q == u || q == browse ? fs::path() : q); return; }
  if (i < 0) return; if (i < o && dn) { browse = base / "downloads"; } if (i < o && pickFor == PICK_INSTALL) { findInstall(browse); return; } if (i < o) { std::string f = pstr(browse); std::error_code ec; auto same = [&](const fs::path& q) { return fs::equivalent(q, browse, ec); };
    if (pickFor == PICK_MAIN) { mainDir = same(base / "roms") ? "" : f; folders.erase(std::remove_if(folders.begin(), folders.end(), [&](const std::string& q) { return same(upath(q)); }), folders.end()); }
    else if (!same(mainFolder()) && std::none_of(folders.begin(), folders.end(), [&](const std::string& q) { return same(upath(q)); })) folders.push_back(f);
    saveConfig(); tab = T_LIBRARY; shelf = -1; st = {S_LIBRARY}; ui.eat(); lastSeen.clear(); lookAgain(); return; } if (pickFor == PICK_ART && isPicture(dirs[i - o])) { fs::path p = dirs[i - o]; if (!artTex(pstr(p))) { message("That picture can't be used", "It may be damaged. Try a PNG or JPG file."); return; } artDir = p.parent_path(); if (artFor[0] == 1) { back(); setLogo(editCon, p); return; } st = {S_LIBRARY}; if (!infoPath.empty()) st.push_back(S_INFO); ui.eat(); setArt(artFor, p); return; } to(dirs[i - o]);
}
