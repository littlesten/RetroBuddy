// Reads CD images: .cue with .bin files, a single .bin or .img, 2048-byte .iso, .chd and .pbp.
#pragma once
#include "util.h"
#include <memory>
struct DiscData { long long size = 0; virtual ~DiscData() {} virtual int read(long long off, u8* p, int n) = 0; };      // where sectors come from: a plain file, or one that has to be unpacked. read gives how much there was
struct DiscTrack { int file = 0, start = 0, pre = 0, len = 0, type = 2, size = 2352, stride = 2352; bool swap = false; long long off = 0; };      // start: where index 1 is, counted from 00:02:00. pre: gap before it that is in the file. type: 0 audio, 1 or 2 data
class Disc {
public:
  bool open(const fs::path& p, std::string& err);      // a .pbp holding several discs is opened as "name.pbp|2"
  bool ok() const { return !tracks.empty(); } int end() const { return total; } const std::vector<DiscTrack>& list() const { return tracks; }
  int trackAt(int lba) const; bool read(int lba, u8* out);                 // a whole 2352-byte sector; false past the end or on a read error
  bool audioOnly() const { return !tracks.empty() && !tracks[0].type; } char region(); bool badQ(int lba, u8* q) const;      // protected discs have a few odd position marks, listed in an .sbi file
private:
  bool openChd(const fs::path& p, std::string& err); bool openPbp(const fs::path& p, int which, std::string& err);
  std::vector<DiscTrack> tracks; std::vector<std::shared_ptr<DiscData>> files; int total = 0; std::map<int, std::vector<u8>> sbi; int bufAt = -1, bufN = 0; std::vector<u8> buf;
};
std::vector<std::string> discSet(const std::string& path);      // every disc of the game: what an .m3u lists, or the discs inside a .pbp
