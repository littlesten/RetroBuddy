#include "ui.h"
#include "fonts.h"
#include <cmath>
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"
const char* BTN_NAMES[B_N] = {"A", "B", "X", "Y", "View", "Menu", "L1", "R1", "L2", "R2", "L3", "R3", "D-pad up", "D-pad down", "D-pad left", "D-pad right", "R4", "L4", "R5", "L5"};
static const SDL_GameControllerButton SDLB[B_N] = {SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y, SDL_CONTROLLER_BUTTON_BACK, SDL_CONTROLLER_BUTTON_START, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_INVALID, SDL_CONTROLLER_BUTTON_INVALID, SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_CONTROLLER_BUTTON_RIGHTSTICK, SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, SDL_CONTROLLER_BUTTON_PADDLE1, SDL_CONTROLLER_BUTTON_PADDLE2, SDL_CONTROLLER_BUTTON_PADDLE3, SDL_CONTROLLER_BUTTON_PADDLE4};
bool onSteamDeck();
bool UI::init(const char* title, bool full) {
  SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1"); SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1"); SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0"); SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0"); SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");
  if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_AUDIO)) { if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER)) return false; }
  win = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 1280, 800, SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (full ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
  if (!win) return false; SDL_SetWindowMinimumSize(win, 640, 400);
  ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC); if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE); if (!ren) return false;
  SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
  const int N = 128; std::vector<u32> p(N * N); for (int y = 0; y < N; y++) for (int x = 0; x < N; x++) { float d = std::hypot(x + .5f - N / 2, y + .5f - N / 2), a = std::max(0.f, std::min(1.f, (N / 2 - d) / 2.5f)); p[y * N + x] = 0xFFFFFF | (u32)(a * 255) << 24; }
  disc = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, N, N); SDL_UpdateTexture(disc, nullptr, p.data(), N * 4); SDL_SetTextureBlendMode(disc, SDL_BLENDMODE_BLEND);
  deck = onSteamDeck(); SDL_StartTextInput(); padsOpen(); return true;
}
// Small knocks to the mouse or trackpad don't count, so the labels don't flicker. Touching the screen leaves them alone.
void UI::mouseUsed(bool touch, float amount) { if (touch) { mouse = false; return; } mmove += amount; if (mmove > 14) { pad = false; mouse = true; midle = 0; } }
// The mouse pointer: put away in games once it's still, and in the menus as soon as the controller is used. Moving the mouse brings it back.
void UI::pointer(bool game) { midle += dt; bool show = mouse ? midle < (game ? 1.5f : deck ? 4.f : 1e9f) : !(game || pad || deck); if (show != (shownPtr == 1) || shownPtr < 0) { SDL_ShowCursor(show ? SDL_ENABLE : SDL_DISABLE); shownPtr = show;
#ifdef RB_TEST
  fprintf(stderr, "pointer %s\n", show ? "shown" : "hidden");
#endif
  } }
void UI::sawKey() { pad = false; mouse = false; if (!padSeen) keyNoPad = true; }
bool onSteamDeck() {
  const char* e = SDL_getenv("SteamDeck"); if (e && *e == '1') return true;
#ifdef __linux__
  for (auto& l : readLines("/sys/devices/virtual/dmi/id/product_name")) if (l.find("Jupiter") != l.npos || l.find("Galileo") != l.npos) return true;
#endif
  return false;
}
void UI::padsOpen() { for (auto p : pads) SDL_GameControllerClose(p); pads.clear(); for (int i = 0; i < SDL_NumJoysticks(); i++) if (SDL_IsGameController(i)) if (auto p = SDL_GameControllerOpen(i)) pads.push_back(p); }
int UI::backKey(int k) { return k == SDL_SCANCODE_F6 ? B_P2 : k == SDL_SCANCODE_F7 ? B_P1 : k == SDL_SCANCODE_F9 ? B_P4 : k == SDL_SCANCODE_F10 ? B_P3 : -1; }
void UI::poll() {
  eat(); keyEv.clear(); wheel = 0; dropped.clear(); SDL_Event e; mclock += dt; if (mclock > .4f) { mclock = 0; mmove = 0; } mheld = SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK;
  while (SDL_PollEvent(&e)) switch (e.type) {
    case SDL_QUIT: quit = true; break;
    case SDL_KEYDOWN: if (keyEv.size() < 64) keyEv.push_back({e.key.keysym.scancode, e.key.keysym.mod}); if (!e.key.repeat && e.key.keysym.scancode < SDL_NUM_SCANCODES) { keyHit[e.key.keysym.scancode] = true; if (backKey(e.key.keysym.scancode) < 0) { lastKey = e.key.keysym.scancode; sawKey(); } } break;
    case SDL_TEXTINPUT: typed += e.text.text; break;
    case SDL_MOUSEBUTTONDOWN: if (e.button.button == 1) click = true; mouseUsed(e.button.which == SDL_TOUCH_MOUSEID, 100); [[fallthrough]];
    case SDL_MOUSEMOTION: { if (e.type == SDL_MOUSEMOTION) mouseUsed(e.motion.which == SDL_TOUCH_MOUSEID, (float)(std::abs(e.motion.xrel) + std::abs(e.motion.yrel))); int ww, wh, rw, rh; SDL_GetWindowSize(win, &ww, &wh); SDL_GetRendererOutputSize(ren, &rw, &rh); int x = e.type == SDL_MOUSEMOTION ? e.motion.x : e.button.x, y = e.type == SDL_MOUSEMOTION ? e.motion.y : e.button.y; mx = x * (float)rw / ww / S; my = y * (float)rh / wh / S; break; }
    case SDL_MOUSEWHEEL: wheel += e.wheel.y; mouseUsed(e.wheel.which == SDL_TOUCH_MOUSEID, 100); break;
    case SDL_CONTROLLERDEVICEADDED: case SDL_CONTROLLERDEVICEREMOVED: padsOpen(); break;
    case SDL_DROPFILE: dropped.push_back(e.drop.file); SDL_free(e.drop.file); break;
    case SDL_RENDER_TARGETS_RESET: case SDL_RENDER_DEVICE_RESET: for (auto& a : atl) SDL_DestroyTexture(a.second.t); atl.clear(); break;
  }
  const Uint8* k = SDL_GetKeyboardState(nullptr); for (int i = 0; i < SDL_NUM_SCANCODES; i++) key[i] = k[i];
#ifdef RB_TEST
  extern void testInput(UI&); testInput(*this);
#endif
  for (int i = 0; i < 4; i++) { static const SDL_GameControllerAxis AX[4] = {SDL_CONTROLLER_AXIS_LEFTX, SDL_CONTROLLER_AXIS_LEFTY, SDL_CONTROLLER_AXIS_RIGHTX, SDL_CONTROLLER_AXIS_RIGHTY}; int v = 0; for (auto p : pads) { int q = SDL_GameControllerGetAxis(p, AX[i]); if (std::abs(q) > std::abs(v)) v = q; } axis[i] = (s16)v; }
  for (int i = 0; i < 2; i++) { int v = 0; for (auto p : pads) v = std::max(v, (int)SDL_GameControllerGetAxis(p, i ? SDL_CONTROLLER_AXIS_TRIGGERRIGHT : SDL_CONTROLLER_AXIS_TRIGGERLEFT)); trig[i] = (s16)(v < 1500 ? 0 : v); }
#ifdef RB_TEST
  extern int testAxis[6]; for (int i = 0; i < 6; i++) if (testAxis[i]) (i < 4 ? axis[i] : trig[i - 4]) = (s16)testAxis[i];
#endif
  for (int b = 0; b < B_N; b++) {
    bool d = false; flat[b] = false;
    for (auto p : pads) {
      if (b == B_L2) d |= SDL_GameControllerGetAxis(p, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 9000; else if (b == B_R2) d |= SDL_GameControllerGetAxis(p, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 9000;
      else d |= SDL_GameControllerGetButton(p, SDLB[b]);
      flat[b] = d; int ax = SDL_GameControllerGetAxis(p, SDL_CONTROLLER_AXIS_LEFTX), ay = SDL_GameControllerGetAxis(p, SDL_CONTROLLER_AXIS_LEFTY); const int T = 15000;
      if (b == B_LEFT) d |= ax < -T; if (b == B_RIGHT) d |= ax > T; if (b == B_UP) d |= ay < -T; if (b == B_DOWN) d |= ay > T;
    }
#ifdef RB_TEST
    extern bool testBtn[B_N]; d |= testBtn[b]; flat[b] |= testBtn[b];
#endif
    bool viaKey = false; for (int k : {SDL_SCANCODE_F6, SDL_SCANCODE_F7, SDL_SCANCODE_F9, SDL_SCANCODE_F10}) if (backKey(k) == b && key[k]) d = viaKey = true;
    was[b] = down[b]; down[b] = d; if (d && viaKey) { if (!was[b]) { hit[b] = true; lastBtn = b; } continue; } if (d && !was[b]) { hit[b] = true; pad = padSeen = true; mouse = false; mmove = 0; lastBtn = b; }
  }
  // keyboard equivalents for getting around the menus
  static const int NK[][2] = {{SDL_SCANCODE_RETURN, B_A}, {SDL_SCANCODE_ESCAPE, B_B}, {SDL_SCANCODE_X, B_X}, {SDL_SCANCODE_Y, B_Y}, {SDL_SCANCODE_F1, B_START}, {SDL_SCANCODE_F2, B_R2}, {SDL_SCANCODE_F3, B_L2}, {SDL_SCANCODE_F4, B_R3}, {SDL_SCANCODE_F5, B_VIEW}, {SDL_SCANCODE_Q, B_L1}, {SDL_SCANCODE_E, B_R1}, {SDL_SCANCODE_UP, B_UP}, {SDL_SCANCODE_DOWN, B_DOWN}, {SDL_SCANCODE_LEFT, B_LEFT}, {SDL_SCANCODE_RIGHT, B_RIGHT}};
  bool nk[B_N] = {}; for (auto& q : NK) { nk[q[1]] |= key[q[0]]; if (keyHit[q[0]]) hit[q[1]] = true; }
  for (int b : {B_UP, B_DOWN, B_LEFT, B_RIGHT}) {
    bool h = down[b] || nk[b]; rep[b] = hit[b]; float o = held[b]; held[b] = h ? held[b] + dt : 0;
    if (h && held[b] > .38f && (int)((held[b] - .38f) / .07f) != (int)((o - .38f) / .07f)) rep[b] = true;
  }
}
void UI::begin(u32 bg) {
  int w, h; SDL_SetRenderTarget(ren, nullptr); SDL_GetRendererOutputSize(ren, &w, &h); if (aside && (!asideT || asideW != w || asideH != h)) { if (asideT) SDL_DestroyTexture(asideT); asideT = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, asideW = w, asideH = h); if (asideT) SDL_SetTextureBlendMode(asideT, SDL_BLENDMODE_NONE); } if (!aside && asideT) { SDL_DestroyTexture(asideT); asideT = nullptr; } if (asideT) SDL_SetRenderTarget(ren, asideT); float s = std::min(w / 1280.f, h / 720.f); if (std::fabs(s - S) > .001f) { S = s; for (auto& a : atl) SDL_DestroyTexture(a.second.t); atl.clear(); }
  W = w / S; H = h / S; SDL_RenderSetClipRect(ren, nullptr); SDL_SetRenderDrawColor(ren, bg >> 16, bg >> 8 & 255, bg & 255, 255); SDL_RenderClear(ren);
}
void UI::end() { if (asideT) { SDL_SetRenderTarget(ren, nullptr); SDL_RenderSetClipRect(ren, nullptr); SDL_RenderCopy(ren, asideT, nullptr, nullptr); } SDL_RenderPresent(ren); }
void UI::copyOut(SDL_Rect r, std::vector<u32>& to) { to.assign((size_t)r.w * r.h, 0); if (r.w > 0 && r.h > 0) SDL_RenderReadPixels(ren, &r, SDL_PIXELFORMAT_ABGR8888, to.data(), r.w * 4); }
void UI::rect(Rect r, u32 c, int a) { int x = (int)std::lround(r.x * S), y = (int)std::lround(r.y * S); SDL_Rect q{x, y, (int)std::lround((r.x + r.w) * S) - x, (int)std::lround((r.y + r.h) * S) - y}; SDL_SetRenderDrawColor(ren, c >> 16, c >> 8 & 255, c & 255, a); SDL_RenderFillRect(ren, &q); }
void UI::round(Rect r, float rad, u32 c, int a) {
  rad = std::min(rad, std::min(r.w, r.h) / 2); SDL_Rect o{(int)std::lround(r.x * S), (int)std::lround(r.y * S), (int)std::lround((r.x + r.w) * S), (int)std::lround((r.y + r.h) * S)}; int R = (int)std::lround(rad * S), w = o.w - o.x, h = o.h - o.y;
  SDL_SetTextureColorMod(disc, c >> 16, c >> 8 & 255, c & 255); SDL_SetTextureAlphaMod(disc, a);
  for (int i = 0; i < 4 && R > 0; i++) { SDL_Rect s{i & 1 ? 64 : 0, i & 2 ? 64 : 0, 64, 64}, d{i & 1 ? o.w - R : o.x, i & 2 ? o.h - R : o.y, R, R}; SDL_RenderCopy(ren, disc, &s, &d); }
  SDL_SetRenderDrawColor(ren, c >> 16, c >> 8 & 255, c & 255, a); SDL_Rect q[3] = {{o.x + R, o.y, w - 2 * R, h}, {o.x, o.y + R, R, h - 2 * R}, {o.w - R, o.y + R, R, h - 2 * R}}; for (auto& z : q) if (z.w > 0 && z.h > 0) SDL_RenderFillRect(ren, &z);
}
void UI::outline(Rect r, float rad, float t, u32 c, u32 in) { round({r.x - t, r.y - t, r.w + 2 * t, r.h + 2 * t}, rad + t, c); round(r, rad, in); }
void UI::clip(const Rect* r) { if (!r) { SDL_RenderSetClipRect(ren, nullptr); return; } SDL_Rect q{(int)(r->x * S), (int)(r->y * S), (int)(r->w * S), (int)(r->h * S)}; SDL_RenderSetClipRect(ren, &q); }
void UI::image(SDL_Texture* t, Rect r) { SDL_FRect q = px(r); SDL_RenderCopyF(ren, t, nullptr, &q); }
std::vector<int> UI::decode(const std::string& s) {
  std::vector<int> v; for (size_t i = 0; i < s.size();) {
    u8 c = s[i]; int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4, u = n == 1 ? c : c & (0xFF >> (n + 1)); for (int k = 1; k < n && i + k < s.size(); k++) u = u << 6 | (s[i + k] & 63); i += n;
    if (u == 0x2013 || u == 0x2014) u = 1; else if (u == 0x2019 || u == 0x2018) u = 2; else if (u == 0x2026) u = 3; else if (u == 0x2022) u = 4; else if (u > 255) u = '?'; v.push_back(u);
  } return v;
}
UI::Atlas& UI::atlas(Font f, float size) {
  int p = std::max(6, (int)std::lround(size * S)), k = f * 1000 + p; auto it = atl.find(k); if (it != atl.end()) return it->second;
  if (atl.size() > 60) { for (auto& a : atl) SDL_DestroyTexture(a.second.t); atl.clear(); }
  Atlas& A = atl[k]; stbtt_fontinfo fi; const u8* d = f == F_HEAD ? font_head : font_body; stbtt_InitFont(&fi, d, 0); float sc = stbtt_ScaleForMappingEmToPixels(&fi, p);
  int as, de, lg; stbtt_GetFontVMetrics(&fi, &as, &de, &lg); A.asc = as * sc; A.inv = 1 / S;
  int TW = p > 40 ? 2048 : 1024, x = 1, y = 1, rh = 0; std::vector<u32> px((size_t)TW * TW, 0xFFFFFF);
  for (int c = 0; c < 256; c++) {
    int u = c == 1 ? 0x2013 : c == 2 ? 0x2019 : c == 3 ? 0x2026 : c == 4 ? 0x2022 : c, w = 0, h = 0, ox = 0, oy = 0, adv, lsb; stbtt_GetCodepointHMetrics(&fi, u, &adv, &lsb); auto& g = A.g[c]; g = {{0, 0, 0, 0}, 0, 0, adv * sc};
    if (c > 4 && c < 33) continue; u8* b = stbtt_GetCodepointBitmap(&fi, sc, sc, u, &w, &h, &ox, &oy); if (!b) continue;
    if (x + w + 1 >= TW) { x = 1; y += rh + 1; rh = 0; } if (y + h + 1 >= TW) { stbtt_FreeBitmap(b, nullptr); continue; }
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) px[(size_t)(y + j) * TW + x + i] = 0xFFFFFF | (u32)b[j * w + i] << 24;
    g.r = {x, y, w, h}; g.ox = ox; g.oy = oy; x += w + 1; rh = std::max(rh, h); stbtt_FreeBitmap(b, nullptr);
  }
  A.t = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, TW, TW); SDL_UpdateTexture(A.t, nullptr, px.data(), TW * 4); SDL_SetTextureBlendMode(A.t, SDL_BLENDMODE_BLEND); SDL_SetTextureScaleMode(A.t, SDL_ScaleModeNearest); return A;
}
float UI::width(Font f, float size, const std::string& s) { Atlas& A = atlas(f, size); float w = 0; for (int c : decode(s)) w += A.g[c].adv; return w / S; }
std::string UI::fit(Font f, float size, const std::string& s, float w) { if (width(f, size, s) <= w) return s; std::string t = s; while (!t.empty() && width(f, size, t + "\xE2\x80\xA6") > w) { while (t.size() > 1 && ((u8)t.back() & 0xC0) == 0x80) t.pop_back(); t.pop_back(); } while (!t.empty() && t.back() == ' ') t.pop_back(); return t + "\xE2\x80\xA6"; }
std::vector<std::string> UI::wrap(Font f, float size, const std::string& s, float w) { std::vector<std::string> v; std::string l; for (auto& k : split(s, ' ')) { std::string t = l.empty() ? k : l + " " + k; if (!l.empty() && width(f, size, t) > w) { v.push_back(l); l = k; } else l = t; } if (!l.empty()) v.push_back(l); return v; }
float UI::text(Font f, float size, float x, float y, const std::string& s, u32 c, int al, int a) {
  Atlas& A = atlas(f, size); float w = 0; auto d = decode(s); for (int k : d) w += A.g[k].adv; float X = std::round(x * S - (al == 1 ? w / 2 : al == 2 ? w : 0)), Y = std::round(y * S + A.asc);
  SDL_SetTextureColorMod(A.t, c >> 16, c >> 8 & 255, c & 255); SDL_SetTextureAlphaMod(A.t, a);
  for (int k : d) { auto& g = A.g[k]; if (g.r.w) { SDL_Rect q{(int)std::round(X + g.ox), (int)(Y + g.oy), g.r.w, g.r.h}; SDL_RenderCopy(ren, A.t, &g.r, &q); } X += g.adv; } return w / S;
}
