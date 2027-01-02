// Helps the browser's own window sit over ours: keeps it in front, and lets a controller move the system's pointer.
#include "overlay.h"
#ifdef _WIN32
#include <windows.h>
#include <SDL_syswm.h>
static void press(DWORD f, DWORD d = 0) { INPUT i{}; i.type = INPUT_MOUSE; i.mi.dwFlags = f; i.mi.mouseData = d; SendInput(1, &i, sizeof i); }
void overlayOwn(SDL_Window* w, unsigned long long id) { SDL_SysWMinfo i; SDL_VERSION(&i.version); if (id && SDL_GetWindowWMInfo(w, &i)) SetWindowLongPtrW((HWND)(uintptr_t)id, GWLP_HWNDPARENT, (LONG_PTR)i.info.win.window); }
void overlayLetFocus() { AllowSetForegroundWindow(ASFW_ANY); }
void overlayMove(int x, int y) { POINT p; if (GetCursorPos(&p)) { press(MOUSEEVENTF_MOVE, 0); SetCursorPos(p.x + x, p.y + y); } }
void overlayPress(bool down) { press(down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP); }
void overlayWheel(int n) { press(MOUSEEVENTF_WHEEL, (DWORD)n); }
#else
#include <dlfcn.h>
struct Display; typedef unsigned long Window;
struct WMInfo { SDL_version version; int subsystem; union { struct { Display* display; Window window; } x11; char room[64]; void* align[8]; } info; };      // as SDL lays it out, without needing the X11 headers
extern "C" SDL_bool SDL_GetWindowWMInfo(SDL_Window*, WMInfo*);
static Display* dpy(SDL_Window* w, Window* me) { WMInfo i; SDL_VERSION(&i.version); if (!w || !SDL_GetWindowWMInfo(w, &i) || i.subsystem != 2) return nullptr; if (me) *me = i.info.x11.window; return i.info.x11.display; }
template <class T> static T sym(const char* lib, const char* n) { void* h = dlopen(lib, RTLD_LAZY | RTLD_GLOBAL); return h ? (T)dlsym(h, n) : nullptr; }
static SDL_Window* win;
void overlayOwn(SDL_Window* w, unsigned long long id) { win = w; Window me; Display* d = dpy(w, &me); static auto f = sym<int (*)(Display*, Window, Window)>("libX11.so.6", "XSetTransientForHint"); static auto fl = sym<int (*)(Display*)>("libX11.so.6", "XFlush"); if (d && f && id) { f(d, (Window)id, me); if (fl) fl(d); } }
void overlayLetFocus() {}
void overlayMove(int x, int y) { int a, b; SDL_GetGlobalMouseState(&a, &b); SDL_WarpMouseGlobal(a + x, b + y); }
static void button(unsigned n, bool down) { Display* d = dpy(win, nullptr); static auto f = sym<int (*)(Display*, unsigned, int, unsigned long)>("libXtst.so.6", "XTestFakeButtonEvent"); static auto fl = sym<int (*)(Display*)>("libX11.so.6", "XFlush"); if (d && f) { f(d, n, down, 0); if (fl) fl(d); } }
void overlayPress(bool down) { button(1, down); }
void overlayWheel(int n) { static int have = 0; have += n; while (have >= 120) { button(4, true); button(4, false); have -= 120; } while (have <= -120) { button(5, true); button(5, false); have += 120; } }
#endif
