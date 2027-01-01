// Runs a core that lives in its own file, through the libretro interface. PlayStation: Beetle PSX. Nintendo 64: Mupen64Plus-Next. PlayStation 2: LRPS2. GameCube: Dolphin. Xbox: xemu. Nintendo DS: melonDS DS. PSP: PPSSPP. All but the first and sometimes the DS draw with the graphics chip.
#include "gamelog.h"
#include "core.h"
#include "detect.h"
#include "libretro.h"
#include <SDL.h>
#include <cmath>
#include <cstring>
#include <mutex>
namespace {
// A surface of its own for cores that draw with OpenGL. The finished picture is read back, so everything after it (scaling, states, thumbnails) is the same as for the other consoles.
#ifndef APIENTRY
#define APIENTRY
#endif
struct Gl {
  SDL_Window* win = nullptr; SDL_GLContext ctx = nullptr; unsigned fbo = 0, tex = 0, depth = 0; int w = 0, h = 0; retro_hw_render_callback cb{}; bool wanted = false;
  SDL_Window* oldWin = nullptr; SDL_GLContext oldCtx = nullptr; int in = 0;
  void (APIENTRY *GenFramebuffers)(int, unsigned*); void (APIENTRY *BindFramebuffer)(unsigned, unsigned); void (APIENTRY *FramebufferTexture2D)(unsigned, unsigned, unsigned, unsigned, int); void (APIENTRY *GenRenderbuffers)(int, unsigned*); void (APIENTRY *BindRenderbuffer)(unsigned, unsigned); void (APIENTRY *RenderbufferStorage)(unsigned, unsigned, int, int); void (APIENTRY *FramebufferRenderbuffer)(unsigned, unsigned, unsigned, unsigned); unsigned (APIENTRY *CheckFramebufferStatus)(unsigned);
  void (APIENTRY *GenTextures)(int, unsigned*); void (APIENTRY *BindTexture)(unsigned, unsigned); void (APIENTRY *TexImage2D)(unsigned, int, int, int, int, int, unsigned, unsigned, const void*); void (APIENTRY *TexParameteri)(unsigned, unsigned, int); void (APIENTRY *ReadPixels)(int, int, int, int, unsigned, unsigned, void*); void (APIENTRY *PixelStorei)(unsigned, int); void (APIENTRY *ReadBuffer)(unsigned); void (APIENTRY *BindBuffer)(unsigned, unsigned); void (APIENTRY *GenBuffers)(int, unsigned*); void (APIENTRY *BufferData)(unsigned, ptrdiff_t, const void*, unsigned); void* (APIENTRY *MapBufferRange)(unsigned, ptrdiff_t, ptrdiff_t, unsigned); unsigned char (APIENTRY *UnmapBuffer)(unsigned); unsigned later[2] = {}; int lw[2] = {}, lh[2] = {}, turn = 0;
  void enter() { if (!ctx || in++) return; oldWin = SDL_GL_GetCurrentWindow(); oldCtx = SDL_GL_GetCurrentContext(); SDL_GL_MakeCurrent(win, ctx); }
  void leave() { if (!ctx || --in) return; SDL_GL_MakeCurrent(oldWin ? oldWin : win, oldCtx); }
  // Whether this computer can give a core the version of OpenGL it asks for
  static bool can(int major, int minor) {
    int keep[4]; const SDL_GLattr A[4] = {SDL_GL_CONTEXT_MAJOR_VERSION, SDL_GL_CONTEXT_MINOR_VERSION, SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_SHARE_WITH_CURRENT_CONTEXT}, W[4] = {}; (void)W; const int want[4] = {major, minor, SDL_GL_CONTEXT_PROFILE_CORE, 0}; for (int i = 0; i < 4; i++) SDL_GL_GetAttribute(A[i], &keep[i]); for (int i = 0; i < 4; i++) SDL_GL_SetAttribute(A[i], want[i]);
    SDL_Window* ow = SDL_GL_GetCurrentWindow(); SDL_GLContext oc = SDL_GL_GetCurrentContext(); SDL_Window* w = SDL_CreateWindow("RetroBuddy graphics", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN); SDL_GLContext c = w ? SDL_GL_CreateContext(w) : nullptr; for (int i = 0; i < 4; i++) SDL_GL_SetAttribute(A[i], keep[i]); if (c) SDL_GL_DeleteContext(c); if (ow) SDL_GL_MakeCurrent(ow, oc); if (w) SDL_DestroyWindow(w); return c != nullptr;
  }
  bool open(int mw, int mh) {
    int keep[4]; const SDL_GLattr A[4] = {SDL_GL_CONTEXT_MAJOR_VERSION, SDL_GL_CONTEXT_MINOR_VERSION, SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_SHARE_WITH_CURRENT_CONTEXT}; for (int i = 0; i < 4; i++) SDL_GL_GetAttribute(A[i], &keep[i]); bool core = cb.context_type == RETRO_HW_CONTEXT_OPENGL_CORE;
    SDL_GL_SetAttribute(A[0], core ? std::max(3, (int)cb.version_major) : 3); SDL_GL_SetAttribute(A[1], core ? (int)cb.version_minor : 3); SDL_GL_SetAttribute(A[2], core ? SDL_GL_CONTEXT_PROFILE_CORE : SDL_GL_CONTEXT_PROFILE_COMPATIBILITY); SDL_GL_SetAttribute(A[3], 0);
    oldWin = SDL_GL_GetCurrentWindow(); oldCtx = SDL_GL_GetCurrentContext(); win = SDL_CreateWindow("RetroBuddy graphics", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 64, 64, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN); if (win) ctx = SDL_GL_CreateContext(win); for (int i = 0; i < 4; i++) SDL_GL_SetAttribute(A[i], keep[i]);
    if (ctx) { SDL_GL_SetSwapInterval(0); bool ok = true;
#define P(x) x = (decltype(x))SDL_GL_GetProcAddress("gl" #x); ok &= x != nullptr;
      P(GenFramebuffers) P(BindFramebuffer) P(FramebufferTexture2D) P(GenRenderbuffers) P(BindRenderbuffer) P(RenderbufferStorage) P(FramebufferRenderbuffer) P(CheckFramebufferStatus) P(GenTextures) P(BindTexture) P(TexImage2D) P(TexParameteri) P(ReadPixels) P(PixelStorei) P(ReadBuffer) P(BindBuffer) P(GenBuffers) P(BufferData) P(MapBufferRange) P(UnmapBuffer)
#undef P
      if (ok) { w = mw; h = mh; GenTextures(1, &tex); BindTexture(0x0DE1, tex); TexImage2D(0x0DE1, 0, 0x8058, w, h, 0, 0x1908, 0x1401, nullptr); TexParameteri(0x0DE1, 0x2801, 0x2601); TexParameteri(0x0DE1, 0x2800, 0x2601); BindTexture(0x0DE1, 0); GenRenderbuffers(1, &depth); BindRenderbuffer(0x8D41, depth); RenderbufferStorage(0x8D41, 0x88F0, w, h); BindRenderbuffer(0x8D41, 0); GenFramebuffers(1, &fbo); BindFramebuffer(0x8D40, fbo); FramebufferTexture2D(0x8D40, 0x8CE0, 0x0DE1, tex, 0); FramebufferRenderbuffer(0x8D40, 0x821A, 0x8D41, depth); ok = CheckFramebufferStatus(0x8D40) == 0x8CD5; }
      in = 1; leave(); if (ok) return true;
    }
    close(); return false;
  }
  void read(std::vector<u32>& pic, int pw, int ph) { pic.resize((size_t)pw * ph); static std::vector<u32> t; t.resize(pic.size()); enter(); BindFramebuffer(0x8CA8, fbo); ReadBuffer(0x8CE0); BindBuffer(0x88EB, 0); PixelStorei(0x0D05, 4); PixelStorei(0x0D02, 0); ReadPixels(0, 0, pw, ph, 0x80E1, 0x8367, t.data()); leave(); for (int y = 0; y < ph; y++) { const u32* a = &t[(size_t)(cb.bottom_left_origin ? ph - 1 - y : y) * pw]; u32* b = &pic[(size_t)y * pw]; for (int x = 0; x < pw; x++) b[x] = a[x] | 0xFF000000; } }
  // The same, but handing over the picture before last, so the graphics chip never has to stop and wait. For the heavier consoles.
  bool readLater(std::vector<u32>& pic, int& pw, int& ph) {
    enter(); int a = turn, b = turn ^= 1; if (!later[0]) GenBuffers(2, later); BindFramebuffer(0x8CA8, fbo); ReadBuffer(0x8CE0); PixelStorei(0x0D05, 4); PixelStorei(0x0D02, 0); BindBuffer(0x88EB, later[a]); if (lw[a] != pw || lh[a] != ph) { BufferData(0x88EB, (ptrdiff_t)pw * ph * 4, nullptr, 0x88E1); lw[a] = pw; lh[a] = ph; } ReadPixels(0, 0, pw, ph, 0x80E1, 0x8367, nullptr);
    bool got = false; if (lw[b]) { pw = lw[b]; ph = lh[b]; BindBuffer(0x88EB, later[b]); const u32* t = (const u32*)MapBufferRange(0x88EB, 0, (ptrdiff_t)pw * ph * 4, 1); if (t) { pic.resize((size_t)pw * ph); for (int y = 0; y < ph; y++) { const u32* s = t + (size_t)(cb.bottom_left_origin ? ph - 1 - y : y) * pw; u32* d = &pic[(size_t)y * pw]; for (int x = 0; x < pw; x++) d[x] = s[x] | 0xFF000000; } UnmapBuffer(0x88EB); got = true; } } BindBuffer(0x88EB, 0); leave(); return got;
  }
  void close() { if (ctx) { SDL_GLContext c = SDL_GL_GetCurrentContext(); SDL_GL_DeleteContext(ctx); if (c != ctx && oldWin) SDL_GL_MakeCurrent(oldWin, oldCtx); } ctx = nullptr; if (win) SDL_DestroyWindow(win); win = nullptr; }
};
struct Inside { Gl& g; Inside(Gl& x) : g(x) { g.enter(); } ~Inside() { g.leave(); } };      // the core's surface is the current one while this exists
class Outside; Outside* self = nullptr;      // these cores keep one game each, so there's only ever one of these
struct Api { void (*set_environment)(retro_environment_t); void (*set_video_refresh)(retro_video_refresh_t); void (*set_audio_sample)(retro_audio_sample_t); void (*set_audio_sample_batch)(retro_audio_sample_batch_t); void (*set_input_poll)(retro_input_poll_t); void (*set_input_state)(retro_input_state_t); void (*init)(); void (*deinit)(); void (*get_system_av_info)(retro_system_av_info*); void (*set_controller_port_device)(unsigned, unsigned); void (*reset)(); void (*run)(); size_t (*serialize_size)(); bool (*serialize)(void*, size_t); bool (*unserialize)(const void*, size_t); bool (*load_game)(const retro_game_info*); void (*unload_game)(); void* (*get_memory_data)(unsigned); size_t (*get_memory_size)(unsigned); };
int logCon = 0;
void coreLog(retro_log_level lv, const char* t, ...) {      // some cores crash without one of these
char b[1024]; va_list a; va_start(a, t); vsnprintf(b, sizeof b, t, a); va_end(a); if (lv != RETRO_LOG_DEBUG && (logCon != C_PSP || lv > RETRO_LOG_INFO)) gameLog.core(b);
#ifdef RB_TEST
  if (getenv("RB_CORELOG")) fputs(b, stderr);
#endif
}
class Outside : public Core {
public:
  Outside(int c, const OutsidePaths& p) : con(c), where(p) {}
  ~Outside() override { if (lib) { gl.enter(); if (loaded) { if (gl.ctx && gl.cb.context_destroy) gl.cb.context_destroy(); f.unload_game(); } if (inited) f.deinit(); gl.leave(); gl.close(); if ((!heavy() && con != C_NDS) || con == C_XBOX) SDL_UnloadObject(lib); } if (self == this) self = nullptr; }
  bool open(std::string& err) {
    std::string n = where.cores + "/" + (con == C_N64 ? "mupen64plus_next" : con == C_PS2 ? "pcsx2" : con == C_GC ? "dolphin" : con == C_XBOX ? "xemu" : con == C_NDS ? "melondsds" : con == C_PSP ? "ppsspp" : "mednafen_psx") + "_libretro";
#ifdef _WIN32
    n += ".dll"; for (char& c : n) if (c == '/') c = '\\';
#else
    n += ".so";
#endif
    logCon = con; lib = SDL_LoadObject(n.c_str()); if (!lib) { err = std::string("The part of the app that plays ") + CONSOLES[con].name + " games is missing or can't be opened. Reinstalling should fix it."; return false; }
    bool ok = true; auto get = [&](auto& fn, const char* name) { fn = (std::remove_reference_t<decltype(fn)>)SDL_LoadFunction(lib, name); ok &= fn != nullptr; };
#define G(x) get(f.x, "retro_" #x);
    G(set_environment) G(set_video_refresh) G(set_audio_sample) G(set_audio_sample_batch) G(set_input_poll) G(set_input_state) G(init) G(deinit) G(get_system_av_info) G(set_controller_port_device) G(reset) G(run) G(serialize_size) G(serialize) G(unserialize) G(load_game) G(unload_game) G(get_memory_data) G(get_memory_size)
#undef G
    if (!ok) { err = "Part of the app is damaged. Reinstalling should fix it."; return false; } self = this; return true;
  }
  bool load(const std::vector<u8>& rom, std::string& err) override {
    if (con == C_N64) { if (rom.size() < 0x10000) { err = "This game file is too small. It may not have downloaded or copied fully."; return false; } if (rom.size() < 0x101000) { auto full = rom; full.resize(0x101000); return start("game.z64", &full, err); } }      // the console always reads the first megabyte
    return start(con == C_NDS ? "game.nds" : "game.z64", &rom, err); }
  bool loadFile(const std::string& path, std::string& err) override { return start(path, nullptr, err); }
  bool start(const std::string& path, const std::vector<u8>* rom, std::string& err) {
    apply(); f.set_environment(environment); f.set_video_refresh([](const void* d, unsigned w, unsigned h, size_t p) { self->video(d, w, h, p); }); f.set_audio_sample([](int16_t l, int16_t r) { s16 s[2] = {l, r}; self->hear(s, 1); }); f.set_audio_sample_batch([](const int16_t* d, size_t n) { self->hear(d, n); return n; }); f.set_input_poll([] {}); f.set_input_state([](unsigned p, unsigned d, unsigned i, unsigned id) { return self->input(p, d, i, id); });
    f.init(); inited = true; retro_game_info g{}; g.path = path.c_str(); if (rom) { g.data = rom->data(); g.size = rom->size(); }
    if (!f.load_game(&g)) { err = noGl ? needGl() : con == C_N64 || con == C_NDS || heavy() ? "This game couldn't be started. The file may be damaged." : "The disc couldn't be read. If it's a .cue file, check that its .bin files are beside it."; return false; } loaded = true;
    pad(); f.get_system_av_info(&av); if (gl.wanted) { if (!gl.open(std::max(av.geometry.max_width, 1920u), std::max(av.geometry.max_height, 1440u))) { err = needGl(); return false; } Inside c(gl); gl.cb.context_reset(); } pic.assign(320 * 240, 0xFF000000); keepSave(); return true;
  }
  std::string needGl() const { return std::string(CONSOLES[con].name) + " games need a graphics chip with OpenGL 3.3, and it couldn't be started on this computer."; }
  void pad() { if (con == C_PS1) f.set_controller_port_device(0, options.analog ? RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_ANALOG, 1) : RETRO_DEVICE_JOYPAD); else f.set_controller_port_device(0, RETRO_DEVICE_JOYPAD); }
  void reset() override { { Inside c(gl); f.reset(); } if (con == C_PSP) { ran = shown = false; ticksAll = 0; warm(); } }
  void runFrame() override {
    lidKeys = lid == 150 || lid == 10; if (lid) lid--; { Inside c(gl); f.run(); } takeSound(); ran = true; ticksAll++; if (con == C_GC && ticksAll % 15 == 0) f.get_system_av_info(&av);      /* settles on 50 or 60 pictures a second once the game has started, and doesn't always say so */
    if (++ticks >= 60) { ticks = 0; u8* s = (u8*)f.get_memory_data(RETRO_MEMORY_SAVE_RAM); size_t n = f.get_memory_size(RETRO_MEMORY_SAVE_RAM); if (s && n && (n != was.size() || memcmp(s, was.data(), n))) { sramDirty = true; keepSave(); } }
  }
  void setKeys(u32 k) override { keys = k; } void setSticks(const s16* s) override { memcpy(sticks, s, sizeof sticks); } void setSampleRate(double hz) override { rate = hz; }
  // Some cores can't say how big their states are, or show the console's memory, until they've been running for a moment
  void warm() const { if (ran || !heavy()) return; auto* o = const_cast<Outside*>(this); bool m = muted; o->muted = true; for (int i = 0; i < (con == C_XBOX || con == C_PSP ? 600 : 30) && !(ran && awake()); i++) { o->runFrame(); if (con == C_XBOX) SDL_Delay(16); } o->muted = m; }
  size_t need() const { Inside c(gl); return f.serialize_size(); }      // some draw while they work it out
  bool awake() const { size_t n = need(); return n && (con != C_PSP || (n != 134217728 && f.get_memory_data(RETRO_MEMORY_SYSTEM_RAM))); }      // until a PSP game has started, its core only guesses at the size
  size_t stateSize() const override { if (heavy()) { warm(); size_t n = need() + 8; return cap = std::max(cap, n); } if (!cap) cap = need() + (1 << 20) + 8; return cap; }
  void saveState(u8* p) const override { u64 n = need(); Inside c(gl); if (!ran && (con == C_N64 || heavy())) n = 0; else if (n + 8 > stateSize() || !f.serialize(p + 8, n)) n = 0; memcpy(p, &n, 8); savedOk = n > 0; } mutable bool savedOk = true; bool saved() const override { return savedOk; }
  size_t stateUsed(const u8* p) const override { u64 n; memcpy(&n, p, 8); return std::min<size_t>((size_t)n + 8, stateSize()); }
  void loadState(const u8* p) override { u64 n; memcpy(&n, p, 8); if (con == C_N64 && !ran) { bool m = muted; muted = true; for (int i = 0; i < 5; i++) runFrame(); muted = m; } Inside c(gl); if (n && n + 8 <= (heavy() ? std::max(cap, (size_t)need() + 8) : stateSize())) f.unserialize(p + 8, (size_t)n); }
  void setOptions(const CoreOptions& o) override { bool other = o.analog != options.analog; options = o; apply(); if (loaded && other) pad(); }
  const u32* picture(int& w, int& h) const override { w = pw; h = ph; return pic.data(); }
  double aspect() const override { return av.geometry.aspect_ratio > 0 ? av.geometry.aspect_ratio : 4 / 3.0; } double fps() const override { return av.timing.fps > 1 ? av.timing.fps : 60; }
  std::vector<u8> saveData() const override { u8* s = (u8*)f.get_memory_data(RETRO_MEMORY_SAVE_RAM); size_t n = f.get_memory_size(RETRO_MEMORY_SAVE_RAM); return s ? std::vector<u8>(s, s + n) : std::vector<u8>(); }
  void loadSave(const std::vector<u8>& d) override { u8* s = (u8*)f.get_memory_data(RETRO_MEMORY_SAVE_RAM); size_t n = f.get_memory_size(RETRO_MEMORY_SAVE_RAM); if (s && d.size() == n) memcpy(s, d.data(), n); keepSave(); }
  std::vector<MemRegion> memory() override { warm(); u8* p = (u8*)f.get_memory_data(RETRO_MEMORY_SYSTEM_RAM); u32 n = (u32)f.get_memory_size(RETRO_MEMORY_SYSTEM_RAM); if (!p) return {}; return {{p, std::min<u32>(n, con == C_N64 ? 0x800000 : con == C_PS2 ? 0x2000000 : con == C_GC ? 0x1800000 : con == C_XBOX || con == C_PSP ? 0x4000000 : con == C_NDS ? 0x400000 : 0x200000), con == C_PS2 || con == C_XBOX ? 0u : con == C_NDS ? 0x2000000u : con == C_PSP ? 0x8000000u : 0x80000000, "R", false}}; }
  int discs() const override { return dc.get_num_images ? std::max(1, (int)dc.get_num_images()) : 1; } int disc() const override { return dc.get_image_index ? (int)dc.get_image_index() : 0; }
  bool setDisc(int i) override { if (!dc.set_eject_state || i < 0 || i >= discs() || !dc.set_eject_state(true)) return false; bool ok = dc.set_image_index((unsigned)i); return dc.set_eject_state(false) && ok; }
  bool big() const override { return true; } bool heavy() const override { return con == C_PS2 || con == C_GC || con == C_XBOX || con == C_PSP; } void setTouch(bool on, float x, float y) override { touch = on; tx = x; ty = y; } void shutLid() override { if (con == C_NDS && !lid) lid = 150; } bool realTime() const override { return con == C_XBOX; } void setTriggers(s16 l, s16 r) override { trig[0] = l; trig[1] = r; }
  int waiting() const override { return heavy() && !shown && ticksAll < 3600 ? STARTING : READY; }
private:
  void keepSave() { was = saveData(); }
  void apply() {
    if (con == C_N64) {
      static const char* SZ[] = {"320x240", "640x480", "1280x960"}; std::map<std::string, std::string> v; auto set = [&](const char* k, const char* x) { v[std::string("mupen64plus-") + k] = x; }; set("rdp-plugin", "gliden64"); set("rsp-plugin", "hle"); set("cpucore", "dynamic_recompiler"); set("aspect", "4:3"); set("43screensize", SZ[options.sharp]); set("ThreadedRenderer", "False"); set("pak1", "memory"); set("astick-deadzone", "0"); set("alt-map", "False");
#ifdef RB_TEST
      if (auto o = getenv("RB_OPT")) for (auto& q : split(o, ',')) { auto k = split(q, '='); if (k.size() == 2) set(k[0].c_str(), k[1].c_str()); }
#endif
      if (v != vars) { vars = v; changed = true; } return;
    }
    if (con == C_NDS) {      // both screens always come back as one picture, the top one above, and the app arranges them
      if (!loaded) startSharp = options.sharp; static const char* UP[] = {"1", "2", "4"}; std::map<std::string, std::string> v; auto set = [&](const char* k, const char* x) { v[std::string("melonds_") + k] = x; };
      set("console_mode", "ds"); set("sysfile_mode", "builtin"); set("boot_mode", "direct"); set("number_of_screen_layouts", "1"); set("screen_layout1", "top-bottom"); set("screen_gap", "0"); set("show_cursor", "disabled"); set("touch_mode", "touch"); set("mic_input", "blow"); set("mic_input_active", "hold"); set("network_mode", "disabled"); set("render_mode", startSharp ? "compute" : "software"); set("opengl_resolution", UP[startSharp]); set("threaded_renderer", "enabled"); set("jit_enable", "enabled"); set("jit_fast_memory", "disabled"); set("slot2_device", "auto"); set("homebrew_sdcard", "disabled");
      for (auto k : {"show_unsupported_features", "show_mic_state", "show_camera_state", "show_bios_warnings", "show_current_layout", "show_lid_state", "show_sensor_reading", "show_brightness_state", "show_pointer_coordinates"}) set(k, "disabled");
#ifdef RB_TEST
      if (auto o = getenv("RB_OPT")) for (auto& q : split(o, ',')) { auto k = split(q, '='); if (k.size() == 2) set(k[0].c_str(), k[1].c_str()); }
#endif
      if (v != vars) { vars = v; changed = true; } return;
    }
    if (heavy()) {
      if (!loaded) startSharp = options.sharp; std::map<std::string, std::string> v; auto set = [&](const char* k, const char* x) { v[std::string(con == C_PS2 ? "pcsx2_" : con == C_PSP ? "ppsspp_" : "dolphin_") + k] = x; };
      if (con == C_PS2) { static const char* UP[] = {"1x (Native)", "2x", "4x"}; if (!where.bios.empty()) set("bios", where.bios.c_str()); set("renderer", "OpenGL"); set("upscale_multiplier", UP[startSharp]); set("shared_memory_cards", "disabled"); set("fastboot", "enabled"); set("fastcdvd", options.quick ? "enabled" : "disabled"); set("dvd_player", "sony"); set("dev9_eth", "disabled"); set("ilink", "disabled"); }
      else if (con == C_XBOX) { static const char* UP[] = {"1", "2", "4"}; v["xemu_renderer"] = "opengl"; v["xemu_surface_scale"] = UP[startSharp]; v["xemu_skip_boot_anim"] = options.quick ? "enabled" : "disabled"; v["xemu_network_backend"] = "disabled"; v["xemu_video_aspect"] = "auto"; }
      else if (con == C_PSP) { static const char* UP[] = {"480x272", "960x544", "1920x1088"}; set("backend", "opengl"); set("internal_resolution", UP[startSharp]); set("cpu_core", "JIT"); set("fast_memory", "enabled"); set("analog_deadzone", "0.0"); set("enable_wlan", "disabled"); set("cheats", "disabled"); set("language", "English"); }
      else { static const char* UP[] = {"1", "2", "4"}; set("renderer", "Hardware"); set("efb_scale", UP[startSharp]); set("osd_enabled", "disabled"); set("libretro_vfs_enabled", "disabled"); set("fast_disc_speed", options.quick ? "enabled" : "disabled"); set("skip_gc_bios", "enabled"); set("log_level", "2"); }
#ifdef RB_TEST
      if (auto o = getenv("RB_OPT")) for (auto& q : split(o, ',')) { auto k = split(q, '='); if (k.size() == 2) set(k[0].c_str(), k[1].c_str()); }
#endif
      if (v != vars) { vars = v; changed = true; } return;
    }
    static const char* SH[] = {"1x(native)", "2x", "4x"}; static const char* RG[] = {"auto", "pal", "ntsc-u", "ntsc-j"}; std::map<std::string, std::string> v; auto set = [&](const char* k, const char* x) { v[std::string("beetle_psx_") + k] = x; };
    set("renderer", "software"); set("internal_resolution", SH[options.sharp]); set("dither_mode", options.sharp ? "internal resolution" : "1x(native)"); set("override_bios", options.bios ? "disabled" : "openbios"); set("region", RG[options.region]); set("analog_toggle", "enabled-analog"); set("analog_toggle_combo", "l1+l2+r1+r2+start+select"); set("analog_toggle_hold", "5"); set("cd_fastload", options.quick ? "8x" : "2x(native)"); set("display_osd", "disabled"); set("use_mednafen_memcard0_method", "libretro"); set("enable_memcard1", "disabled"); set("shared_memory_cards", "disabled");
    if (v != vars) { vars = v; changed = true; }
  }
  // The core relies on the app for its settings' starting values, not just the ones we change
  void learn(const retro_core_options_v2* o) { if (o) for (auto q = o->definitions; q && q->key; q++) if (q->default_value || q->values[0].value) defaults[q->key] = q->default_value ? q->default_value : q->values[0].value; }
  void video(const void* d, unsigned w, unsigned h, size_t pitch) {
    if (!d || !w || !h || w > 8192 || h > 8192) return; if (d == RETRO_HW_FRAME_BUFFER_VALID) { if ((int)w <= gl.w && (int)h <= gl.h) { if (heavy()) { int a = (int)w, b = (int)h; if (gl.readLater(pic, a, b)) { pw = a; ph = b; if (!shown) for (size_t i = 0; i < pic.size(); i += 97) if (pic[i] & 0xF0F0F0) { shown = true; break; } } } else { pw = (int)w; ph = (int)h; gl.read(pic, pw, ph); } } return; } pw = (int)w; ph = (int)h; pic.resize((size_t)w * h);
    for (unsigned y = 0; y < h; y++) { u32* o = &pic[(size_t)y * w]; const u8* s = (const u8*)d + y * pitch; if (format == RETRO_PIXEL_FORMAT_XRGB8888) { const u32* q = (const u32*)s; for (unsigned x = 0; x < w; x++) o[x] = q[x] | 0xFF000000; } else { const u16* q = (const u16*)s; for (unsigned x = 0; x < w; x++) { u32 c = q[x], r = c >> 11, g = c >> 5 & 63, b = c & 31; o[x] = 0xFF000000 | (r << 3 | r >> 2) << 16 | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2); } } }
  }
  // Some cores hand over sound from a thread of their own, so it waits here until the frame is done
  std::mutex heardLock; std::vector<s16> heard, taking;
  void hear(const s16* d, size_t n) { if (!d || !n) return; std::lock_guard<std::mutex> l(heardLock); if (heard.size() < 192000) heard.insert(heard.end(), d, d + n * 2); }
  void takeSound() { { std::lock_guard<std::mutex> l(heardLock); taking.swap(heard); heard.clear(); } if (taking.empty()) return; if (heavy() && !shown && !muted) for (size_t i = 0; i < taking.size(); i += 8) if (std::abs(taking[i]) > 200) { shown = true; break; } sound(taking.data(), taking.size() / 2); }
  void sound(const s16* d, size_t n) {      // to the rate the app wants, smoothly
    if (muted) return; double step = (av.timing.sample_rate > 0 ? av.timing.sample_rate : 44100) / rate;
    for (size_t i = 0; i < n; i++) { for (int c = 0; c < 2; c++) { h[c][0] = h[c][1]; h[c][1] = h[c][2]; h[c][2] = h[c][3]; h[c][3] = d[i * 2 + c]; } for (; at < 1; at += step) for (int c = 0; c < 2; c++) { float t = (float)at, a = h[c][0], b = h[c][1], e = h[c][2], g = h[c][3]; float v = b + .5f * t * (e - a + t * (2 * a - 5 * b + 4 * e - g + t * (3 * (b - e) + g - a))); audio.push_back((s16)std::max(-32768.f, std::min(32767.f, v))); } at -= 1; }
  }
  s16 input(unsigned port, unsigned dev, unsigned idx, unsigned id) const {
    if (port) return 0; dev &= RETRO_DEVICE_MASK; if (dev == RETRO_DEVICE_POINTER) { if (con != C_NDS || idx) return 0; auto to = [](float v) { return (s16)std::lround(std::max(-32767.f, std::min(32767.f, v * 65534 - 32767))); }; return id == RETRO_DEVICE_ID_POINTER_PRESSED ? touch : id == RETRO_DEVICE_ID_POINTER_X ? to((std::max(0.f, std::min(1.f, tx)) * 255 + .5f) / 256) : id == RETRO_DEVICE_ID_POINTER_Y ? to((192.5f + std::max(0.f, std::min(1.f, ty)) * 191) / 384) : 0; } if (dev == RETRO_DEVICE_ANALOG) { if (idx == RETRO_DEVICE_INDEX_ANALOG_BUTTON) { if (con == C_XBOX && id == RETRO_DEVICE_ID_JOYPAD_L2) return keys >> K_L2 & 1 && !trig[0] ? 32767 : trig[0]; if (con == C_XBOX && id == RETRO_DEVICE_ID_JOYPAD_R2) return keys >> K_R2 & 1 && !trig[1] ? 32767 : trig[1]; if (con == C_GC) { if (id == RETRO_DEVICE_ID_JOYPAD_L2) return keys >> K_L & 1 && !trig[0] ? 32767 : trig[0]; if (id == RETRO_DEVICE_ID_JOYPAD_R2) return keys >> K_R & 1 && !trig[1] ? 32767 : trig[1]; } return id < 16 && button(id) ? 32767 : 0; } if (idx > 1 || id > 1) return 0; if (con == C_N64 && idx == 1) { int v = (keys >> (id ? K_C : K_L2) & 1) - (keys >> (id ? K_Y : K_X) & 1); if (v) return (s16)(v * 32767); return std::abs(sticks[2 + id]) > 14000 ? sticks[2 + id] : 0; } return sticks[idx * 2 + id]; } if (dev != RETRO_DEVICE_JOYPAD) return 0;
    if (id == RETRO_DEVICE_ID_JOYPAD_MASK) { u32 m = 0; for (int i = 0; i < 16; i++) if (button((unsigned)i)) m |= 1u << i; return (s16)m; } return id < 16 && button(id);
  }
  bool button(unsigned id) const {
    if (con == C_NDS) { if (id == RETRO_DEVICE_ID_JOYPAD_L2 || (lidKeys && id == RETRO_DEVICE_ID_JOYPAD_Y)) return lidKeys; if (id == RETRO_DEVICE_ID_JOYPAD_R2 || id == RETRO_DEVICE_ID_JOYPAD_R3) return false; static const int D[16] = {K_B, K_Y, K_SELECT, K_START, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_A, K_X, K_L, K_R, -1, -1, K_L3, -1}; return D[id] >= 0 && (keys >> D[id] & 1); }      // L2 and Y together work the lid
    static const int M[16] = {K_A, K_X, K_SELECT, K_START, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_B, K_Y, K_L, K_R, K_L2, K_R2, K_L3, K_R3}, N[16] = {K_A, K_B, -1, K_START, K_UP, K_DOWN, K_LEFT, K_RIGHT, -1, -1, K_L, K_R, K_Z, -1, -1, -1}, GC[16] = {K_B, K_Y, -1, K_START, K_UP, K_DOWN, K_LEFT, K_RIGHT, K_A, K_X, -1, K_Z, -1, -1, -1, -1}; const int* B = con == C_N64 ? N : con == C_GC ? GC : M; return B[id] >= 0 && (keys >> B[id] & 1);
  }
  static bool environment(unsigned cmd, void* d) { return self && self->env(cmd, d); }
  bool env(unsigned cmd, void* d) {
    switch (cmd) {
      case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool*)d = true; return true; case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: { auto p = *(retro_pixel_format*)d; if (p != RETRO_PIXEL_FORMAT_XRGB8888 && p != RETRO_PIXEL_FORMAT_RGB565) return false; format = p; return true; }
      case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY: *(const char**)d = where.system.c_str(); return true; case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char**)d = where.saves.c_str(); return true;
      case RETRO_ENVIRONMENT_GET_VARIABLE: { auto v = (retro_variable*)d; if (!v->key) return false; auto i = vars.find(v->key); if (i == vars.end()) { i = defaults.find(v->key); if (i == defaults.end()) { v->value = nullptr; return false; } } v->value = i->second.c_str(); return true; } case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool*)d = changed; changed = false; return true;
      case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION: *(unsigned*)d = 2; return true; case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2: learn((const retro_core_options_v2*)d); return true; case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2_INTL: learn(((const retro_core_options_v2_intl*)d)->us); return true; case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_DISPLAY: case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS: case RETRO_ENVIRONMENT_SET_CONTROLLER_INFO: case RETRO_ENVIRONMENT_SET_VARIABLES: case RETRO_ENVIRONMENT_SET_MESSAGE: return true;
      case RETRO_ENVIRONMENT_SET_GEOMETRY: av.geometry = *(const retro_game_geometry*)d; return true; case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: av = *(const retro_system_av_info*)d; return true; case RETRO_ENVIRONMENT_GET_INPUT_BITMASKS: return true;
      case RETRO_ENVIRONMENT_GET_DISK_CONTROL_INTERFACE_VERSION: *(unsigned*)d = 1; return true; case RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE: memcpy(&dc, d, sizeof(retro_disk_control_callback)); return true; case RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE: dc = *(const retro_disk_control_ext_callback*)d; return true;
      case RETRO_ENVIRONMENT_SET_SERIALIZATION_QUIRKS: *(uint64_t*)d |= RETRO_SERIALIZATION_QUIRK_FRONT_VARIABLE_SIZE; return true;
      case RETRO_ENVIRONMENT_SET_HW_RENDER: { auto h = (retro_hw_render_callback*)d; if (h->context_type == RETRO_HW_CONTEXT_NONE) { gl.wanted = false; return true; } if (con == C_NDS && (SDL_GL_LoadLibrary(nullptr) || !Gl::can(h->version_major, h->version_minor))) { gameLog.line("This computer can't sharpen DS games, so they're drawn as they were"); return false; } if (h->context_type != RETRO_HW_CONTEXT_OPENGL && h->context_type != RETRO_HW_CONTEXT_OPENGL_CORE) return false; h->get_current_framebuffer = [] { return (uintptr_t)self->gl.fbo; }; h->get_proc_address = [](const char* n) { return (retro_proc_address_t)SDL_GL_GetProcAddress(n); }; if (SDL_GL_LoadLibrary(nullptr)) { noGl = true; return false; } gl.cb = *h; gl.wanted = true; return true; }
      case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER: if (!heavy()) return false; *(unsigned*)d = RETRO_HW_CONTEXT_OPENGL_CORE; return true;
      case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: ((retro_log_callback*)d)->log = coreLog; return true;
    } return false;
  }
  int con; bool touch = false, lidKeys = false; float tx = 0, ty = 0; int lid = 0; mutable Gl gl; bool noGl = false, ran = false; OutsidePaths where; void* lib = nullptr; Api f{}; bool loaded = false, inited = false, changed = false; retro_system_av_info av{}; s16 trig[2] = {}; bool shown = false; int ticksAll = 0, startSharp = 0; retro_disk_control_ext_callback dc{}; retro_pixel_format format = RETRO_PIXEL_FORMAT_RGB565; std::map<std::string, std::string> vars, defaults; CoreOptions options; mutable size_t cap = 0;
  std::vector<u32> pic; int pw = 320, ph = 240, ticks = 0; u32 keys = 0; s16 sticks[4] = {}; double rate = 48000, at = 0; float h[2][4] = {}; std::vector<u8> was;
};
}
std::unique_ptr<Core> makeOutside(int con, const OutsidePaths& p, std::string& err) { auto o = std::make_unique<Outside>(con, p); if (!o->open(err)) return nullptr; return o; }
