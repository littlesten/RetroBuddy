#include "steam.h"
#include "miniz.h"
#include <cstring>
static bool same(const std::string& a, const char* b) { return lower(a) == lower(b); }
const Vdf* Vdf::get(const char* k) const { for (auto& c : kids) if (same(c.key, k)) return &c; return nullptr; }
Vdf& Vdf::set(const char* k, u8 t) { for (auto& c : kids) if (same(c.key, k)) { if (c.type != t) { c.type = t; c.str.clear(); c.raw.clear(); c.kids.clear(); } return c; } Vdf v; v.key = k; v.type = t; kids.push_back(v); return kids.back(); }
static bool rd(const std::vector<u8>& d, size_t& p, Vdf& out, int depth) {
  auto str = [&](std::string& s) { size_t e = p; while (e < d.size() && d[e]) e++; if (e >= d.size()) return false; s.assign((const char*)&d[p], e - p); p = e + 1; return true; };
  if (depth > 16) return false;
  for (;;) {
    if (p >= d.size()) return false; u8 t = d[p++]; if (t == 8) return true; Vdf v; v.type = t; if (!str(v.key)) return false;
    if (t == 0) { if (!rd(d, p, v, depth + 1)) return false; } else if (t == 1) { if (!str(v.str)) return false; } else { size_t n = t == 2 || t == 3 || t == 4 || t == 6 ? 4 : t == 7 || t == 10 ? 8 : 0; if (!n || p + n > d.size()) return false; v.raw.assign(d.begin() + p, d.begin() + p + n); p += n; }
    out.kids.push_back(std::move(v));
  }
}
bool vdfRead(const std::vector<u8>& d, Vdf& r) { size_t p = 0; r = Vdf(); return rd(d, p, r, 0) && p == d.size(); }
static void wr(const Vdf& v, std::vector<u8>& o) { for (auto& c : v.kids) { o.push_back(c.type); o.insert(o.end(), c.key.begin(), c.key.end()); o.push_back(0); if (c.type == 0) wr(c, o); else if (c.type == 1) { o.insert(o.end(), c.str.begin(), c.str.end()); o.push_back(0); } else o.insert(o.end(), c.raw.begin(), c.raw.end()); } o.push_back(8); }
std::vector<u8> vdfWrite(const Vdf& r) { std::vector<u8> o; wr(r, o); return o; }
static void num(Vdf& v, u32 n) { v.raw = {(u8)n, (u8)(n >> 8), (u8)(n >> 16), (u8)(n >> 24)}; }
static u32 num(const Vdf* v) { return v && v->type == 2 && v->raw.size() == 4 ? v->raw[0] | v->raw[1] << 8 | v->raw[2] << 16 | (u32)v->raw[3] << 24 : 0; }
static bool ours(const Vdf& g) { auto e = g.get("Exe"); if (g.type || !e) return false; std::string x = e->str; while (!x.empty() && (x.back() == '"' || x.back() == ' ')) x.pop_back(); size_t s = x.rfind('/'); return (s == x.npos ? x : x.substr(s + 1)) == "retrobuddy"; }
static bool readList(const fs::path& f, Vdf& root, std::string& why) {
  std::error_code e; std::vector<u8> d; if (!fs::exists(f, e)) { root = Vdf(); root.set("shortcuts", 0); return true; }
  if (!readFile(f, d)) { why = "Steam's list of games couldn't be read."; return false; }
  if (d.empty()) { root = Vdf(); root.set("shortcuts", 0); return true; }
  // only touch a list we fully understand: it must come out byte for byte the same when written back
  if (!vdfRead(d, root) || vdfWrite(root) != d || !root.get("shortcuts") || root.get("shortcuts")->type) { why = "Steam's list of games is in a form this version doesn't recognise, so it was left alone."; return false; } return true;
}
static bool writeList(const fs::path& f, const Vdf& root) { std::error_code e; auto o = vdfWrite(root); fs::create_directories(f.parent_path(), e); if (fs::exists(f, e)) { fs::path b = f; b += ".retrobuddy-backup"; e.clear(); fs::copy_file(f, b, fs::copy_options::overwrite_existing, e); if (e) return false; } return writeFile(f, o.data(), o.size()); }
bool steamHas(const fs::path& a) { Vdf r; std::string w; if (!readList(a / "config/shortcuts.vdf", r, w)) return false; for (auto& g : r.get("shortcuts")->kids) if (ours(g)) return true; return false; }
std::vector<fs::path> steamAccounts(const fs::path& steam) {
  std::vector<fs::path> v; std::error_code e; std::string recent, id; for (auto& l : readLines(steam / "config/loginusers.vdf")) { auto q = split(l, '"'); if (q.size() == 3 && q[1].size() == 17 && isdigit((unsigned char)q[1][0])) id = q[1]; if (q.size() >= 5 && same(q[1], "MostRecent") && q[3] == "1") recent = id; }
  std::string want = recent.empty() ? "" : std::to_string(strtoull(recent.c_str(), nullptr, 10) - 76561197960265728ull); fs::path newest; fs::file_time_type nt{};
  for (fs::directory_iterator it(steam / "userdata", e), z; !e && it != z; it.increment(e)) { std::string n = pstr(it->path().filename()); std::error_code q; if (n.empty() || n == "0" || n.find_first_not_of("0123456789") != n.npos || !it->is_directory(q)) continue; bool take = n == want || steamHas(it->path()); if (take) v.push_back(it->path()); auto t = fs::last_write_time(it->path() / "config/localconfig.vdf", q); if (!q && (newest.empty() || t > nt)) { newest = it->path(); nt = t; } }
  if (v.empty() && !newest.empty()) v.push_back(newest); return v;
}
static const char* PICS[][2] = {{"portrait.png", "p"}, {"wide.png", ""}, {"hero.png", "_hero"}, {"logo.png", "_logo"}, {"icon.png", "_icon"}};
static u32 crcOf(const fs::path& f) { std::vector<u8> d; return readFile(f, d) ? (u32)mz_crc32(MZ_CRC32_INIT, d.data(), d.size()) : 0; }
static std::vector<std::string> marks(const fs::path& rec) { return readLines(rec); }
SteamResult steamAdd(const fs::path& acc, const std::string& name, const fs::path& exe, const fs::path& icon, const fs::path& pics, const fs::path& rec, bool dry) {
  SteamResult r; fs::path f = acc / "config/shortcuts.vdf"; Vdf root; if (!readList(f, root, r.why)) return r; Vdf* list = nullptr; for (auto& c : root.kids) if (same(c.key, "shortcuts")) list = &c;
  std::string x = "\"" + pstr(exe) + "\"", dir = "\"" + pstr(exe.parent_path()) + "\""; auto before = vdfWrite(root); std::vector<u32> ids; auto str = [](Vdf& g, const char* k, const std::string& v) { g.set(k, 1).str = v; };
  for (auto& g : list->kids) if (ours(g)) { str(g, "Exe", x); str(g, "StartDir", dir); str(g, "icon", pstr(icon)); u32 id = num(g.get("appid")); if (!id) { std::string s = x + name; id = (u32)mz_crc32(MZ_CRC32_INIT, (const u8*)s.data(), s.size()) | 0x80000000u; num(g.set("appid", 2), id); } ids.push_back(id); }
  if (ids.empty()) {
    std::string s = x + name; u32 id = (u32)mz_crc32(MZ_CRC32_INIT, (const u8*)s.data(), s.size()) | 0x80000000u; for (bool c = true; c;) { c = false; for (auto& g : list->kids) if (num(g.get("appid")) == id) { id++; c = true; } }
    Vdf g; g.key = std::to_string(list->kids.size()); num(g.set("appid", 2), id); str(g, "AppName", name); str(g, "Exe", x); str(g, "StartDir", dir); str(g, "icon", pstr(icon)); str(g, "ShortcutPath", ""); str(g, "LaunchOptions", "");
    num(g.set("IsHidden", 2), 0); num(g.set("AllowDesktopConfig", 2), 1); num(g.set("AllowOverlay", 2), 1); num(g.set("OpenVR", 2), 0); num(g.set("Devkit", 2), 0); str(g, "DevkitGameID", ""); num(g.set("DevkitOverrideAppID", 2), 0); num(g.set("LastPlayTime", 2), 0); str(g, "FlatpakAppID", ""); g.set("tags", 0); list->kids.push_back(g); ids.push_back(id);
  }
  if (vdfWrite(root) != before) { if (!dry && !writeList(f, root)) { r.why = "Steam's list of games couldn't be saved."; return r; } r.changed = true; }
  // pictures: fill empty places and refresh our own, but never replace one the person chose
  std::error_code e; fs::path grid = acc / "config/grid"; if (!dry) fs::create_directories(grid, e); auto mk = marks(rec); auto mine = [&](const fs::path& p) { std::string m = pstr(p) + "\t" + fmt("%08X", crcOf(p)); return std::find(mk.begin(), mk.end(), m) != mk.end(); };
  for (u32 id : ids) for (auto& p : PICS) {
    std::string b = std::to_string(id) + p[1]; fs::path to = grid / (b + ".png"); bool taken = false; for (auto x2 : {".png", ".jpg", ".jpeg"}) { fs::path q = grid / (b + x2); if (fs::exists(q, e) && !mine(q)) taken = true; } u32 c = crcOf(pics / p[0]); if (taken || !c) continue;
    if (crcOf(to) != c) { e.clear(); if (!dry) fs::copy_file(pics / p[0], to, fs::copy_options::overwrite_existing, e); if (e) { r.why = "The pictures couldn't be copied into Steam."; return r; } r.changed = true; }
    std::string pre = pstr(to) + "\t"; mk.erase(std::remove_if(mk.begin(), mk.end(), [&](const std::string& m) { return m.rfind(pre, 0) == 0; }), mk.end()); mk.push_back(pre + fmt("%08X", c));
    if (!dry && !strcmp(p[1], "_logo")) { fs::path j = grid / (std::to_string(id) + ".json"); if (!fs::exists(j, e)) { std::string s = "{\"nVersion\":1,\"logoPosition\":{\"pinnedPosition\":\"BottomLeft\",\"nWidthPct\":38,\"nHeightPct\":45}}"; writeFile(j, s.data(), s.size()); r.changed = true; mk.push_back(pstr(j) + "\t" + fmt("%08X", crcOf(j))); } }
  }
  std::string o; for (auto& m : mk) o += m + "\n"; if (!dry) writeFile(rec, o.data(), o.size()); r.gameId = (u64)ids[0] << 32 | 0x02000000ull; r.ok = true; return r;
}
SteamResult steamRemove(const fs::path& acc, const fs::path& rec) {
  SteamResult r; fs::path f = acc / "config/shortcuts.vdf"; Vdf root; if (!readList(f, root, r.why)) return r; std::error_code e;
  for (auto& c : root.kids) if (same(c.key, "shortcuts")) { size_t n = c.kids.size(); c.kids.erase(std::remove_if(c.kids.begin(), c.kids.end(), ours), c.kids.end()); if (c.kids.size() != n) { for (size_t i = 0; i < c.kids.size(); i++) c.kids[i].key = std::to_string(i); r.changed = true; } }
  if (r.changed && !writeList(f, root)) { r.why = "Steam's list of games couldn't be saved."; return r; }
  std::string pre = pstr(acc) + "/", keep; for (auto& m : marks(rec)) { auto q = split(m, '\t'); if (q.size() == 2 && q[0].rfind(pre, 0) == 0) { if (fmt("%08X", crcOf(q[0])) == q[1]) fs::remove(q[0], e); } else keep += m + "\n"; } if (keep.empty()) fs::remove(rec, e); else writeFile(rec, keep.data(), keep.size()); r.ok = true; return r;
}
