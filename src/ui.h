#pragma once
#include <SDL.h>
#include "util.h"
// Buttons as the Steam Deck names them. Triggers are treated as buttons.
enum Btn { B_A, B_B, B_X, B_Y, B_VIEW, B_START, B_L1, B_R1, B_L2, B_R2, B_L3, B_R3, B_UP, B_DOWN, B_LEFT, B_RIGHT, B_P1, B_P2, B_P3, B_P4, B_N };
extern const char* BTN_NAMES[B_N];
namespace col { const u32 shell = 0xCDC8BE, panel = 0xDDD9D0, raise = 0xECE9E2, line = 0xB1ABA0, ink = 0x26284A, soft = 0x5C5B6B, berry = 0x9C1F55, white = 0xFFFFFF, night = 0x14152A; }
enum Font { F_HEAD, F_BODY };
struct Rect { float x, y, w, h; bool has(float a, float b) const { return a >= x && a < x + w && b >= y && b < y + h; } };
struct UI {
  SDL_Window* win = nullptr; SDL_Renderer* ren = nullptr; float S = 1, W = 1280, H = 800;
  // input this frame
  bool down[B_N] = {}, was[B_N] = {}, hit[B_N] = {}, rep[B_N] = {}; float held[B_N] = {}; s16 axis[4] = {}, trig[2] = {}; bool flat[B_N] = {};      // axis: both sticks; flat: the D-pad itself, without the stick standing in for it
  bool key[SDL_NUM_SCANCODES] = {}, keyHit[SDL_NUM_SCANCODES] = {}; std::string typed; std::vector<std::pair<int, int>> keyEv;      // keyEv: keys with their Ctrl, Shift and Alt, repeats included
  float mx = -1, my = -1, wheel = 0; bool click = false;
  // which labels to show: the controller's or the keyboard's
  bool pad = false, padSeen = false, deck = false, mouse = false, mheld = false, keyNoPad = false; int labels = 0; float mmove = 0, mclock = 0, midle = 0; int shownPtr = -1;
  bool showPad() const { return labels == 1 || (labels == 0 && (pad || (deck && !padSeen))); }
  int lastKey = 0, lastBtn = -1;
  std::vector<std::string> dropped; bool quit = false; float dt = 0;
  bool init(const char* title, bool full); void poll(); void mouseUsed(bool touch, float amount); void sawKey(); void pointer(bool game); void begin(u32 bg); void end(); void padsOpen();
  static int backKey(int scancode);      // the Deck's back buttons arrive from our Steam layout as F6, F7, F9 and F10
  void eat() { for (int i = 0; i < B_N; i++) hit[i] = rep[i] = false; click = false; typed.clear(); std::fill(std::begin(keyHit), std::end(keyHit), false); lastKey = 0; lastBtn = -1; }
  // drawing, in units where the window is about 1280 x 800
  void rect(Rect r, u32 c, int a = 255); void round(Rect r, float rad, u32 c, int a = 255); void outline(Rect r, float rad, float t, u32 c, u32 inside);
  float text(Font f, float size, float x, float y, const std::string& s, u32 c, int align = 0, int a = 255);   // y = top of the line; align 0 left, 1 centre, 2 right
  float width(Font f, float size, const std::string& s); std::string fit(Font f, float size, const std::string& s, float w);
  std::vector<std::string> wrap(Font f, float size, const std::string& s, float w);
  bool clicked(Rect r) { return click && r.has(mx, my); }
  void clip(const Rect* r); void image(SDL_Texture* t, Rect r);
  bool aside = false; SDL_Texture* asideT = nullptr; int asideW = 0, asideH = 0; void copyOut(SDL_Rect r, std::vector<u32>& to);      // aside: draw to a picture first, so parts of it can be read back
  SDL_FRect px(Rect r) { return {r.x * S, r.y * S, r.w * S, r.h * S}; }
  // hides input from the screen underneath while a dialog is open, then hands it back
  struct BlockInput { UI& u; bool on; bool h[B_N], r[B_N], k[SDL_NUM_SCANCODES]; bool c; float w; std::string t; int lk, lb;
    BlockInput(UI& x, bool o) : u(x), on(o) { if (!on) return; std::copy(u.hit, u.hit + B_N, h); std::copy(u.rep, u.rep + B_N, r); std::copy(u.keyHit, u.keyHit + SDL_NUM_SCANCODES, k); c = u.click; w = u.wheel; t = u.typed; lk = u.lastKey; lb = u.lastBtn; u.eat(); u.wheel = 0; }
    void release() { if (!on) return; std::copy(h, h + B_N, u.hit); std::copy(r, r + B_N, u.rep); std::copy(k, k + SDL_NUM_SCANCODES, u.keyHit); u.click = c; u.wheel = w; u.typed = t; u.lastKey = lk; u.lastBtn = lb; } };
private:
  struct Atlas { SDL_Texture* t = nullptr; float asc = 0, inv = 1; struct G { SDL_Rect r; float ox, oy, adv; } g[256]; };
  std::map<int, Atlas> atl; SDL_Texture* disc = nullptr; std::vector<SDL_GameController*> pads; bool navKey[B_N] = {};
  Atlas& atlas(Font f, float size); static std::vector<int> decode(const std::string& s);
};
