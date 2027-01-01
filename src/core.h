// What every console core provides to the rest of the app.
#pragma once
#include <cstdint>
#include <cstddef>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int16_t s16; typedef int32_t s32; typedef int64_t s64; typedef int8_t s8;
// Buttons, as bits. Consoles use the ones they have.
enum Key { K_RIGHT, K_LEFT, K_UP, K_DOWN, K_A, K_B, K_SELECT, K_START, K_L, K_R, K_C, K_X, K_Y, K_Z, K_L2, K_R2, K_L3, K_R3 };
struct RomPatch { u32 addr; u16 val; int cmp; };          // changes what the cartridge reads as; cmp = -1 for always
struct MemRegion { u8* p; u32 size, addr; const char* tag; bool swap; };   // memory the cheat search can see. swap: 16-bit words are kept low byte first though the console is high byte first
struct CoreOptions { int look = 0; int region = 0, sharp = 0, bios = 0, analog = 1, quick = 0; };      // look: colours; region: 0 auto, 1 Europe, 2 America, 3 Japan; sharp: 3D detail, 0 as it was, 1 double, 2 four times; bios: 0 built in, 1 the user's; analog: sticks on; quick: faster disc loading
class Core {
public:
  virtual ~Core() {}
  virtual bool load(const std::vector<u8>& rom, std::string& err) = 0;
  virtual void reset() = 0; virtual void runFrame() = 0; virtual void setKeys(u32 mask) = 0; virtual void setSampleRate(double hz) = 0;
  virtual size_t stateSize() const = 0; virtual void saveState(u8* p) const = 0; virtual void loadState(const u8* p) = 0;
  virtual void setOptions(const CoreOptions& o) = 0;
  virtual const u32* picture(int& w, int& h) const = 0;     // 0xAARRGGBB, rows packed
  virtual double aspect() const = 0; virtual double fps() const = 0;
  virtual std::vector<u8> saveData() const = 0;             // the cartridge's own save, empty if it has none
  virtual void loadSave(const std::vector<u8>& d) = 0;
  virtual std::vector<MemRegion> memory() = 0;
  virtual std::vector<u8> clock() const { return {}; } virtual void setClock(const std::vector<u8>&) {}      // a cartridge clock, kept running when an older state is loaded
  // discs and larger consoles
  virtual bool loadFile(const std::string&, std::string&) { return false; }      // for games too big to hold in memory, or made of several files
  virtual void setSticks(const s16*) {}                     // left x, y, right x, y
  virtual int discs() const { return 1; } virtual int disc() const { return 0; } virtual bool setDisc(int) { return false; }
  virtual bool big() const { return false; }                // states are megabytes, so they're taken less often
  virtual bool saved() const { return true; }                // whether the last saveState worked
  virtual bool realTime() const { return false; }           // keeps its own time, so it can't be sped up or slowed down
  virtual bool heavy() const { return false; }              // states are tens of megabytes: no rewind, and they're only taken when asked for or on closing
  virtual void setTriggers(s16, s16) {}                     // how far L2 and R2 are pressed, 0 to 32767
  virtual void setTouch(bool, float, float) {}              // a second screen that can be touched: whether it is, and where, from 0 to 1
  virtual void shutLid() {}                                 // folds the console shut for a couple of seconds
  virtual size_t stateUsed(const u8*) const { return stateSize(); }      // how much of a saved state is in use
  enum { READY, STARTING, LOADING }; virtual int waiting() const { return READY; }      // nothing to see or hear yet: the console is starting up, or the game is loading
  // for the game's log
  virtual std::string report() { return ""; }                // what the console is doing right now, for finding faults
  virtual void setLog(std::function<void(const std::string&)>) {}
  bool sramDirty = false, muted = false; std::vector<s16> audio; std::vector<RomPatch> patches; std::string title;
};
std::unique_ptr<Core> makeGameBoy(); std::unique_ptr<Core> makeGba(); std::unique_ptr<Core> makeMegaDrive();
struct OutsidePaths { std::string cores, system, saves, temp, bios; };      // bios: the PlayStation 2 BIOS to use, by name
std::unique_ptr<Core> makePs1(const OutsidePaths& where);      // our own PlayStation core. Needs no other files; where.system is looked in for the user's BIOS
std::unique_ptr<Core> makeOutside(int console, const OutsidePaths& where, std::string& err);      // a core kept in its own file
