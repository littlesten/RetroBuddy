// Cheats: memory search, freezing values, GameShark and Game Genie codes.
#pragma once
#include "util.h"
#include "core.h"
#include "detect.h"
enum ValType { V_BYTE, V_WORD, V_WORDBE, V_BCD, V_LONG, V_LONGBE, V_TYPES };
int valSize(int t); u32 valMax(int t);
struct Cheat {
  bool on = true; bool genie = false; std::string name, code;
  int type = V_BYTE; u32 addr = 0; u32 value = 0;     // memory cheat: position in the joined-up memory
  RomPatch patch{0, 0, -1};
};
enum Cmp { CMP_EQ, CMP_UP, CMP_DOWN, CMP_CHANGED, CMP_SAME };
class CheatEngine {
public:
  std::vector<Cheat> list; std::vector<u32> hits; int type = V_BYTE; bool started = false;
  void attach(Core* c, Console k) { core = c; con = k; mem = c ? c->memory() : std::vector<MemRegion>(); size = 0; for (auto& m : mem) size += m.size; list.clear(); type = V_BYTE; restart(); }
  std::string typeName(int t) const; void nextType(int dir); const char* codeHelp() const; bool hexCodes() const { return con != C_MD; }
  void refresh() { if (!core) return; mem = core->memory(); size = 0; for (auto& m : mem) size += m.size; restart(); }      // after something that can move the console's memory
  void restart() { started = false; hits.clear(); prev.clear(); }
  void begin(); void filter(Cmp c, u32 v);
  void apply();                              // call once per frame
  void syncPatches();                        // after the list changes
  bool addCode(const std::string& text, const std::string& name, std::string& err);
  u32 get(u32 addr, int t) const; u32 before(u32 addr) const { return dec(prev, addr, type); }
  bool valid(u32 addr, int t) const;
  std::string label(u32 addr) const;         // e.g. "C0A3"
  void load(const fs::path& p); bool save(const fs::path& p) const;
private:
  Core* core = nullptr; Console con = C_NONE; std::vector<MemRegion> mem; u32 size = 0; std::vector<u8> prev;
  u8* at(u32 a, bool* save = nullptr) const; bool find(u32 machine, int bank, u32& joined) const; std::vector<u8> snapshot() const; static u32 dec(const std::vector<u8>& m, u32 a, int t);
};
