// BIOS files. They can't come with the app, so the user puts in copies from their own consoles. They're recognised by what's inside, whatever they're called.
#pragma once
#include "util.h"
enum BiosKind { BIOS_NONE, BIOS_PS1, BIOS_PS2, BIOS_XBOOT, BIOS_XBOX };      // XBOOT: the Xbox's 512-byte boot ROM. XBOX: its main BIOS
struct Bios { fs::path file; std::string inZip; int kind = BIOS_NONE; char region = 0; int version = 0; bool bad = false; };      // region: E Europe, A America, J Japan, H Asia, C China. bad: a copy known to be damaged
Bios biosIn(const fs::path& p);                         // what one file, or the first BIOS in a .zip, is
std::vector<Bios> findBios(const fs::path& dir);
std::vector<fs::path> biosParts(const Bios& b);         // the file and the parts of the same console saved beside it
std::string biosName(const Bios& b);                    // such as "PlayStation 2, Europe, version 2.20"
char disc2Region(const fs::path& disc);                 // which region a PlayStation 2 disc is for, or 0 if it doesn't say
std::string readyBios2(const std::vector<Bios>& all, char want, const fs::path& to);      // these copy the best match to where a core looks. Gives its file name, or "" if it couldn't
bool readyBios1(const std::vector<Bios>& all, const fs::path& to);
int readyXbox(const std::vector<Bios>& all, const fs::path& to);      // 0 ready, 1 no boot ROM, 2 no main BIOS, 3 neither, 4 the disk is full
