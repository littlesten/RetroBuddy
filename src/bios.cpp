#include "bios.h"
#include <mutex>
#include "detect.h"
#include "miniz.h"
#include <cstring>
static bool rightSize(u64 n) { return n == 512 || n == (256u << 10) || n == (512u << 10) || n == (1u << 20) || (n >= (4u << 20) && n <= (8u << 20)); }
static bool identify(const std::vector<u8>& d, Bios& b) {
  const size_t n = d.size(); if (!rightSize(n)) return false; auto w = [&](size_t i) { return d[i] | d[i + 1] << 8 | d[i + 2] << 16 | (u32)d[i + 3] << 24; };
  if (n == 512) { if (d[0] != 0x33 || d[1] != 0xC0) return false; b.kind = BIOS_XBOOT; b.bad = d[510] != 0x02 || d[511] != 0xEE; return true; }
  if (n >= (4u << 20)) {      // PlayStation 2: holds a small list of files; one of them, ROMVER, says what it is
    size_t i = 0; for (; i + 16 < (512u << 10); i += 16) if (!memcmp(&d[i], "RESET\0\0\0\0", 10)) break; if (i + 16 >= (512u << 10)) return false; size_t at = 0;
    for (; i + 16 <= n && d[i]; i += 16) { if (!memcmp(&d[i], "ROMVER\0", 7)) { if (at + 14 > n) return false; b.version = atoi(std::string(d.begin() + (long)at, d.begin() + (long)at + 4).c_str()); b.region = (char)d[at + 4]; b.kind = BIOS_PS2; return b.version > 0; } at += ((size_t)w(i + 12) + 15) & ~(size_t)15; if (at >= n) return false; } return false;
  }
  if (n == (512u << 10)) {      // PlayStation: Sony's name near the start, and in most of them the version near the end
    static const char sony[] = "Sony Computer Entertainment Inc"; if (std::search(d.begin(), d.begin() + 0x400, sony, sony + sizeof sony - 1) != d.begin() + 0x400) {
      b.kind = BIOS_PS1; static const char ver[] = "System ROM Version "; auto v = std::search(d.begin() + 0x70000, d.end(), ver, ver + sizeof ver - 1); if (d.end() - v < 40) return true; std::string t; for (v += sizeof ver - 1; v != d.end() && *v >= 32 && *v < 127 && t.size() < 24; ++v) t += (char)*v;
      if (t.size() > 3) b.version = (t[0] - '0') * 100 + (t[2] - '0') * 10; if (!t.empty() && strchr("AEJ", t.back())) b.region = t.back(); return true; }
  }
  // Xbox: from 0x80 there's a program of nine-byte steps for the boot ROM, ending with step EE
  int steps = 0; for (size_t i = 0x80; i + 9 <= 0x4000; i += 9) { u8 op = d[i]; if (op == 0xEE) break; if (!((op >= 2 && op <= 9) || op == 0x11 || op == 0x12)) return false; steps++; } if (steps < 20 || steps > 1500) return false; b.kind = BIOS_XBOX; return true;
}
static bool isPart(const fs::path& p) { std::string x = extOf(p); for (auto k : {".rom1", ".rom2", ".erom", ".nvm", ".mec", ".diff", ".inf"}) if (x == k) return true; return false; }      // the lesser parts of a PlayStation 2, which can look like the main one
static bool fetch(const Bios& b, const std::string& inZip, std::vector<u8>& out) {
  if (b.inZip.empty()) return readFile(b.file, out, 9 << 20); std::vector<u8> z; if (!readFile(b.file, z, 64 << 20)) return false; mz_zip_archive a{}; if (!mz_zip_reader_init_mem(&a, z.data(), z.size(), 0)) return false; size_t n = 0; void* p = mz_zip_reader_extract_file_to_heap(&a, inZip.c_str(), &n, 0); if (p) { out.assign((u8*)p, (u8*)p + n); mz_free(p); } mz_zip_reader_end(&a); return p != nullptr;
}
static std::vector<Bios> look(const fs::path& p) { static std::recursive_mutex lock; std::lock_guard<std::recursive_mutex> hold(lock);      // remembers what it has seen, as folders are looked through often
  std::error_code e; u64 n = fs::file_size(p, e); if (e) return {}; const bool zip = extOf(p) == ".zip"; if (zip ? n > (40u << 20) : !rightSize(n)) return {};
  static std::map<std::string, std::vector<Bios>> seen; std::string key = pstr(p) + fmt("|%llu|%lld", (unsigned long long)n, (long long)fs::last_write_time(p, e).time_since_epoch().count()); auto s = seen.find(key); if (s != seen.end()) return s->second;
  std::vector<Bios> r; std::vector<u8> d; Bios b; b.file = p;
  if (!zip) { if (!isPart(p) && readFile(p, d, 9 << 20) && identify(d, b)) r.push_back(b); return seen[key] = r; }
  std::vector<u8> z; mz_zip_archive a{}; if (readFile(p, z, 40 << 20) && mz_zip_reader_init_mem(&a, z.data(), z.size(), 0)) { for (mz_uint i = 0; i < mz_zip_reader_get_num_files(&a); i++) { mz_zip_archive_file_stat st; if (!mz_zip_reader_file_stat(&a, i, &st) || st.m_is_directory || isPart(upath(st.m_filename)) || !rightSize(st.m_uncomp_size)) continue; Bios q; q.file = p; d.resize((size_t)st.m_uncomp_size); if (mz_zip_reader_extract_to_mem(&a, i, d.data(), d.size(), 0) && identify(d, q)) { q.inZip = st.m_filename; r.push_back(q); } } mz_zip_reader_end(&a); }
  return seen[key] = r;
}
Bios biosIn(const fs::path& p) { auto v = look(p); return v.empty() ? Bios() : v[0]; }
std::vector<Bios> findBios(const fs::path& dir) {
  std::vector<Bios> r; std::error_code e; int seen = 0; for (fs::recursive_directory_iterator it(dir, fs::directory_options::skip_permission_denied, e), z; !e && it != z && seen < 400; it.increment(e)) { if (it.depth() > 3) it.disable_recursion_pending(); std::error_code q; if (!it->is_regular_file(q)) continue; seen++; for (auto& b : look(it->path())) r.push_back(b); } return r;
}
std::vector<fs::path> biosParts(const Bios& b) {
  std::vector<fs::path> v{b.file}; if (b.kind != BIOS_PS2 || !b.inZip.empty()) return v; std::string stem = lower(pstr(b.file.stem())); std::error_code e;
  for (fs::directory_iterator it(b.file.parent_path(), e), z; !e && it != z; it.increment(e)) { std::error_code q; fs::path p = it->path(); if (p == b.file || !it->is_regular_file(q) || lower(pstr(p.stem())) != stem) continue; if (isPart(p)) v.push_back(p); } return v;
}
std::string biosName(const Bios& b) {
  static const char* K[] = {"", "PlayStation", "PlayStation 2", "Xbox boot ROM", "Xbox main BIOS"}; std::string s = K[b.kind]; if (b.region) s += b.region == 'E' ? ", Europe" : b.region == 'A' ? ", America" : b.region == 'J' ? ", Japan" : b.region == 'H' ? ", Asia" : b.region == 'C' ? ", China" : ""; if (b.version) s += fmt(", version %d.%02d", b.version / 100, b.version % 100); if (b.bad) s += " (this copy looks damaged)"; return s;
}
char disc2Region(const fs::path& p) {
  if (!discFile(p).sector) return 0; std::string t = discCnf(p);      // the program's name begins with a code for the region
  for (size_t i = t.find("cdrom0:"); i != t.npos; i = t.find("cdrom0:", i + 7)) { std::string c = lower(t.substr(i + 7, 6)); while (!c.empty() && (c[0] == '\\' || c[0] == '/')) c.erase(0, 1); c.resize(4, ' '); if (c == "sles" || c == "sces") return 'E'; if (c == "slus" || c == "scus") return 'A'; if (c == "slps" || c == "slpm" || c == "scps" || c == "pbpx") return 'J'; if (c == "slka" || c == "scka" || c == "scaj" || c == "slaj") return 'H'; } return 0;
}
std::string readyBios2(const std::vector<Bios>& all, char want, const fs::path& to) {
  const Bios* b = nullptr; for (auto& q : all) if (q.kind == BIOS_PS2) if (!b || (q.region == want) > (b->region == want) || ((q.region == want) == (b->region == want) && q.version > b->version)) b = &q; if (!b) return "";
  std::vector<u8> d, was; if (!fetch(*b, b->inZip, d)) return ""; std::string n = fmt("ps2-%c%04d.bin", isalnum((u8)b->region) ? b->region : 'X', b->version); std::error_code e; fs::create_directories(to, e); if ((!readFile(to / n, was, 9 << 20) || was != d) && !writeFile(to / n, d.data(), d.size())) return "";
  std::string stem = b->inZip.empty() ? pstr(b->file.stem()) : b->inZip.substr(0, b->inZip.rfind('.')); for (auto x : {"rom1", "ROM1", "nvm", "NVM", "mec", "MEC"}) {      // the console's other parts, when they were copied as well
    std::string l = lower(x); fs::path t = to / (l == "rom1" ? n + ".rom1" : n.substr(0, n.size() - 4) + "." + l); if (fs::exists(t, e)) continue; Bios q = *b; if (q.inZip.empty()) q.file = b->file.parent_path() / upath(stem + "." + x); std::vector<u8> o; if (fetch(q, stem + "." + x, o) && !o.empty() && o.size() <= (8u << 20)) writeFile(t, o.data(), o.size()); }
  return n;
}
static bool put(const Bios& b, const fs::path& to) { std::vector<u8> d, was; if (!fetch(b, b.inZip, d)) return false; return (readFile(to, was, 9 << 20) && was == d) || writeFile(to, d.data(), d.size()); }
bool readyBios1(const std::vector<Bios>& all, const fs::path& to) {      // the cores want one for each region, by these names. A region without its own gets the newest there is
  std::error_code e; fs::create_directories(to, e); bool any = false; for (auto& r : {std::make_pair('E', "scph5502.bin"), std::make_pair('A', "scph5501.bin"), std::make_pair('J', "scph5500.bin")}) { const Bios* b = nullptr; for (auto& q : all) if (q.kind == BIOS_PS1 && (!b || (q.region == r.first) > (b->region == r.first) || ((q.region == r.first) == (b->region == r.first) && q.version > b->version))) b = &q; if (b) any |= put(*b, to / r.second); } return any;
}
int readyXbox(const std::vector<Bios>& all, const fs::path& to) {
  const Bios *boot = nullptr, *mainB = nullptr; for (auto& q : all) { if (q.kind == BIOS_XBOOT && (!boot || (boot->bad && !q.bad))) boot = &q; if (q.kind == BIOS_XBOX && !mainB) mainB = &q; } if (!boot || !mainB) return (boot ? 0 : 1) + (mainB ? 0 : 2); std::error_code e; fs::create_directories(to, e); return put(*boot, to / "mcpx_1.0.bin") && put(*mainB, to / "Complex_4627v1.03.bin") ? 0 : 4;      // the names the core looks for, whatever these really are
}
