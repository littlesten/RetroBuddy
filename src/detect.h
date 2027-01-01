// Works out which console a file belongs to by reading what's inside it.
#pragma once
#include "util.h"
struct DiscFile { fs::path file; int sector = 2352; };      // the file holding a disc's first track, and how big its sectors are (0 if it isn't plain data)
DiscFile discFile(const fs::path& p); u32 discId(const fs::path& p); std::string discCnf(const fs::path& p);      // discCnf: a PlayStation disc's SYSTEM.CNF, which names its program
enum Console { C_NONE, C_GB, C_GBC, C_GBA, C_PS1, C_PS2, C_N64, C_GC, C_WII, C_SWITCH, C_DISC, C_MD, C_XBOX, C_NDS, C_PSP, C_COUNT };
struct ConsoleInfo { const char *id, *name, *shortName; u32 colour; bool playable; };
extern const ConsoleInfo CONSOLES[C_COUNT];
struct Detected { Console console = C_NONE; std::string title; };
Detected detectFile(const fs::path& p);
Detected detectBytes(const u8* d, size_t n);                       // from the first part of a file
bool loadGame(const fs::path& p, std::vector<u8>& out, std::string& err);  // unpacks .zip as needed
bool n64Whole(const std::vector<u8>& rom);                          // the first megabyte matches the cartridge's own checksum
bool looksLikeGame(const fs::path& p);                              // the name suggests a game, or an archive we can't open
bool worthChecking(const fs::path& p, long long size = -1);         // quick filter by name, or by size when the name has no known ending
std::string extOf(const fs::path& p);                               // lower-case ending such as ".gbc", or "" when a dot is just part of the title
std::string stemOf(const fs::path& p);
std::vector<std::string> cueFiles(const fs::path& cue);
