#include "disc.h"
#include "detect.h"
#include "miniz.h"
#include <cstring>
#include <libchdr/chd.h>
static u8 bcd(int v) { return (u8)(v / 10 * 16 + v % 10); }
static int unbcd(u8 v) { return (v >> 4) * 10 + (v & 15); }
static int msf(const std::string& t) { int m = 0, s = 0, f = 0; if (sscanf(t.c_str(), "%d:%d:%d", &m, &s, &f) != 3 || m < 0 || s < 0 || f < 0 || m > 99) return -1; return (m * 60 + s) * 75 + f; }
namespace {
struct FileData : DiscData { std::ifstream f; int read(long long off, u8* p, int n) override { f.clear(); f.seekg(off); f.read((char*)p, n); int g = (int)f.gcount(); f.clear(); return g; } };
struct ChdData : DiscData {
  std::ifstream f; chd_file* c = nullptr; u32 hunk = 0; int at = -1; std::vector<u8> buf; ~ChdData() override { if (c) chd_close(c); }
  bool open(const fs::path& p) {
    f.open(p, std::ios::binary); if (!f) return false; static const core_file_callbacks CB = {[](void* a) -> uint64_t { auto& f = *(std::ifstream*)a; f.clear(); f.seekg(0, std::ios::end); auto n = f.tellg(); return n < 0 ? ~0ull : (uint64_t)n; }, [](void* o, size_t s, size_t n, void* a) -> size_t { auto& f = *(std::ifstream*)a; f.clear(); f.read((char*)o, (std::streamsize)(s * n)); return s ? (size_t)f.gcount() / s : 0; }, [](void*) { return 0; }, [](void* a, int64_t o, int w) { auto& f = *(std::ifstream*)a; f.clear(); f.seekg(o, w == SEEK_SET ? std::ios::beg : w == SEEK_CUR ? std::ios::cur : std::ios::end); return f ? 0 : -1; }};
    if (chd_open_core_file_callbacks(&CB, &f, CHD_OPEN_READ, nullptr, &c) != CHDERR_NONE) { c = nullptr; return false; } auto h = chd_get_header(c); hunk = h->hunkbytes; if (!hunk || hunk > 1 << 24 || hunk % 2448) return false; buf.resize(hunk); size = (long long)h->logicalbytes; return true;
  }
  int read(long long off, u8* p, int n) override { int got = 0; while (n > 0) { long long k = off / hunk; int o = (int)(off % hunk), m = std::min(n, (int)hunk - o); if (off < 0 || off >= size) break; if (k != at) { at = -1; if (chd_read(c, (u32)k, buf.data()) != CHDERR_NONE) break; at = (int)k; } memcpy(p, &buf[o], m); p += m; off += m; n -= m; got += m; } return got; }
};
struct PbpData : DiscData {      // a PlayStation disc wrapped for the PSP: groups of 16 sectors, each packed on its own
  std::ifstream f; struct Blk { u32 off, len; }; std::vector<Blk> t; long long data = 0; int at = -1; std::vector<u8> buf, in;
  int read(long long off, u8* p, int n) override {
    int got = 0; while (n > 0) { long long k = off / 0x9300; int o = (int)(off % 0x9300), m = std::min(n, 0x9300 - o); if (off < 0 || k >= (long long)t.size()) break;
      if (k != at) { at = -1; buf.assign(0x9300, 0); in.assign(t[k].len, 0); f.clear(); f.seekg(data + t[k].off); f.read((char*)in.data(), t[k].len); if (f.gcount() != (std::streamsize)t[k].len) break; if (t[k].len == 0x9300) buf = in; else if (tinfl_decompress_mem_to_mem(buf.data(), 0x9300, in.data(), in.size(), 0) != 0x9300) break; at = (int)k; }
      memcpy(p, &buf[o], m); p += m; off += m; n -= m; got += m; } return got; }
};
}
bool Disc::openChd(const fs::path& p, std::string& err) {
  auto c = std::make_shared<ChdData>(); err = "This .chd disc is damaged, or was made in a way that isn't supported."; if (!c->open(p)) return false; files.push_back(c); long long at = 0; int lba = 0;
  for (u32 i = 0; i < 99; i++) {
    char m[256] = {}, type[32] = {}, sub[32] = {}, pt[32] = {}, ps[32] = {}; int no, n = 0, pre = 0, post = 0; u32 got = 0, tag = 0; u8 fl = 0;
    if (chd_get_metadata(c->c, CDROM_TRACK_METADATA2_TAG, i, m, 255, &got, &tag, &fl) == CHDERR_NONE) { if (sscanf(m, "TRACK:%d TYPE:%31s SUBTYPE:%31s FRAMES:%d PREGAP:%d PGTYPE:%31s PGSUB:%31s POSTGAP:%d", &no, type, sub, &n, &pre, pt, ps, &post) < 4) return false; }
    else if (chd_get_metadata(c->c, CDROM_TRACK_METADATA_TAG, i, m, 255, &got, &tag, &fl) == CHDERR_NONE) { if (sscanf(m, "TRACK:%d TYPE:%31s SUBTYPE:%31s FRAMES:%d", &no, type, sub, &n) < 4) return false; } else break;
    if (n < 0 || n > 450000 || pre < 0 || pre > 450000 || post < 0 || post > 450000) return false; std::string y = type; DiscTrack t; t.stride = 2448; t.type = y == "AUDIO" ? 0 : y.compare(0, 5, "MODE1") == 0 ? 1 : 2; t.size = y == "MODE1" || y == "MODE2_FORM1" ? 2048 : y == "MODE2" || y == "MODE2_FORM_MIX" ? 2336 : y == "MODE2_FORM2" ? 0 : 2352; if (!t.size) return false; t.swap = !t.type;
    bool in = pt[0] == 'V'; if (in) { pre = std::min(pre, n); t.pre = pre; } t.start = lba + pre; t.len = in ? n - pre : n; t.off = at * 2448 + (long long)t.pre * 2448; lba = t.start + t.len + post; at += (n + 3) / 4 * 4; tracks.push_back(t);
  }
  if (tracks.empty()) return false; total = tracks.back().start + tracks.back().len; err.clear(); return true;
}
bool Disc::openPbp(const fs::path& p, int which, std::string& err) {
  auto d = std::make_shared<PbpData>(); d->f.open(p, std::ios::binary); err = "This .pbp file doesn't hold a PlayStation disc that can be read."; if (!d->f) return false; auto get = [&](long long o, void* q, int n) { d->f.clear(); d->f.seekg(o); d->f.read((char*)q, n); return d->f.gcount() == n; }; auto w = [](const u8* q) { u32 v; memcpy(&v, q, 4); return v; };
  u8 h[40], s[16]; if (!get(0, h, 40) || memcmp(h, "\0PBP", 4)) return false; long long at = w(h + 36); if (!get(at, s, 16)) return false; if (!memcmp(s, "PSTITLEIMG", 10)) { u8 o[4]; if (which < 0 || which > 4 || !get(at + 0x200 + which * 4, o, 4) || !w(o)) return false; at += w(o); if (!get(at, s, 16)) return false; } else if (which) return false; if (memcmp(s, "PSISOIMG0000", 12)) return false;
  std::vector<u8> x(0x100000 - 0x4000); if (!get(at + 0x4000, x.data(), (int)x.size())) return false; for (size_t i = 0; i + 32 <= x.size(); i += 32) { PbpData::Blk b{w(&x[i]), w(&x[i + 4]) & 0xFFFF}; if (!b.len) break; if (b.len > 0x9300) return false; d->t.push_back(b); } if (d->t.empty()) return false; d->data = at + 0x100000; d->size = (long long)d->t.size() * 0x9300; files.push_back(d);
  u8 toc[1020]; if (!get(at + 0x800, toc, 1020)) return false; int n = 0, end = (int)d->t.size() * 16; for (int i = 0; i < 102; i++) { const u8* q = toc + i * 10; auto pos = [&](const u8* m) { return (unbcd(m[0]) * 60 + unbcd(m[1])) * 75 + unbcd(m[2]); }; if (q[2] == 0xA2) { int e = pos(q + 7) - 150; if (e > 0 && e < end) end = e; } if (q[2] != bcd(n + 1) || n >= 99) continue; DiscTrack t; t.type = q[0] & 0x40 ? 2 : 0; t.start = n ? pos(q + 7) - 150 : 0; t.pre = n ? std::max(0, std::min(750, pos(q + 7) - pos(q + 3))) : 0; if (n && t.start - t.pre < tracks.back().start) t.pre = 0; if (t.start < 0 || (n && t.start <= tracks.back().start)) break; t.off = (long long)t.start * 2352; tracks.push_back(t); n++; }
  if (tracks.empty()) tracks.push_back(DiscTrack()); total = end; for (size_t i = 0; i < tracks.size(); i++) tracks[i].len = std::max(0, (i + 1 < tracks.size() ? tracks[i + 1].start - tracks[i + 1].pre : end) - tracks[i].start); err.clear(); return true;
}
bool Disc::open(const fs::path& p0, std::string& err) {
  tracks.clear(); files.clear(); sbi.clear(); total = 0; bufAt = -1; bufN = 0; std::error_code e; std::vector<long long> sizes, skips; int which = 0; fs::path p = p0; { std::string t = pstr(p0); size_t b = t.rfind('|'); if (b != t.npos && t.size() == b + 2) { which = t[b + 1] - '1'; p = upath(t.substr(0, b)); } } std::string x = extOf(p);
  auto add = [&](const fs::path& f) { auto d = std::make_shared<FileData>(); d->f.open(f, std::ios::binary); std::ifstream* s = &d->f; if (!*s) return false; files.push_back(d); long long n = (long long)fs::file_size(f, e), sk = 0; if (e) return false; if (extOf(f) == ".wav") { char h[12]; s->read(h, 12); while (s->read(h, 8)) { u32 z; memcpy(&z, h + 4, 4); if (!memcmp(h, "data", 4)) { sk = (long long)s->tellg(); n = std::min<long long>(n - sk, z); break; } s->seekg(z + (z & 1), std::ios::cur); } s->clear(); } sizes.push_back(n); skips.push_back(sk); return true; };
  if (x == ".chd") { if (!openChd(p, err)) { tracks.clear(); files.clear(); return false; } } else if (x == ".pbp") { if (!openPbp(p, which, err)) { tracks.clear(); files.clear(); return false; } } else if (x == ".cue") {
    struct T { int file, type, size, i0 = -1, i1 = -1, gap = 0; }; std::vector<T> t; int f = -1;
    for (auto l : readLines(p)) {
      size_t a = l.find_first_not_of(" \t\xEF\xBB\xBF"); if (a == l.npos) continue; l = l.substr(a); std::string w = lower(l.substr(0, l.find_first_of(" \t")));
      if (w == "file") { size_t q = l.find('"'), r = l.rfind('"'); std::string n = q != l.npos && r > q ? l.substr(q + 1, r - q - 1) : l.substr(5, l.rfind(' ') - 5); size_t sl = n.find_last_of("/\\"); fs::path d = p.parent_path() / upath(n); if (!fs::exists(d, e)) d = p.parent_path() / upath(sl == n.npos ? n : n.substr(sl + 1));      // some lists carry a folder from another computer
        if (!fs::exists(d, e)) for (fs::directory_iterator it(p.parent_path(), e), end; !e && it != end; it.increment(e)) if (lower(pstr(it->path().filename())) == lower(n)) { d = it->path(); break; }
        if (!add(d)) { err = "Part of this disc is missing: " + n; return false; } f++; }
      else if (w == "track" && f >= 0) { T k; k.file = f; std::string m = lower(l); k.type = m.find("audio") != m.npos || m.find("cdg") != m.npos ? 0 : m.find("mode1") != m.npos ? 1 : 2; size_t sl = m.find('/'); k.size = sl == m.npos ? 2352 : atoi(m.c_str() + sl + 1); if (k.size != 2352 && k.size != 2048 && k.size != 2336 && k.size != 2448) { err = "This disc image uses a layout that isn't supported."; return false; } t.push_back(k); }
      else if (w == "index" && !t.empty()) { int n = -1; char b[32] = {}; if (sscanf(l.c_str() + 5, "%d %31s", &n, b) == 2) { int v = msf(b); if (v >= 0) { if (n == 0) t.back().i0 = v; if (n == 1) t.back().i1 = v; } } }
      else if (w == "pregap" && !t.empty()) t.back().gap = std::max(0, msf(l.substr(6)));
    }
    if (t.empty()) { err = "This .cue file doesn't list any tracks."; return false; }
    int base = 0, extra = 0, cur = 0; long long off = 0; int from = 0;
    for (size_t i = 0; i < t.size(); i++) {
      T& k = t[i]; if (k.i1 < 0) k.i1 = std::max(0, k.i0); if (k.file != cur) { const DiscTrack& z = tracks.back(); base += from + (int)((sizes[cur] - (z.off - skips[cur] - (long long)z.pre * z.size)) / z.size); cur = k.file; off = 0; from = 0; }
      int first = k.i0 >= 0 && k.i0 <= k.i1 ? k.i0 : k.i1; if (i && t[i - 1].file == k.file) off += (long long)std::max(0, first - from) * t[i - 1].size; else off = (long long)first * k.size; from = first;
      extra += k.gap; DiscTrack d; d.file = k.file; d.type = k.type; d.size = d.stride = k.size; d.pre = k.i1 - first; d.start = base + extra + k.i1; d.off = skips[k.file] + off + (long long)d.pre * k.size; tracks.push_back(d);
    }
    for (size_t i = 0; i < tracks.size(); i++) { DiscTrack& d = tracks[i]; long long left = skips[d.file] + sizes[d.file] - d.off; int n = (int)std::max<long long>(0, left / d.size); if (i + 1 < tracks.size() && tracks[i + 1].file == d.file) n = std::min(n, tracks[i + 1].start - tracks[i + 1].pre - t[i + 1].gap - d.start); d.len = std::max(0, n); }
    total = tracks.back().start + tracks.back().len;
  } else {
    if (!add(p)) { err = "The disc image couldn't be opened."; return false; } DiscTrack d; u8 h[16] = {}; files[0]->read(0, h, 16); static const u8 sync[12] = {0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0}; d.size = d.stride = !memcmp(h, sync, 12) ? 2352 : 2048; d.type = d.size == 2352 && h[15] == 1 ? 1 : 2; d.len = (int)(sizes[0] / d.size); total = d.len; tracks.push_back(d);
  }
  if (total <= 0 || total > 100 * 60 * 75) { tracks.clear(); err = "This disc image is empty or damaged."; return false; }
  std::vector<u8> b; fs::path q = p; q.replace_extension(".sbi"); if (readFile(q, b, 1 << 20) && b.size() > 4 && !memcmp(b.data(), "SBI", 4)) for (size_t i = 4; i + 14 <= b.size();) { int l = (unbcd(b[i]) * 60 + unbcd(b[i + 1])) * 75 + unbcd(b[i + 2]) - 150; u8 k = b[i + 3]; size_t n = k == 1 ? 10 : 3; if (k < 1 || k > 3) break; std::vector<u8> v(b.begin() + i + 4, b.begin() + i + 4 + n); if (k == 1) sbi[l] = v; i += 4 + n; }
  return true;
}
int Disc::trackAt(int lba) const { int r = 0; for (size_t i = 0; i < tracks.size(); i++) if (lba >= tracks[i].start - tracks[i].pre) r = (int)i; return r; }
bool Disc::badQ(int lba, u8* q) const { auto i = sbi.find(lba); if (i == sbi.end()) return false; memcpy(q, i->second.data(), 10); return true; }
bool Disc::read(int lba, u8* out) {
  memset(out, 0, 2352); if (tracks.empty() || lba >= total) return false; const DiscTrack& t = tracks[trackAt(lba)]; int a = lba + 150, rel = lba - t.start; static const u8 sync[12] = {0, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 0};
  auto head = [&] { memcpy(out, sync, 12); out[12] = bcd(a / 4500 % 100); out[13] = bcd(a / 75 % 60); out[14] = bcd(a % 75); out[15] = (u8)t.type; }; if (rel < -t.pre || rel >= t.len) { if (t.type) { head(); if (t.type == 2) out[18] = out[22] = 0x20; } return a >= 0; }
  int key = lba; u8* dst = t.size == 2352 || t.size == 2448 ? out : t.size == 2336 ? out + 16 : out + (t.type == 1 ? 16 : 24); int want = std::min(t.size, 2352);
  if (key < bufAt || key >= bufAt + bufN || bufN == 0) {      // read ahead a little, within one track
    int n = std::max(1, std::min(16, t.len - rel)); buf.resize((size_t)16 * 2448); int got = files[t.file]->read(t.off + (long long)rel * t.stride, buf.data(), n * t.stride) / t.stride; bufAt = key; bufN = got; if (!got) return false;
  }
  memcpy(dst, buf.data() + (size_t)(key - bufAt) * t.stride, want); if (t.swap) for (int i = 0; i < 2352; i += 2) std::swap(out[i], out[i + 1]); if (t.size == 2048 || t.size == 2336) { head(); if (t.size == 2048 && t.type == 2) out[18] = out[22] = 8; } return true;
}
char Disc::region() {
  u8 s[2352]; if (!ok() || !read(4, s)) return 0; std::string t; for (int i = 24; i < 24 + 2048; i++) if (s[i] > 32 && s[i] < 127) t += (char)s[i]; if (t.find("LicensedbySonyComputerEntertainment") == t.npos) return 0; return t.find("Euro") != t.npos ? 'E' : t.find("Amer") != t.npos ? 'A' : 'I';
}
std::vector<std::string> discSet(const std::string& path) {
  fs::path p = upath(path); std::error_code e; std::vector<std::string> v; if (extOf(p) == ".m3u") { for (auto& l : readLines(p)) if (l[0] != '#') { fs::path q = upath(l); if (q.is_relative()) q = p.parent_path() / q; if (fs::exists(q, e)) v.push_back(pstr(q)); } return v; }
  if (extOf(p) == ".pbp") { Disc d; std::string er; for (int i = 1; i <= 5; i++) { std::string q = path + "|" + (char)('0' + i); if (d.open(upath(q), er)) v.push_back(q); else break; } if (v.size() > 1) return v; v.clear(); }
  return {path};
}
