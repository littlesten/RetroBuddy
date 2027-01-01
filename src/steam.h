// Steam's list of non-Steam games (shortcuts.vdf) and its picture folder.
#pragma once
#include "util.h"
struct Vdf { u8 type = 0; std::string key, str; std::vector<u8> raw; std::vector<Vdf> kids; const Vdf* get(const char* k) const; Vdf& set(const char* k, u8 t); };
bool vdfRead(const std::vector<u8>& d, Vdf& root); std::vector<u8> vdfWrite(const Vdf& root);
struct SteamResult { bool ok = false, changed = false; std::string why; u64 gameId = 0; };
std::vector<fs::path> steamAccounts(const fs::path& steam);     // userdata folders that should get the entry: the latest account, plus any that already have one
SteamResult steamAdd(const fs::path& account, const std::string& name, const fs::path& exe, const fs::path& icon, const fs::path& pictures, const fs::path& record, bool dry = false);      // dry: only report whether anything would change
SteamResult steamRemove(const fs::path& account, const fs::path& record);
bool steamHas(const fs::path& account);
