// Scripted run of the real app for checking screens. RB_SCRIPT lines: key NAME [frames] | btn NAME [frames] | type TEXT | wait N | shot FILE | quit
#include "../src/ui.h"
#include <sstream>
static std::vector<std::string> L; static size_t ip; static int left = 0; static std::string cmd, arg; static bool loaded = false, fresh = false; static std::string shot, heldB;
bool testBtn[B_N]; int testAxis[6];
static void next(UI& ui) {
  if (!loaded) { loaded = true; L = readLines(getenv("RB_SCRIPT") ? getenv("RB_SCRIPT") : ""); }
  if (ip >= L.size()) { ui.quit = true; return; } std::istringstream s(L[ip++]); cmd = arg = ""; left = 0; s >> cmd; if (cmd == "wait") s >> left; else { std::getline(s, arg); size_t a = arg.find_first_not_of(' '); arg = a == arg.npos ? "" : arg.substr(a); } fresh = true;
  if (cmd == "key" || cmd == "btn" || cmd == "press") { size_t p = arg.find('|'); left = 2; if (p != arg.npos) { left = atoi(arg.c_str() + p + 1); arg = arg.substr(0, p); } } if (cmd == "hold") heldB = arg; if (cmd == "quit") ui.quit = true; if (cmd == "shot") shot = arg; if (left < 1) left = 1;
}
void testInput(UI& ui) {
  if (!getenv("RB_SCRIPT")) return;
  static bool gap = false; for (int b = 0; b < B_N; b++) testBtn[b] = heldB == BTN_NAMES[b];
  if (left == 0) { if (!gap && (cmd == "key" || cmd == "btn")) { gap = true; return; } gap = false; next(ui); }
  left--; if (cmd == "key") { int k = SDL_GetScancodeFromName(arg.c_str()); ui.key[k] = true; if (fresh) { ui.keyHit[k] = true; ui.keyEv.push_back({k, 0}); ui.lastKey = k; ui.sawKey(); } } if (cmd == "type" && fresh) ui.typed = arg;
  if (cmd == "click" && fresh) { sscanf(arg.c_str(), "%f %f", &ui.mx, &ui.my); ui.click = true; ui.mouseUsed(false, 100); }
  if (cmd == "stick" && fresh) sscanf(arg.c_str(), "%d %d %d %d %d %d", testAxis, testAxis + 1, testAxis + 2, testAxis + 3, testAxis + 4, testAxis + 5);      // both sticks, then L2 and R2
  if ((cmd == "move" || cmd == "nudge" || cmd == "touch") && fresh) { sscanf(arg.c_str(), "%f %f", &ui.mx, &ui.my); ui.mouseUsed(cmd == "touch", cmd == "nudge" ? 3 : 100); } if (cmd == "press") ui.mheld = true;
  if (cmd == "btn") for (int b = 0; b < B_N; b++) if (arg == BTN_NAMES[b]) testBtn[b] = true;
  for (int b = 0; b < B_N; b++) if (heldB == BTN_NAMES[b]) testBtn[b] = true; fresh = false;
}
void testShot(UI& ui) { if (shot.empty()) return; int w, h; SDL_GetRendererOutputSize(ui.ren, &w, &h); std::vector<u8> p((size_t)w * h * 3); SDL_RenderReadPixels(ui.ren, nullptr, SDL_PIXELFORMAT_RGB24, p.data(), w * 3); FILE* f = fopen(shot.c_str(), "wb"); fprintf(f, "P6 %d %d 255\n", w, h); fwrite(p.data(), 1, p.size(), f); fclose(f); shot.clear(); }
