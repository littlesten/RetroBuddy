// Presents the Game Boy core to the app in the same way as the others. Save states and .sav files keep the layout of earlier versions.
#include "gb.h"
#include <algorithm>
#include <cstring>
#include <ctime>
static const u32 PAL[5][12] = {   // background, sprites 1, sprites 2
  {0xF4F3EE, 0xACABA6, 0x5B5A5C, 0x17171C, 0xF4F3EE, 0xACABA6, 0x5B5A5C, 0x17171C, 0xF4F3EE, 0xACABA6, 0x5B5A5C, 0x17171C},
  {0xC5CF6B, 0x8FA544, 0x4C6B38, 0x1F3A2A, 0xC5CF6B, 0x8FA544, 0x4C6B38, 0x1F3A2A, 0xC5CF6B, 0x8FA544, 0x4C6B38, 0x1F3A2A},
  {0xFBF1E6, 0xEBA3A9, 0xA83A6B, 0x351338, 0xFBF1E6, 0x8FC6D8, 0x2F6FA6, 0x14233F, 0xFBF1E6, 0xF0C060, 0xB8662A, 0x3A1C14},
  {0xE8F3F1, 0x86C3C4, 0x33708F, 0x14223F, 0xFFF3DC, 0xF2B25C, 0xC4532F, 0x3B1622, 0xE8F3F1, 0xA6CF7A, 0x3F8156, 0x143327},
  {0x15172B, 0x3B4270, 0x8088B8, 0xE4E6F6, 0x15172B, 0x3B4270, 0x8088B8, 0xE4E6F6, 0x15172B, 0x3B4270, 0x8088B8, 0xE4E6F6}};
struct GbCore : Core {
  GB g; GbCore() { setOptions({}); }
  bool load(const std::vector<u8>& d, std::string& e) override { bool ok = g.load(d, e); title = g.title; return ok; } void reset() override { g.reset(); }
  void runFrame() override { g.muted = muted; g.patches = patches; g.runFrame(); if (g.sramDirty) { sramDirty = true; g.sramDirty = false; } audio.insert(audio.end(), g.audio.begin(), g.audio.end()); g.audio.clear(); }
  void setKeys(u32 m) override { g.setKeys(m & 255); } void setSampleRate(double h) override { g.setSampleRate(h); } size_t stateSize() const override { return g.stateSize(); } void saveState(u8* p) const override { g.saveState(p); } void loadState(const u8* p) override { g.loadState(p); }
  void setOptions(const CoreOptions& o) override { for (int i = 0; i < 12; i++) g.dmgPal[i] = 0xFF000000u | PAL[o.look % 5][i]; bool c = o.look == 0; if (g.colourCorrect != c) { g.colourCorrect = c; g.buildColours(); } }
  const u32* picture(int& w, int& h) const override { w = 160; h = 144; return g.front; } double aspect() const override { return 160 / 144.0; } double fps() const override { return 4194304.0 / 70224; }
  std::vector<u8> saveData() const override {
    if (!g.hasBattery) return {}; std::vector<u8> d(g.s.cram, g.s.cram + g.ramSize); if (g.hasRtc) { u32 r[12] = {}; for (int i = 0; i < 5; i++) { r[i] = g.s.rtc[i]; r[5 + i] = g.s.rtcLatched[i]; } u64 t = time(nullptr); r[10] = (u32)t; r[11] = (u32)(t >> 32); d.insert(d.end(), (u8*)r, (u8*)(r + 12)); } return d; }      // same layout other emulators use
  void loadSave(const std::vector<u8>& sv) override {
    if (!g.hasBattery) return; memcpy(g.s.cram, sv.data(), std::min<size_t>(sv.size(), g.ramSize)); if (g.hasRtc && sv.size() >= g.ramSize + 44) { u32 r[12] = {}; memcpy(r, sv.data() + g.ramSize, std::min<size_t>(48, sv.size() - g.ramSize)); static const u8 m[] = {63, 63, 31, 255, 0xC1}; for (int i = 0; i < 5; i++) { g.s.rtc[i] = r[i] & m[i]; g.s.rtcLatched[i] = r[5 + i]; } u64 t = r[10] | (u64)r[11] << 32, now = time(nullptr); if (now > t) g.rtcAdvance(now - t); } }
  std::vector<u8> clock() const override { return std::vector<u8>(g.s.rtc, g.s.rtc + 5); } void setClock(const std::vector<u8>& c) override { if (c.size() == 5) memcpy(g.s.rtc, c.data(), 5); }
  std::vector<MemRegion> memory() override { std::vector<MemRegion> v{{g.s.wram, g.cgb ? 0x8000u : 0x2000u, 0xC000, g.cgb ? "W" : "", false}, {g.s.hram, 0x7F, 0xFF80, "", false}}; if (g.ramSize) v.push_back({g.s.cram, g.ramSize, 0xA000, "S", false}); return v; }
};
std::unique_ptr<Core> makeGameBoy() { return std::make_unique<GbCore>(); }
