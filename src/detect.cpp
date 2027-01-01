#include "detect.h"
#include "miniz.h"
#include <libchdr/chd.h>
#include <cstring>
const ConsoleInfo CONSOLES[C_COUNT] = {
  {"none", "Unknown", "?", 0x77736B, false}, {"gb", "Game Boy", "GB", 0x6D6961, true}, {"gbc", "Game Boy Color", "GBC", 0x4B3F8F, true},
  {"gba", "Game Boy Advance", "GBA", 0x3E5C9A, true}, {"ps1", "PlayStation", "PS1", 0x6E7378, true}, {"ps2", "PlayStation 2", "PS2", 0x24304F, true},
  {"n64", "Nintendo 64", "N64", 0x2F6B4A, true}, {"gc", "GameCube", "GC", 0x5A4A8C, true}, {"wii", "Wii", "WII", 0x5E8FA3, false},
  {"switch", "Switch", "NSW", 0xA8382F, false}, {"disc", "PS1 or PS2", "PS", 0x565B66, false},
  {"md", "Mega Drive", "MD", 0x7A2E2E, true}, {"xbox", "Xbox", "XBOX", 0x2C5A1E, true},
  {"nds", "Nintendo DS", "DS", 0x3F6674, true}, {"psp", "PSP", "PSP", 0x34363F, true}};
static const char XMARK[] = "MICROSOFT*XBOX*MEDIA"; static const long long XAT[] = {0x10000, 0x18310000};      // at the start of the game part of an Xbox disc: first thing in a trimmed image, further on in a full one
static std::string clean(const u8* d, size_t n) { std::string s; for (size_t i = 0; i < n && d[i]; i++) if (d[i] >= 32 && d[i] < 127) s += (char)d[i]; while (!s.empty() && s.back() == ' ') s.pop_back(); return s; }

// Nintendo DS: the header carries its own checksum, and says where in memory the program goes
static bool dsHeader(const u8* d, size_t n) { if (n < 0x200) return false; u32 c = 0xFFFF; for (int i = 0; i < 0x15E; i++) { c ^= d[i]; for (int b = 0; b < 8; b++) c = c & 1 ? c >> 1 ^ 0xA001 : c >> 1; } u32 at = d[0x28] | d[0x29] << 8 | d[0x2A] << 16 | (u32)d[0x2B] << 24; return c == (u32)(d[0x15E] | d[0x15F] << 8) && at >> 24 == 2; }
// What a PSP file's details say, such as its title
static std::string sfo(const u8* d, size_t n, const std::string& key) {
  auto w = [&](size_t i) { return i + 4 <= n ? d[i] | d[i + 1] << 8 | d[i + 2] << 16 | (u32)d[i + 3] << 24 : 0u; }; if (n < 20 || memcmp(d, "\0PSF", 4)) return ""; u32 k = w(8), v = w(12), c = w(16);
  for (u32 i = 0; i < c && i < 64 && 36 + i * 16 <= n; i++) { u32 a = k + (w(20 + i * 16) & 0xFFFF), b = v + w(32 + i * 16), z = w(24 + i * 16); if (a < n && b < n && clean(d + a, n - a) == key) return clean(d + b, std::min<size_t>(z, n - b)); } return "";
}

Detected detectBytes(const u8* d, size_t n) {
  Detected r; if (dsHeader(d, n)) { r.console = C_NDS; r.title = clean(d, 12); return r; }
  if (n >= 0x200 && (!memcmp(d + 0x100, "SEGA", 4) || !memcmp(d + 0x101, "SEGA", 4)) && memcmp(d + 0x100, "SEGA 32X", 8)) { r.console = C_MD; r.title = clean(d + 0x150, 48); return r; }      // Mega Drive: the maker's name in the header
  if (n >= 0x2A00 && d[0x280] == 'E' && d[0x281] == 'A' && d[0x2280] == 'S' && d[0x2281] == 'G') { r.console = C_MD; return r; }                                                 // the same, in a .smd file
  if (n >= 0x150) {                                    // Game Boy: the cartridge header carries its own checksum
    u8 x = 0; for (int i = 0x134; i <= 0x14C; i++) x = x - d[i] - 1;
    bool any = false; for (int i = 0x104; i < 0x134; i++) any |= d[i] != d[0x104];
    if (x == d[0x14D] && any) { r.console = d[0x143] & 0x80 ? C_GBC : C_GB; r.title = clean(d + 0x134, d[0x143] & 0x80 ? 15 : 16); return r; }
  }
  if (n >= 0xC0 && d[0xB2] == 0x96) {                  // Game Boy Advance: fixed byte plus header checksum
    u8 x = 0; for (int i = 0xA0; i <= 0xBC; i++) x -= d[i]; x -= 0x19;
    if (x == d[0xBD]) { r.console = C_GBA; r.title = clean(d + 0xA0, 12); return r; }
  }
  if (n >= 0x40) {                                     // N64: three possible byte orders
    static const u8 z[4] = {0x80, 0x37, 0x12, 0x40}, v[4] = {0x37, 0x80, 0x40, 0x12}, l[4] = {0x40, 0x12, 0x37, 0x80};
    int sw = !memcmp(d, z, 4) ? 0 : !memcmp(d, v, 4) ? 1 : !memcmp(d, l, 4) ? 3 : -1;
    if (sw >= 0) { u8 t[20]; for (int i = 0; i < 20; i++) t[i] = d[(0x20 + i) ^ sw]; r.console = C_N64; r.title = clean(t, 20); return r; }
    static const u8 gc[4] = {0xC2, 0x33, 0x9F, 0x3D}, wii[4] = {0x5D, 0x1C, 0x9E, 0xA3};
    if (!memcmp(d + 0x1C, gc, 4)) { r.console = C_GC; r.title = clean(d + 0x20, std::min<size_t>(64, n - 0x20)); return r; }
    if (!memcmp(d + 0x18, wii, 4)) { r.console = C_WII; r.title = clean(d + 0x20, std::min<size_t>(64, n - 0x20)); return r; }
  }
  if (n >= 0x100 && (!memcmp(d, "RVZ\1", 4) || !memcmp(d, "WIA\1", 4))) { r.console = d[0x4B] == 2 ? C_WII : C_GC; r.title = clean(d + 0x58 + 0x20, 64); return r; }
  if (n >= 16 && !memcmp(d, "\x01\xC0\x0B\xB1", 4)) { r.console = d[4] == 1 ? C_WII : C_GC; return r; }      // .gcz
  if (n >= 0x34 && !memcmp(d, "\x7F" "ELF", 4)) { if (d[4] == 1 && d[5] == 1 && d[18] == 8) r.console = (d[0x26] & 0xFF) == 0xA2 ? C_PSP : C_PS2; if (d[4] == 1 && d[5] == 2 && d[19] == 20) r.console = C_GC; return r; }      // homebrew programs: told apart by the processor they're for
  if (n >= 4 && !memcmp(d, "PFS0", 4)) { r.console = C_SWITCH; return r; }
  if (n >= 0x104 && !memcmp(d + 0x100, "HEAD", 4)) { r.console = C_SWITCH; return r; }
  if (n >= 8 && !memcmp(d, "MComprHD", 8)) { r.console = C_DISC; return r; }
  if (n >= 0x800 && !memcmp(d, "PS-X EXE", 8)) { r.console = C_PS1; return r; }
  if (n >= 8 && !memcmp(d, "CISO", 4)) { r.console = d[4] == 0 && d[5] == 0 && d[6] >= 1 && d[7] == 0 ? C_GC : C_PS2; return r; }      // two formats share the name: a GameCube one starts with a block size in megabytes
  return r;
}
// PlayStation discs: find SYSTEM.CNF in the disc's file list. "BOOT2" means PS2, "BOOT" means PS1.
static Detected detectDisc(std::ifstream& f, std::string* cnf = nullptr) {
  Detected r; u8 s[2352];
  auto sector = [&](int size, int off, u32 lba, u8* out) { f.clear(); f.seekg((std::streamoff)lba * size + off); f.read((char*)out, 2048); return (bool)f; };
  static const int L[][2] = {{2048, 0}, {2352, 24}, {2352, 16}, {2336, 8}, {2448, 24}};
  for (auto& l : L) {
    if (!sector(l[0], l[1], 16, s) || memcmp(s + 1, "CD001", 5)) continue;
    std::string sys = clean(s + 8, 32); bool ps = sys.find("PLAYSTATION") != sys.npos; if (sys == "PSP GAME") { r.console = C_PSP; return r; }
    u32 lba = s[158] | s[159] << 8 | s[160] << 16 | (u32)s[161] << 24, len = s[166] | s[167] << 8 | s[168] << 16 | (u32)s[169] << 24;
    for (u32 k = 0; k < std::min<u32>(len / 2048 + 1, 16); k++) {
      if (!sector(l[0], l[1], lba + k, s)) break;
      for (int p = 0; p < 2048 - 33 && s[p] >= 33; p += s[p]) {
        int nl = s[p + 32]; if (p + 33 + nl > 2048) break;
        std::string nm((char*)s + p + 33, nl);
        if (nm == "PSP_GAME") { r.console = C_PSP; return r; } if (lower(nm).rfind("system.cnf", 0) != 0) continue;
        u32 at = s[p + 2] | s[p + 3] << 8 | s[p + 4] << 16 | (u32)s[p + 5] << 24; if (!sector(l[0], l[1], at, s)) return r;
        std::string t = clean(s, 2048); if (cnf) *cnf = t; r.console = t.find("BOOT2") != t.npos ? C_PS2 : C_PS1; return r;
      }
    }
    if (ps) r.console = C_PS1;          // a few early PS1 discs have no SYSTEM.CNF
    return r;
  }
  return r;
}
std::string extOf(const fs::path& p) { std::string e = lower(pstr(p.extension())); if (e.size() < 2 || e.size() > 12) return ""; for (size_t i = 1; i < e.size(); i++) if (!isalnum((unsigned char)e[i])) return ""; return e; }
std::string stemOf(const fs::path& p) { std::string n = pstr(p.filename()); return n.substr(0, n.size() - extOf(p).size()); }
static bool knownExt(const std::string& e) {
  static const char* ex[] = {".gb", ".gbc", ".cgb", ".sgb", ".zip", ".gba", ".agb", ".z64", ".n64", ".v64", ".cue", ".bin", ".iso", ".img", ".chd", ".pbp", ".psexe", ".cso", ".zso", ".ciso", ".gcz", ".dol", ".elf", ".xiso", ".rvz", ".wia", ".gcm", ".nsp", ".xci", ".md", ".gen", ".smd", ".nds", ".dsi", ".srl", ".prx"};
  for (auto x : ex) if (e == x) return true; return false;
}
static bool gbName(const std::string& e) { return e == ".gb" || e == ".gbc" || e == ".cgb" || e == ".sgb"; }
// Same, but also trusts a Game Boy file name when the header has been edited (translations, hacks, homebrew) and copes with a 512-byte copier header.
static Detected detectNamed(const u8* d, size_t n, u64 fileSize, const std::string& ext) {
  if (!knownExt(ext) || ext == ".bin" || ext == ".img" || ext == ".md" || ext == ".gen" || ext == ".smd") {      // nothing in the name to go on, so ask for stronger proof than the one-byte checksum
    size_t o = fileSize % 0x4000 == 512 ? 512 : 0; if (n < o + 0x150) return {}; Detected r = detectBytes(d, n); if (r.console == C_MD) return r; r = detectBytes(d + o, n - o);
    if ((r.console == C_GB || r.console == C_GBC) && mz_crc32(MZ_CRC32_INIT, d + o + 0x104, 0x30) != 0x46195417) return {}; return r;
  }
  Detected r = detectBytes(d, n); if (r.console != C_NONE) return r;
  if (ext == ".dol" && n >= 0x100) { auto w = [&](int i) { return (u32)d[i] << 24 | d[i + 1] << 16 | d[i + 2] << 8 | d[i + 3]; }; if (w(0) >= 0x100 && w(0) < fileSize && w(0x48) >> 24 == 0x80 && w(0xE0) >> 24 == 0x80) r.console = C_GC; return r; }
  bool gb = gbName(ext); size_t o = fileSize % 0x4000 == 512 ? 512 : 0;
  if (o && n >= o + 0x150) { r = detectBytes(d + o, n - o); if (r.console == C_GB || r.console == C_GBC) return r; r = {}; }
  if ((ext == ".gba" || ext == ".agb") && n >= 0xC0 && d[3] == 0xEA) { r.console = C_GBA; if (d[0xB2] == 0x96) r.title = clean(d + 0xA0, 12); return r; }      // homebrew often leaves the header unfinished; every GBA game starts with a jump
  if (gb && n >= o + 0x150 && fileSize >= 0x4000) { const u8* h = d + o; bool blank = true; for (int i = 0x100; i < 0x150; i++) blank &= h[i] == h[0x100]; if (!blank) { r.console = h[0x143] & 0x80 ? C_GBC : C_GB; r.title = clean(h + 0x134, h[0x143] & 0x80 ? 15 : 16); } }
  return r;
}
std::vector<std::string> cueFiles(const fs::path& cue) {
  std::vector<std::string> v; for (auto& l : readLines(cue)) { size_t a = lower(l).find("file"); if (a == l.npos) continue; size_t q = l.find('"'), e = l.rfind('"'); if (q != l.npos && e > q) v.push_back(l.substr(q + 1, e - q - 1)); }
  return v;
}
bool worthChecking(const fs::path& p, long long size) {
  std::string e = extOf(p), n = pstr(p.filename()); if (knownExt(e)) return true; if (n.empty() || n[0] == '.') return false;
  for (auto x : {".sav", ".srm", ".tmp", ".part", ".crdownload", ".bak", ".state", ".txt", ".7z", ".rar"}) if (e == x) return false;
  // no ending, or one we don't know: only bother opening it if it's the size of a cartridge
  if (size < 0) { std::error_code ec; if (!fs::is_regular_file(p, ec)) return false; size = (long long)fs::file_size(p, ec); if (ec) return false; }
  return size >= 0x8000 && size <= (64 << 20) && (size % 0x4000 == 0 || size % 0x4000 == 512);
}
bool looksLikeGame(const fs::path& p) { std::string e = extOf(p); return e != ".bin" && e != ".img" && e != ".md" && (knownExt(e) || (e.empty() && worthChecking(p)) || e == ".7z" || e == ".rar"); }
static bool unzip(const fs::path& p, std::vector<u8>& out, size_t headOnly, Detected* what = nullptr) {
  std::ifstream zf(p, std::ios::binary); std::error_code ze; u64 zn = fs::file_size(p, ze); if (!zf || ze) return false; mz_zip_archive a; memset(&a, 0, sizeof a); a.m_pIO_opaque = &zf;      // read a piece at a time, as DS games can be half a gigabyte
  a.m_pRead = [](void* o, mz_uint64 at, void* to, size_t n) -> size_t { auto& f = *(std::ifstream*)o; f.clear(); f.seekg((std::streamoff)at); f.read((char*)to, (std::streamsize)n); return (size_t)f.gcount(); }; if (!mz_zip_reader_init(&a, zn, 0)) return false;
  bool ok = false;
  for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&a) && !ok; i++) {
    mz_zip_archive_file_stat st; if (!mz_zip_reader_file_stat(&a, i, &st) || st.m_is_directory) continue;
    fs::path n = upath(st.m_filename); if (!worthChecking(n, (long long)st.m_uncomp_size) || extOf(n) == ".zip" || st.m_uncomp_size > (extOf(n) == ".nds" || extOf(n) == ".dsi" || extOf(n) == ".srl" ? 512u << 20 : 64u << 20)) continue;
    if (headOnly) {
      auto* it = mz_zip_reader_extract_iter_new(&a, i, 0); if (!it) continue;
      out.resize(std::min<size_t>(headOnly, (size_t)st.m_uncomp_size)); size_t g = mz_zip_reader_extract_iter_read(it, out.data(), out.size()); mz_zip_reader_extract_iter_free(it); ok = g == out.size() && g;
    } else { out.resize((size_t)st.m_uncomp_size); ok = mz_zip_reader_extract_to_mem(&a, i, out.data(), out.size(), 0); }
    if (ok) { Detected w = detectNamed(out.data(), out.size(), st.m_uncomp_size, extOf(n)); if (w.console == C_NONE) ok = false; else if (what) *what = w; }
  }
  mz_zip_reader_end(&a); return ok;
}
// Is a compressed DVD an Xbox game? Unpacks just the piece holding the mark.
static bool xboxChd(const fs::path& p) {
  chd_file* c = nullptr; if (chd_open(pstr(p).c_str(), CHD_OPEN_READ, nullptr, &c) != CHDERR_NONE) return false; const chd_header* h = chd_get_header(c); bool yes = false;
  if (h->hunkbytes && h->hunkbytes <= (16u << 20)) { std::vector<u8> b(h->hunkbytes); for (auto at : XAT) if ((u64)at + 20 <= h->logicalbytes && chd_read(c, (u32)(at / h->hunkbytes), b.data()) == CHDERR_NONE && at % h->hunkbytes + 20 <= h->hunkbytes && !memcmp(&b[(size_t)(at % h->hunkbytes)], XMARK, 20)) yes = true; } chd_close(c); return yes;
}
// Sixteen blocks into a disc is its label. These fetch that block out of the compressed kinds, to see whether it's a PSP game.
static bool lz4(const u8* s, size_t n, u8* o, size_t cap) {
  size_t i = 0, w = 0; auto more = [&](size_t v) { if (v == 15) while (i < n) { v += s[i]; if (s[i++] != 255) break; } return v; };
  while (i < n && w < cap) { u8 t = s[i++]; size_t k = more(t >> 4); if (i + k > n) return false; for (; k && w < cap; k--) o[w++] = s[i++]; if (w >= cap || i + 2 > n) break; size_t back = s[i] | s[i + 1] << 8; i += 2; if (!back || back > w) return false; for (size_t m = more(t & 15) + 4; m && w < cap; m--, w++) o[w] = o[w - back]; } return w == cap;
}
static bool pspLabel(const u8* s) { return !memcmp(s, "\1CD001", 6) && !memcmp(s + 8, "PSP GAME", 8); }
static bool pspCso(std::ifstream& f) {
  u8 h[24] = {}; f.clear(); f.seekg(0); f.read((char*)h, 24); u32 bs = h[16] | h[17] << 8 | h[18] << 16 | (u32)h[19] << 24; if (bs < 2048 || bs > (1u << 20) || bs & (bs - 1)) return false; u32 k = 0x8000 / bs, x[2] = {}; f.seekg(24 + (std::streamoff)k * 4); if (!f.read((char*)x, 8)) return false;
  u64 a = (u64)(x[0] & 0x7FFFFFFF) << h[21], b = (u64)(x[1] & 0x7FFFFFFF) << h[21]; if (b <= a || b - a > bs * 2ull + 4096) return false; std::vector<u8> in((size_t)(b - a)), out(bs); f.seekg((std::streamoff)a); if (!f.read((char*)in.data(), in.size())) return false; const u32 off = 0x8000 % bs;
  if (x[0] >> 31) return in.size() >= off + 2048 && pspLabel(&in[off]); if (h[0] == 'Z') { if (!lz4(in.data(), in.size(), out.data(), bs)) return false; } else if (tinfl_decompress_mem_to_mem(out.data(), bs, in.data(), in.size(), 0) != bs) return false; return pspLabel(&out[off]);
}
static bool pspChd(const fs::path& p, bool cd) {
  chd_file* c = nullptr; if (chd_open(pstr(p).c_str(), CHD_OPEN_READ, nullptr, &c) != CHDERR_NONE) return false; const chd_header* h = chd_get_header(c); const u64 at = cd ? 16 * 2448 : 0x8000; bool yes = false;
  if (h->hunkbytes && h->hunkbytes <= (16u << 20) && at + 2048 <= h->logicalbytes) { std::vector<u8> b(h->hunkbytes); size_t o = (size_t)(at % h->hunkbytes); if (chd_read(c, (u32)(at / h->hunkbytes), b.data()) == CHDERR_NONE && o + 64 <= b.size()) yes = pspLabel(&b[o]) || pspLabel(&b[o + 16]); } chd_close(c); return yes;
}
Detected detectFile(const fs::path& p) {
  std::string e = extOf(p); std::vector<u8> h;
  if (e == ".zip") { Detected w; if (unzip(p, h, 0x2A00, &w)) return w; return {}; }
  if (e == ".cue") { auto v = cueFiles(p); if (v.empty()) return {}; std::ifstream f(p.parent_path() / upath(v[0]), std::ios::binary); if (!f) return {}; return detectDisc(f); }
  std::ifstream f(p, std::ios::binary); if (!f) return {};
  h.resize(0x2A00); f.read((char*)h.data(), h.size()); h.resize((size_t)f.gcount());
  if (h.size() > 8 && !memcmp(h.data(), "CISO", 4) && detectBytes(h.data(), 8).console == C_GC) { f.clear(); f.seekg(0x8000); f.read((char*)h.data(), h.size()); h.resize((size_t)f.gcount()); Detected d = detectBytes(h.data(), h.size()); if (d.console != C_WII) d.console = C_GC; return d; }
  if (h.size() > 24 && !memcmp(h.data(), "ZISO", 4)) { Detected d; d.console = pspCso(f) ? C_PSP : C_PS2; return d; } if (h.size() > 24 && !memcmp(h.data(), "CISO", 4)) { Detected d; d.console = pspCso(f) ? C_PSP : C_PS2; return d; }
  std::error_code ec; Detected d = detectNamed(h.data(), h.size(), fs::file_size(p, ec), e); if ((d.console != C_NONE && d.console != C_DISC) || !knownExt(e) || e == ".md" || e == ".gen" || e == ".smd") return d;
  if (h.size() >= 56 && !memcmp(h.data(), "MComprHD", 8)) {      // a compressed disc: CDs list their tracks, DVDs don't. PS1 games are CDs and nearly all PS2 games are DVDs.
    u64 at = 0; for (int i = 48; i < 56; i++) at = at << 8 | h[i]; for (int hop = 0; at && hop < 50; hop++) { u8 m[16]; f.clear(); f.seekg((std::streamoff)at); if (!f.read((char*)m, 16)) break; if (!memcmp(m, "CHT2", 4) || !memcmp(m, "CHTR", 4)) { d.console = pspChd(p, true) ? C_PSP : C_PS1; return d; } if (!memcmp(m, "DVD ", 4)) { d.console = xboxChd(p) ? C_XBOX : pspChd(p, false) ? C_PSP : C_PS2; return d; } if (!memcmp(m, "CHGD", 4) || !memcmp(m, "CHGT", 4)) return {}; at = 0; for (int i = 8; i < 16; i++) at = at << 8 | m[i]; } d.console = C_DISC; return d;
  }
  if (h.size() >= 40 && !memcmp(h.data(), "\0PBP", 4)) {      // the PSP's package: a PS1 game, or a game of its own. Updates and extras come in them too, and those are left alone
    u32 at = h[0x24] | h[0x25] << 8 | h[0x26] << 16 | (u32)h[0x27] << 24; char m[8] = {}; f.clear(); f.seekg(at); f.read(m, 8); if (!memcmp(m, "PSISOIMG", 8) || !memcmp(m, "PSTITLEI", 8)) { d.console = C_PS1; return d; } at = h[8] | h[9] << 8 | h[10] << 16 | (u32)h[11] << 24; std::vector<u8> s(16384); f.clear(); f.seekg(at); f.read((char*)s.data(), s.size()); s.resize((size_t)f.gcount()); std::string kind = sfo(s.data(), s.size(), "CATEGORY"); if (kind == "MG" || kind == "EG") { d.console = C_PSP; d.title = sfo(s.data(), s.size(), "TITLE"); } return d;
  }
  for (auto at : XAT) { char m[20] = {}; f.clear(); f.seekg(at); if (f.read(m, 20) && !memcmp(m, XMARK, 20)) { d.console = C_XBOX; d.title.clear(); return d; } }
  return detectDisc(f);
}
std::string discCnf(const fs::path& p) { std::string t; std::ifstream f(discFile(p).file, std::ios::binary); if (f) detectDisc(f, &t); return t; }
DiscFile discFile(const fs::path& p) {
  DiscFile r; r.file = p; std::string e = extOf(p); if (e == ".cue") { auto v = cueFiles(p); if (!v.empty()) r.file = p.parent_path() / upath(v[0]); return r; } if (e != ".bin" && e != ".img" && e != ".iso") { r.sector = 0; return r; }
  std::ifstream f(p, std::ios::binary); u8 s[16] = {}; f.read((char*)s, 16); static const u8 sync[12] = {0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0}; r.sector = !memcmp(s, sync, 12) ? 2352 : 2048; return r;
}
u32 discId(const fs::path& p) { fs::path q = discFile(p).file; std::ifstream f(q, std::ios::binary); std::vector<u8> b(1 << 20); f.read((char*)b.data(), b.size()); b.resize((size_t)f.gcount()); std::error_code e; u64 n = fs::file_size(q, e); u32 c = (u32)mz_crc32(MZ_CRC32_INIT, b.data(), b.size()); return (u32)mz_crc32(c, (const u8*)&n, 8); }
bool loadGame(const fs::path& p, std::vector<u8>& out, std::string& err) {
  bool ok = lower(pstr(p.extension())) == ".zip" ? unzip(p, out, 0) : readFile(p, out, 600u << 20);
  if (!ok) err = "The game file couldn't be opened. It may have been moved, or the zip may be damaged."; if (Console c = ok && out.size() % 0x4000 == 512 ? detectBytes(out.data(), out.size()).console : C_MD; c != C_MD && c != C_NDS) out.erase(out.begin(), out.begin() + 512); return ok;
}
// The sum the console itself works out before starting a cartridge. Four kinds of cartridge do it slightly differently, so any match will do.
bool n64Whole(const std::vector<u8>& r) {
  if (r.size() < 0x101000) return r.size() >= 0x10000 && r.size() % 0x10000 == 0;      /* too small for the sum to cover (homebrew): a rounded size will have to do */ int sw = r[0] == 0x80 ? 0 : r[0] == 0x37 ? 1 : r[0] == 0x40 ? 3 : -1; if (sw < 0) return false; auto w = [&](size_t i) { return (u32)r[i ^ sw] << 24 | r[(i + 1) ^ sw] << 16 | r[(i + 2) ^ sw] << 8 | r[(i + 3) ^ sw]; }; auto rol = [](u32 v, u32 n) { n &= 31; return n ? v << n | v >> (32 - n) : v; };
  static const struct { int kind; u32 seed; } K[] = {{2, 0xF8CA4DDC}, {3, 0xA3886759}, {5, 0xDF26F436}, {6, 0x1FEA617A}};
  for (auto& k : K) {
    u32 a = k.seed, b = a, c = a, d = a, e = a, f = a; for (size_t i = 0x1000; i < 0x101000; i += 4) { u32 v = w(i); if (f + v < f) d++; f += v; c ^= v; u32 q = rol(v, v); e += q; if (b > v) b ^= q; else b ^= f ^ v; if (k.kind == 5) a += w(0x750 + (i & 0xFF)) ^ v; else a += e ^ v; }
    u32 x, y; if (k.kind == 3) { x = (f ^ d) + c; y = (e ^ b) + a; } else if (k.kind == 6) { x = f * d + c; y = e * b + a; } else { x = f ^ d ^ c; y = e ^ b ^ a; } if (x == w(16) && y == w(20)) return true;
  } return false;
}
