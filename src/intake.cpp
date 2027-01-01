#include "intake.h"
#include "bios.h"
#include <algorithm>
#include <chrono>
#include <clocale>
#include <cstring>
#define LIBARCHIVE_STATIC
#include <archive.h>
#include <archive_entry.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif
const char* consoleFolder(Console c);
static std::string size(u64 b) { return b >= 1000000000ull ? fmt("%.1f GB", b / 1e9) : fmt("%d MB", (int)(b / 1000000 + 1)); }
// ---- archives, and the several ways they come in parts
static bool digits(const std::string& s, size_t a, size_t n) { if (a + n > s.size() || !n) return false; for (size_t i = a; i < a + n; i++) if (!isdigit((unsigned char)s[i])) return false; return true; }
static int partNo(const std::string& n, size_t* at = nullptr, size_t* len = nullptr) {      // "game.part02.rar" and "game.7z.002" -> 2; 0 if it isn't a numbered part
  if (n.size() > 4 && n.substr(n.size() - 4) == ".rar") { size_t e = n.size() - 4, s = e; while (s && isdigit((unsigned char)n[s - 1])) s--; if (s < e && e - s < 5 && s >= 5 && n.substr(s - 5, 5) == ".part") { if (at) *at = s, *len = e - s; return atoi(n.substr(s, e - s).c_str()); } }
  if (n.size() > 7 && n[n.size() - 4] == '.' && digits(n, n.size() - 3, 3)) { std::string b = n.substr(0, n.size() - 4); if (b.size() > 3 && (b.substr(b.size() - 3) == ".7z" || (b.size() > 4 && (b.substr(b.size() - 4) == ".zip" || b.substr(b.size() - 4) == ".rar")))) { if (at) *at = n.size() - 3, *len = 3; return atoi(n.substr(n.size() - 3).c_str()); } }
  return 0;
}
bool isArchive(const fs::path& p) { std::string n = lower(pstr(p.filename())), e = extOf(p); if (n.empty() || n[0] == '.') return false; int k = partNo(n); if (k) return k == 1; return e == ".zip" || e == ".7z" || e == ".rar"; }
bool laterPart(const fs::path& p) { std::string n = lower(pstr(p.filename())), e = extOf(p); if (partNo(n) > 1) return true; return e.size() == 4 && (e[1] == 'r' || e[1] == 'z') && digits(e, 2, 2); }      // .r00, .r01 and .z01 too
std::vector<fs::path> archiveParts(const fs::path& f) {
  std::vector<fs::path> v{f}; std::string n = pstr(f.filename()), l = lower(n); size_t at = 0, len = 0; std::error_code e; if (partNo(l, &at, &len) == 1) { for (int k = 2; k < 1000; k++) { fs::path q = f.parent_path() / upath(n.substr(0, at) + fmt("%0*d", (int)len, k) + n.substr(at + len)); if (!fs::is_regular_file(q, e)) break; v.push_back(q); } return v; }
  if (extOf(f) == ".rar") for (int k = 0; k < 200; k++) { bool got = false; for (char c : {'r', 'R'}) { fs::path q = f.parent_path() / upath(stemOf(f) + fmt(".%c%02d", c + k / 100, k % 100)); if (fs::is_regular_file(q, e)) { v.push_back(q); got = true; break; } } if (!got) break; }
  return v;
}
bool insideOf(const fs::path& p, const fs::path& dir) { std::error_code e; auto a = fs::weakly_canonical(p, e), b = fs::weakly_canonical(dir, e); auto x = std::mismatch(b.begin(), b.end(), a.begin(), a.end()); return x.first == b.end(); }
bool sameFile(const fs::path& a, const fs::path& b) {
  std::error_code e; if (fs::file_size(a, e) != fs::file_size(b, e) || e) return false; std::ifstream x(a, std::ios::binary), y(b, std::ios::binary); std::vector<char> p(1 << 20), q(1 << 20);
  while (x && y) { x.read(p.data(), p.size()); y.read(q.data(), q.size()); if (x.gcount() != y.gcount() || !std::equal(p.begin(), p.begin() + x.gcount(), q.begin())) return false; } return true;
}
// ---- finding games
bool looseSet(const fs::path& p, GameSet& s) {
  std::error_code ec; s.files = {p}; s.bytes = 0; bool ok = true; if (extOf(p) == ".cue") for (auto& b : cueFiles(p)) { fs::path q = p.parent_path() / upath(b); if (q.parent_path() != p.parent_path() || !fs::is_regular_file(q, ec)) ok = false; else if (std::find(s.files.begin(), s.files.end(), q) == s.files.end()) s.files.push_back(q); }
  for (auto x : {".sav", ".png", ".jpg", ".jpeg"}) { fs::path q = p.parent_path() / upath(stemOf(p) + x); if (fs::is_regular_file(q, ec)) s.files.push_back(q); } for (auto& f : s.files) s.bytes += fs::file_size(f, ec); return ok;
}
void gatherGames(const fs::path& from, const std::vector<fs::path>& skip, const fs::path& bios, std::vector<GameSet>& sets, std::vector<std::string>& odd, std::vector<fs::path>* arcs) {
  std::vector<fs::path> found, inCue; std::error_code ec;
  for (fs::recursive_directory_iterator it(from, fs::directory_options::skip_permission_denied, ec), e; !ec && it != e; it.increment(ec)) {
    std::error_code e2; std::string n = pstr(it->path().filename()); if (it->is_directory(e2)) { bool no = it.depth() > 6 || n[0] == '.'; for (auto& s : skip) no |= fs::equivalent(it->path(), s, e2); if (no) it.disable_recursion_pending(); continue; }
    if (!it->is_regular_file(e2) || it->is_symlink(e2)) continue; if (laterPart(it->path())) continue; if (isArchive(it->path()) && needsUnpacking(it->path())) { if (arcs) arcs->push_back(it->path()); else odd.push_back(n); continue; }
    if (worthChecking(it->path())) { found.push_back(it->path()); if (extOf(it->path()) == ".cue") for (auto& b : cueFiles(it->path())) inCue.push_back(it->path().parent_path() / upath(b)); } else if (biosIn(it->path()).kind) found.push_back(it->path()); else if (looksLikeGame(it->path())) odd.push_back(n);
  }
  std::sort(found.begin(), found.end()); std::sort(inCue.begin(), inCue.end()); if (arcs) std::sort(arcs->begin(), arcs->end());
  for (auto& p : found) {
    if (std::binary_search(inCue.begin(), inCue.end(), p)) continue; Console c = detectFile(p).console; if (!consoleFolder(c)) { Bios b = biosIn(p); if (b.kind && !insideOf(p, bios)) { GameSet s; s.con = C_NONE; s.files = biosParts(b); for (auto& f : s.files) s.bytes += fs::file_size(f, ec); sets.push_back(s); continue; } if (b.kind) continue; if (looksLikeGame(p)) odd.push_back(pstr(p.filename())); continue; }
    GameSet s; s.con = c; if (!looseSet(p, s)) { odd.push_back(pstr(p.filename())); continue; } sets.push_back(s);
  }
}
// ---- the work itself, kept out of the way of a running game
static void gentle() {
#ifdef _WIN32
  SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_LOWEST);
#else
  setpriority(PRIO_PROCESS, (id_t)syscall(SYS_gettid), 15); syscall(SYS_ioprio_set, 1, 0, 2 << 13 | 7);      // and last in the queue for the disk
#endif
}
void Intake::start(std::vector<Arrival> v, const fs::path& b, bool rm) {
  finish(); base = b; tidy = rm; todo = std::move(v); count = (int)todo.size(); at = 0; done = total = 0; stop = false; over = false; current.clear(); on = true;
#ifndef _WIN32
  static bool loc = false; if (!loc) { loc = true; if (!setlocale(LC_CTYPE, "C.UTF-8")) setlocale(LC_CTYPE, "en_US.UTF-8"); }      // so names inside archives keep their accents
#endif
  th = std::thread([this] { gentle(); try { work(); } catch (const std::exception&) {} over = true; });
}
bool Intake::wait() { while (hold && !stop) std::this_thread::sleep_for(std::chrono::milliseconds(150)); return !stop; }
void Intake::work() {
  for (auto& a : todo) { if (!wait()) return; { std::lock_guard<std::mutex> l(m); current = pstr(a.files[0].filename()); } done = total = 0; Outcome o; try { o = one(a); } catch (const std::exception&) { o.bad = true; o.why = "Something went wrong with it"; } o.name = pstr(a.files[0].filename()); o.tag = a.tag; std::error_code e; fs::remove_all(base / "downloads" / ".unpacking", e); std::lock_guard<std::mutex> l(m); out.push_back(o); at++; }
}
struct Reader { archive* a = nullptr; ~Reader() { if (a) archive_read_free(a); }
  bool open(const std::vector<fs::path>& p) {
    a = archive_read_new(); archive_read_support_filter_none(a); archive_read_support_format_zip(a); archive_read_support_format_7zip(a); archive_read_support_format_rar(a); archive_read_support_format_rar5(a);
#ifdef _WIN32
    std::vector<std::wstring> w; for (auto& q : p) w.push_back(q.wstring()); std::vector<const wchar_t*> v; for (auto& q : w) v.push_back(q.c_str()); v.push_back(nullptr); return archive_read_open_filenames_w(a, v.data(), 1 << 18) == ARCHIVE_OK;
#else
    std::vector<std::string> w; for (auto& q : p) w.push_back(pstr(q)); std::vector<const char*> v; for (auto& q : w) v.push_back(q.c_str()); v.push_back(nullptr); return archive_read_open_filenames(a, v.data(), 1 << 18) == ARCHIVE_OK;
#endif
  } };
// Where a file inside goes: never outside the folder, whatever its name says
static bool safePath(archive_entry* e, fs::path& o) {
  std::string n;
#ifdef _WIN32
  if (auto w = archive_entry_pathname_w(e)) n = pstr(fs::path(w)); else
#endif
  if (auto u = archive_entry_pathname_utf8(e)) n = u; else if (auto c = archive_entry_pathname(e)) n = c; else return false;
  o.clear(); std::string part; auto add = [&] { while (!part.empty() && (part.back() == ' ' || part.back() == '.')) part.pop_back(); if (!part.empty() && part[0] != '.' && part != "__MACOSX") o /= upath(part); else if (!part.empty()) { part.clear(); return false; } part.clear(); return true; };
  int deep = 0; for (char c : n) { if (c == '/' || c == '\\') { if (!add() || ++deep > 12) return false; } else if ((unsigned char)c < 32 || strchr("<>:\"|?*", c)) part += '_'; else part += c; } return add() && !o.empty();
}
static bool wanted(const fs::path& p, long long sz) { std::string e = extOf(p); if (isArchive(p) || laterPart(p)) return true; for (auto x : {".sav", ".cue", ".bin"}) if (e == x) return true; return worthChecking(p, sz < 0 ? 0 : sz); }
static bool several(const fs::path& p) { Reader r; if (!r.open({p})) return false; archive_entry* e; int k, n = 0; fs::path q; while (n < 2 && ((k = archive_read_next_header(r.a, &e)) == ARCHIVE_OK || k == ARCHIVE_WARN)) if (archive_entry_filetype(e) == AE_IFREG && safePath(e, q) && extOf(q) != ".bin" && worthChecking(q, archive_entry_size_is_set(e) ? archive_entry_size(e) : 0)) n++; return n > 1; }
// A cartridge game can be played straight from its .zip, as long as it's the only one in there
bool needsUnpacking(const fs::path& p) { return isArchive(p) && (extOf(p) != ".zip" || (!consoleFolder(detectFile(p).console) && !biosIn(p).kind) || several(p)); }
bool Intake::unpack(const std::vector<fs::path>& parts, const fs::path& to, std::string& why, int depth) {
  auto trouble = [&](archive* a) { std::string s = a && archive_error_string(a) ? lower(archive_error_string(a)) : ""; if (s.find("encrypt") != s.npos || s.find("passphrase") != s.npos || s.find("password") != s.npos || (a && archive_format(a) > 0 && archive_read_has_encrypted_entries(a) > 0)) return std::string("It needs a password"); if (s.find("unsupported") != s.npos || s.find("not supported") != s.npos) return std::string("It was packed in a way that can't be opened here"); return std::string(parts.size() > 1 || partNo(lower(pstr(parts[0].filename()))) ? "It's damaged, or one of its parts is missing" : "It's damaged, or didn't finish downloading"); };
  u64 need = 0; int n = 0; { Reader r; if (!r.open(parts)) { why = trouble(r.a); return false; } archive_entry* e; int k; fs::path p; while ((k = archive_read_next_header(r.a, &e)) == ARCHIVE_OK || k == ARCHIVE_WARN) { if (!wait()) return false; if (archive_entry_filetype(e) != AE_IFREG || archive_entry_hardlink(e) || archive_entry_symlink(e) || !safePath(e, p)) continue; long long z = archive_entry_size_is_set(e) ? archive_entry_size(e) : -1; if (!wanted(p, z)) continue; if (archive_entry_is_encrypted(e)) { why = "It needs a password"; return false; } n++; if (z > 0) need += z; if (n > 5000) break; } if (k != ARCHIVE_EOF && n <= 5000) { why = trouble(r.a); return false; } }
  if (!n) { why = "There are no games in it that " "RetroBuddy knows"; return false; } std::error_code ec; fs::create_directories(to, ec); auto sp = fs::space(to, ec); const u64 spare = 300ull << 20; if (!ec && sp.available < need + spare) { why = "It needs " + size(need + spare) + " of free space and there's " + size(sp.available); return false; } total += need;
  Reader r; if (!r.open(parts)) { why = trouble(r.a); return false; } archive_entry* e; int k; fs::path p; u64 since = 0;
  while ((k = archive_read_next_header(r.a, &e)) == ARCHIVE_OK || k == ARCHIVE_WARN) {
    if (!wait()) return false; if (archive_entry_filetype(e) != AE_IFREG || archive_entry_hardlink(e) || archive_entry_symlink(e) || !safePath(e, p)) continue; long long z = archive_entry_size_is_set(e) ? archive_entry_size(e) : -1; if (!wanted(p, z)) continue;
    fs::path f = to / p; fs::create_directories(f.parent_path(), ec); if (fs::exists(f, ec)) continue; std::ofstream o(f, std::ios::binary); if (!o) { why = "A file couldn't be saved"; return false; } const void* b; size_t len; la_int64_t off; u64 wrote = 0; int q;
    while ((q = archive_read_data_block(r.a, &b, &len, &off)) == ARCHIVE_OK || q == ARCHIVE_WARN) { if (!wait()) return false; if (z >= 0 && (u64)off + len > (u64)z) { why = trouble(nullptr); return false; } if ((u64)off != wrote) o.seekp(off); o.write((const char*)b, len); wrote = off + len; done += len; since += len; if (!o) { why = "The disk may be full"; return false; } if (since > (64u << 20)) { since = 0; auto s2 = fs::space(to, ec); if (!ec && s2.available < (100ull << 20)) { why = "The disk is nearly full"; return false; } } }
    if (q != ARCHIVE_EOF) { why = trouble(r.a); return false; } if (z >= 0 && wrote < (u64)z) { why = trouble(nullptr); return false; } o.close(); if (o.fail()) { why = "The disk may be full"; return false; }
  }
  if (k != ARCHIVE_EOF) { why = trouble(r.a); return false; }
  if (depth < 2) {      // archives inside archives, as some come
    std::vector<fs::path> in; for (fs::recursive_directory_iterator it(to, ec), x; !ec && it != x; it.increment(ec)) if (it->is_regular_file(ec) && !laterPart(it->path()) && isArchive(it->path()) && needsUnpacking(it->path())) in.push_back(it->path()); int i = 0;
    for (auto& q : in) { auto ps = archiveParts(q); std::string w2; if (!unpack(ps, q.parent_path() / fmt("in%d", i++), w2, depth + 1)) { if (stop) return false; if (in.size() == 1 && n == (int)ps.size()) { why = w2; return false; } } for (auto& z : ps) fs::remove(z, ec); }
  }
  return true;
}
// Puts one game in its folder. All of it arrives, or none of it does.
bool Intake::place(const GameSet& s, bool move, Outcome& o) {
  std::error_code e; fs::path to = s.con ? base / "roms" / consoleFolder(s.con) : base / "bios"; fs::create_directories(to, e); bool clash = false; for (auto& f : s.files) clash |= fs::exists(to / f.filename(), e);
  if (clash && fs::exists(to / s.files[0].filename(), e) && sameFile(s.files[0], to / s.files[0].filename())) { o.dup++; return true; } std::string add; if (clash && extOf(s.files[0]) == ".cue") { o.why = "A different game with the same name is already installed"; return false; }
  for (int k = 2; clash && k < 100; k++) { add = fmt(" (%d)", k); clash = false; for (auto& f : s.files) clash |= fs::exists(to / upath(stemOf(f) + add + extOf(f)), e); }
  std::vector<fs::path> made; auto undo = [&](const char* w) { for (size_t i = 0; i < made.size(); i++) { if (fs::exists(s.files[i], e)) fs::remove(made[i], e); else fs::rename(made[i], s.files[i], e); } if (w) o.why = w; return false; };
  for (auto& f : s.files) {
    fs::path d = to / (add.empty() ? f.filename() : upath(stemOf(f) + add + pstr(f.filename()).substr(stemOf(f).size()))); e.clear(); if (move) { fs::rename(f, d, e); if (!e) { made.push_back(d); continue; } }
    fs::path t = d; t += ".part"; std::ifstream in(f, std::ios::binary); std::ofstream out2(t, std::ios::binary | std::ios::trunc); static thread_local std::vector<char> buf(1 << 20); if (!in || !out2) return undo("A file couldn't be opened"); while (in && out2) { if (!wait()) { out2.close(); fs::remove(t, e); return undo(nullptr); } in.read(buf.data(), buf.size()); if (in.gcount()) out2.write(buf.data(), in.gcount()); }
    bool eof = in.eof(); in.close(); out2.close(); e.clear(); if (!eof || out2.fail() || fs::file_size(t, e) != fs::file_size(f, e)) { fs::remove(t, e); return undo("The disk may be full"); } fs::rename(t, d, e); if (e) { fs::remove(t, e); return undo("A file couldn't be saved"); } made.push_back(d);
  }
  if (move) for (auto& f : s.files) fs::remove(f, e); if (o.first.empty() || (s.con && !o.con)) { o.first = pstr(made[0]); o.con = s.con; } if (s.con) o.ok++; else o.bios++; return true;
}
Outcome Intake::one(const Arrival& a) {
  Outcome o; std::vector<GameSet> sets; std::vector<std::string> odd; std::error_code e; const bool un = a.arc && needsUnpacking(a.files[0]); const fs::path box = base / "downloads" / ".unpacking" / "1";
  if (un) { fs::remove_all(box.parent_path(), e); if (!unpack(a.files, box, o.why, 0)) { o.bad = !stop; o.stopped = stop; return o; } gatherGames(box, {}, base / "bios", sets, odd, nullptr); if (sets.empty()) { o.bad = true; o.why = odd.empty() ? "There are no games in it that RetroBuddy knows" : "It wasn't recognised as a game: " + odd[0]; return o; } }
  else { GameSet s; s.con = detectFile(a.files[0]).console; if (!consoleFolder(s.con)) { Bios b = biosIn(a.files[0]); if (!b.kind) { o.bad = true; o.why = "It wasn't recognised as a game"; return o; } s.con = C_NONE; s.files = biosParts(b); } else if (!looseSet(a.files[0], s)) { o.bad = true; o.why = "Part of it is missing: a .cue file needs the files it names beside it"; return o; } sets.push_back(s); }
  for (auto& s : sets) { if (!place(s, un || tidy, o)) { if (stop) { o.stopped = true; return o; } o.bad = true; } }
  if (!o.bad && tidy) for (auto& f : un ? a.files : sets[0].files) fs::remove(f, e); return o;
}
// Everything in a .zip, as it is, with its permissions. For the browser part, which is checked against its fingerprint first.
bool unpackAll(const fs::path& zip, const fs::path& to, const std::atomic<bool>& stop, std::atomic<u64>& done) {
  Reader r; if (!r.open({zip})) return false; archive_entry* e; int k; fs::path p; std::error_code ec; fs::create_directories(to, ec);
  while ((k = archive_read_next_header(r.a, &e)) == ARCHIVE_OK || k == ARCHIVE_WARN) { if (stop) return false; if (archive_entry_filetype(e) != AE_IFREG) continue; if (!safePath(e, p)) continue; fs::path f = to / p; fs::create_directories(f.parent_path(), ec); std::ofstream o(f, std::ios::binary); const void* b; size_t n; la_int64_t off; int q; while ((q = archive_read_data_block(r.a, &b, &n, &off)) == ARCHIVE_OK) { if (stop) return false; o.seekp(off); o.write((const char*)b, n); done += n; if (!o) return false; } o.close(); if (q != ARCHIVE_EOF || o.fail()) return false; if (archive_entry_perm(e) & 0100) fs::permissions(f, fs::perms::owner_exec | fs::perms::group_exec | fs::perms::others_exec, fs::perm_options::add, ec); }
  return k == ARCHIVE_EOF;
}
