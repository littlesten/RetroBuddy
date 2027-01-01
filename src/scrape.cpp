#include "scrape.h"
#include "miniz.h"
#include <chrono>
u32* loadPicture(const fs::path& p, int max, int& w, int& h);
// ---- names
static int nextChar(const std::string& s, size_t& i) { u8 c = s[i]; int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4, u = n == 1 ? c : c & (0xFF >> (n + 1)); for (int k = 1; k < n && i + k < s.size(); k++) u = u << 6 | (s[i + k] & 63); i += n; return u; }
static const char* plainLetter(int u) {      // letters with accents, as the letter underneath
  static const struct { int a, b; const char* t; } T[] = {{0xC0, 0xC5, "a"}, {0xC6, 0xC6, "ae"}, {0xC7, 0xC7, "c"}, {0xC8, 0xCB, "e"}, {0xCC, 0xCF, "i"}, {0xD1, 0xD1, "n"}, {0xD2, 0xD6, "o"}, {0xD8, 0xD8, "o"}, {0xD9, 0xDC, "u"}, {0xDD, 0xDD, "y"}, {0xDF, 0xDF, "ss"}, {0x100, 0x105, "a"}, {0x112, 0x11B, "e"}, {0x128, 0x131, "i"}, {0x14C, 0x151, "o"}, {0x160, 0x161, "s"}, {0x168, 0x173, "u"}, {0x17D, 0x17E, "z"}};
  if (u >= 0xE0 && u <= 0xFE && u != 0xF7) u -= 32; for (auto& t : T) if (u >= t.a && u <= t.b) return t.t; return nullptr;
}
static std::string beforeTags(const std::string& s) { size_t a = std::min(s.find(" ("), s.find(" [")); return a == s.npos || a == 0 ? s : s.substr(0, a); }
std::vector<std::string> nameWords(const std::string& in) {
  std::string s = beforeTags(in); std::vector<std::string> v(1);
  for (size_t i = 0; i < s.size();) { int u = nextChar(s, i); if (u < 128 && isalnum(u)) v.back() += (char)tolower(u); else if (u == '\'' || u == 0x2019 || u == '.') continue; else if (u == '&') { v.push_back("and"); v.emplace_back(); } else if (auto p = plainLetter(u)) v.back() += p; else if (u > 0x2FFF) v.back() += fmt("u%x", u); else v.emplace_back(); }
  std::vector<std::string> o; static const std::map<std::string, std::string> R{{"ii", "2"}, {"iii", "3"}, {"iv", "4"}, {"vi", "6"}, {"vii", "7"}, {"viii", "8"}, {"ix", "9"}}; for (auto& w : v) { if (w.empty() || w == "the" || w == "a" || w == "an") continue; auto r = R.find(w); o.push_back(r == R.end() ? w : r->second); } return o;
}
static std::string joined(const std::vector<std::string>& v) { std::string o; for (auto& w : v) o += (o.empty() ? "" : " ") + w; return o; }
std::string shortTitle(const std::string& n) {
  std::string s = beforeTags(n); for (const char* a : {", The", ", A", ", An"}) { size_t k = s.find(a), e = k + strlen(a); if (k != s.npos && (e == s.size() || s.compare(e, 3, " - ") == 0)) { s.erase(k, strlen(a)); s = std::string(a + 2) + " " + s; break; } }
  size_t d = s.find(" - "); if (d != s.npos) s.replace(d, 3, ": "); return s;
}
// ---- the lists of known games
static std::string quoted(const std::string& l, size_t from) { size_t a = l.find('"', from), b = a == l.npos ? a : l.find('"', a + 1); return b == l.npos ? "" : l.substr(a + 1, b - a - 1); }
static u32 crcIn(const std::string& l) { size_t k = l.find(" crc "); return k == l.npos ? 0 : (u32)strtoul(l.c_str() + k + 5, nullptr, 16); }
bool GameList::read(const fs::path& f) {
  std::string name; for (auto& l : readLines(f)) { if (l.rfind("\tname \"", 0) == 0) name = quoted(l, 0); else if (l.rfind("\trom (", 0) == 0 && !name.empty()) { u32 c = crcIn(l); if (!recs.empty() && recs.back().name == name) { if (c) byCrc.emplace(c, (int)recs.size() - 1); continue; } recs.push_back({name, c}); if (c) byCrc.emplace(c, (int)recs.size() - 1); byTitle[joined(nameWords(name))].push_back((int)recs.size() - 1); } } return !recs.empty();
}
void GameList::readField(const fs::path& f, const char* field, std::map<u32, std::string>& to) {
  std::string v, k = std::string("\t") + field + " \""; for (auto& l : readLines(f)) { if (l.rfind(k, 0) == 0) v = quoted(l, 0); else if (l.rfind("\trom (", 0) == 0) { u32 c = crcIn(l); if (c && !v.empty() && v.find('?') == v.npos) to.emplace(c, v); v.clear(); } }
}
static int regionRank(const std::string& name, const std::string& file) {      // lower is better: the region in the file's own name first, then Europe, USA, elsewhere; unfinished versions last
  int r = 40; auto has = [&](const std::string& s, const char* t) { return lower(s).find(t) != std::string::npos; }; static const char* R[] = {"europe", "usa", "world", "japan"}; for (int i = 0; i < 4; i++) if (has(name, R[i])) { r = std::min(r, 10 + i); if (has(file, R[i]) || (i == 0 && has(file, "(e)")) || (i == 1 && has(file, "(u)")) || (i == 3 && has(file, "(j)"))) r = 0; }
  for (auto t : {"(beta", "(proto", "(demo", "(sample", "(pirate", "(aftermarket", "(debug", "virtual console"}) if (has(name, t) && !has(file, t)) r += 50; return r;
}
static std::vector<std::string> sameTitle(const std::vector<GameList*>& l, const std::string& title, const std::string& file) {
  std::vector<std::string> v; for (auto* g : l) { auto i = g->byTitle.find(title); if (i != g->byTitle.end()) for (int k : i->second) if (std::find(v.begin(), v.end(), g->recs[k].name) == v.end()) v.push_back(g->recs[k].name); } std::stable_sort(v.begin(), v.end(), [&](const std::string& a, const std::string& b) { return regionRank(a, file) < regionRank(b, file); }); return v;
}
// Finds a game by name. "sure" is set when only one can be meant; otherwise up to five likely ones come back.
std::vector<std::string> closest(const std::vector<GameList*>& l, const std::string& name, std::string& sure) {
  sure.clear(); auto w = nameWords(name); if (w.empty()) return {}; auto same = sameTitle(l, joined(w), name); if (!same.empty()) { sure = same[0]; return {}; }
  std::set<std::string> want(w.begin(), w.end()); struct Hit { double score; bool all, abroad; std::string title; }; int starts = 0; std::string startsWith, lead = joined(w) + " "; std::vector<Hit> h; std::set<std::string> seen;
  for (auto* g : l) for (auto& t : g->byTitle) { if (!seen.insert(t.first).second) continue; auto q = split(t.first, ' '); std::set<std::string> has(q.begin(), q.end()); int both = 0; size_t len = 0; for (auto& x : want) if (has.count(x)) { both++; len = std::max(len, x.size()); } if (!both || (double)both / want.size() < .6 || len < 3) continue; int rank = 99; for (int k : t.second) rank = std::min(rank, regionRank(g->recs[k].name, "")); if (rank > 60) continue; bool abroad = rank > 12; if (!abroad && t.first.rfind(lead, 0) == 0) { starts++; startsWith = t.first; } h.push_back({(double)both / (want.size() + has.size() - both), both == (int)want.size(), abroad, t.first}); }
  if (starts == 1 && want.size() >= 2) { sure = sameTitle(l, startsWith, name)[0]; return {}; }      // "Super Mario Land 2" can only be "Super Mario Land 2 - 6 Golden Coins"
  std::stable_sort(h.begin(), h.end(), [](const Hit& a, const Hit& b) { return a.all != b.all ? a.all : a.abroad != b.abroad ? b.abroad : a.score > b.score; }); int alls = 0; for (auto& x : h) alls += x.all; if (alls == 1 && want.size() >= 2) { sure = sameTitle(l, h[0].title, name)[0]; return {}; }
  std::vector<std::string> o; for (size_t i = 0; i < h.size() && i < 5; i++) o.push_back(sameTitle(l, h[i].title, name)[0]); return o;
}
// ---- Wikipedia
namespace { struct Json {      // just enough to read a reply
  const std::string& s; size_t i = 0; bool bad = false; int depth = 0; explicit Json(const std::string& t) : s(t) {}
  void ws() { while (i < s.size() && strchr(" \t\r\n", s[i])) i++; } bool is(char c) { ws(); if (i < s.size() && s[i] == c) { i++; return true; } return false; }
  void utf(std::string& o, u32 u) { if (u < 0x80) o += (char)u; else if (u < 0x800) { o += (char)(0xC0 | u >> 6); o += (char)(0x80 | (u & 63)); } else if (u < 0x10000) { o += (char)(0xE0 | u >> 12); o += (char)(0x80 | (u >> 6 & 63)); o += (char)(0x80 | (u & 63)); } else { o += (char)(0xF0 | u >> 18); o += (char)(0x80 | (u >> 12 & 63)); o += (char)(0x80 | (u >> 6 & 63)); o += (char)(0x80 | (u & 63)); } }
  u32 hex() { u32 v = 0; for (int k = 0; k < 4; k++, i++) { char c = i < s.size() ? s[i] : 0; if (!isxdigit((u8)c)) { bad = true; return 0; } v = v * 16 + (c <= '9' ? c - '0' : (c | 32) - 'a' + 10); } return v; }
  std::string str() { std::string o; if (!is('"')) { bad = true; return o; } while (i < s.size() && s[i] != '"') { char c = s[i++]; if (c != '\\') { o += c; continue; } if (i >= s.size()) break; c = s[i++]; if (c == 'n') o += '\n'; else if (c == 't') o += ' '; else if (c == 'r' || c == 'b' || c == 'f') {} else if (c == 'u') { u32 u = hex(); if (u >= 0xD800 && u < 0xDC00 && i + 1 < s.size() && s[i] == '\\' && s[i + 1] == 'u') { i += 2; u32 v = hex(); u = 0x10000 + ((u - 0xD800) << 10) + (v - 0xDC00); } if (u < 0x110000) utf(o, u); if (bad) return o; } else o += c; } if (i >= s.size()) bad = true; else i++; return o; }
  template <class F> void object(F f) { if (!is('{')) { skip(); return; } if (is('}')) return; do { std::string k = str(); if (bad || !is(':')) { bad = true; return; } f(k); } while (!bad && is(',')); if (!is('}')) bad = true; }
  template <class F> void array(F f) { if (!is('[')) { skip(); return; } if (is(']')) return; do f(); while (!bad && is(',')); if (!is(']')) bad = true; }
  void skip() { ws(); if (bad || i >= s.size() || ++depth > 60) { bad = true; return; } if (s[i] == '"') str(); else if (s[i] == '{') object([&](const std::string&) { skip(); }); else if (s[i] == '[') array([&] { skip(); }); else { size_t b = i; while (i < s.size() && !strchr(",]} \n\r\t", s[i])) i++; if (i == b) bad = true; } depth--; }
  std::string text() { ws(); if (i < s.size() && s[i] == '"') return str(); size_t b = i; skip(); return s.substr(b, i - b); }
}; }
bool readWiki(const std::string& s, std::vector<WikiPage>& out) {
  Json j(s); bool seen = false; std::vector<std::pair<int, WikiPage>> v; j.object([&](const std::string& k) { if (k == "error") seen = false; if (k == "batchcomplete" || k == "query") seen = true; if (k != "query") { j.skip(); return; } j.object([&](const std::string& q) { if (q != "pages") { j.skip(); return; } j.array([&] { WikiPage p; int at = 99; j.object([&](const std::string& f) { if (f == "title") p.title = j.text(); else if (f == "extract") p.text = j.text(); else if (f == "index") at = atoi(j.text().c_str()); else j.skip(); }); if (!p.title.empty()) v.push_back({at, p}); }); }); });
  if (j.bad || !seen) return false; std::stable_sort(v.begin(), v.end(), [](const std::pair<int, WikiPage>& a, const std::pair<int, WikiPage>& b) { return a.first < b.first; }); for (auto& p : v) out.push_back(p.second); return true;
}
static bool isNumber(const std::string& w) { return !w.empty() && std::all_of(w.begin(), w.end(), [](char c) { return isdigit((u8)c); }); }
int pickWiki(const std::vector<WikiPage>& pages, const std::string& title, int con) {
  static const std::set<std::string> FILL{"version", "edition", "special", "of", "and", "game", "in", "to", "for"}; auto core = [&](const std::string& t) { std::set<std::string> s; for (auto& w : nameWords(t)) if (!FILL.count(w)) s.insert(w); return s; }; auto G = core(title); std::string gj = joined(nameWords(title)); int best = -1; double top = 0;
  for (int i = 0; i < (int)pages.size(); i++) {
    const WikiPage& p = pages[i]; std::string l = lower(p.text), head = l.substr(0, 420), tag = p.title.find(" (") == p.title.npos ? "" : lower(p.title.substr(p.title.find(" ("))); if (head.find("game") == head.npos) continue; bool other = false; for (auto t : {"film", "soundtrack", "album", "novel", "series", "comic", "manga", "song", "character", "franchise", "company"}) other |= tag.find(t) != tag.npos; if (other || head.find("may refer to") != head.npos) continue;
    std::string first = l.substr(0, std::min(l.find(". "), (size_t)330)); size_t is = first.find(" is a"); if (is != first.npos) { std::string what = first.substr(is + 5, 110); for (auto t : {" developed", " created", " published", " by ", " in the ", " of the ", ","}) what = what.substr(0, what.find(t)); bool no = false; for (auto t : {"series", "franchise", " list", "console", "character", "compilation film"}) no |= what.find(t) != what.npos; if (no) continue; }
    auto A = core(p.title); if (A.empty()) continue; int both = 0; bool nums = true; for (auto& w : A) { if (G.count(w)) both++; else if (isNumber(w)) nums = false; } for (auto& w : G) if (isNumber(w) && !A.count(w)) nums = false; double s = 0;
    if (joined(nameWords(p.title)) == gj || A == G) s = 100; else if (nums && both == (int)A.size() && (double)both / G.size() >= .6 && both >= 2) s = 40 + 40.0 * both / G.size(); else if (nums && both == (int)G.size() && G.size() >= 2 && lower(p.title).find(" and ") != std::string::npos) s = 60; else continue;
    static const std::map<int, std::vector<const char*>> C{{C_GB, {"game boy"}}, {C_GBC, {"game boy"}}, {C_GBA, {"game boy advance"}}, {C_MD, {"mega drive", "genesis"}}, {C_N64, {"nintendo 64"}}, {C_PS1, {"playstation"}}, {C_PS2, {"playstation 2"}}, {C_GC, {"gamecube"}}, {C_XBOX, {"xbox"}}, {C_NDS, {"nintendo ds"}}, {C_PSP, {"playstation portable", "psp"}}, {C_WII, {"wii"}}, {C_SWITCH, {"switch"}}}; auto c = C.find(con); if (c != C.end()) for (auto n : c->second) if (l.find(n) != l.npos) { s += 25; if (tag.find(n) != tag.npos) s += 10; break; }
    if (s > top) { top = s; best = i; }
  } return best;
}
std::string tidyText(const std::string& in, size_t max) {
  // Take out bracketed pronunciations and other scripts the app's font can't show, then tidy the gaps they leave
  std::string o; std::vector<size_t> open; std::vector<bool> odd; for (size_t i = 0; i < in.size();) { int u = nextChar(in, i); if (u == '(') { open.push_back(o.size()); odd.push_back(false); o += '('; continue; } if (u == ')' && !open.empty()) { size_t a = open.back(); bool x = odd.back(); open.pop_back(); odd.pop_back(); std::string body = o.substr(a + 1); bool blank = body.find_first_not_of(" ,;:") == body.npos; if (x || blank) { o.resize(a); while (!o.empty() && o.back() == ' ') o.pop_back(); } else o += ')'; continue; }
    if (u == 0x201C || u == 0x201D) u = '"'; if (u == 0xA0 || u == 0x2009 || u == 0x202F || u == '\t' || u == '\r') u = ' '; if (u < 128) { o += (char)u; continue; } if (u < 0x100) { o += (char)(0xC0 | u >> 6); o += (char)(0x80 | (u & 63)); continue; } if (u == 0x2013 || u == 0x2014) { o += "\xE2\x80\x93"; continue; } if (u == 0x2019 || u == 0x2018) { o += "\xE2\x80\x99"; continue; } if (u == 0x2026) { o += "\xE2\x80\xA6"; continue; } if (auto p = plainLetter(u)) { o += p; continue; } if (u > 0x24F && !odd.empty()) odd.back() = true; }
  std::string t; bool para = false; for (char c : o) { if (c == '\n') { para = !t.empty(); continue; } if (para) { while (!t.empty() && t.back() == ' ') t.pop_back(); t += '\n'; para = false; } if (c == ' ' && (t.empty() || t.back() == ' ' || t.back() == '\n')) continue; if ((c == ',' || c == '.') && !t.empty() && t.back() == ' ') t.pop_back(); t += c; } while (!t.empty() && (t.back() == ' ' || t.back() == '\n')) t.pop_back();
  if (t.size() <= max) return t; size_t e = t.npos; for (size_t i = max / 3; i < max; i++) if (t[i] == '\n' || (t[i] == '.' && (t[i + 1] == ' ' || t[i + 1] == '\n') && t[i - 1] != '.' && !(isupper((u8)t[i - 1]) && !isalnum((u8)t[i - 2])))) e = t[i] == '\n' ? i : i + 1; if (e == t.npos) { e = t.rfind(' ', max); if (e == t.npos) e = max; } return t.substr(0, e);
}
// ---- the work itself, done away from the screen
static const std::map<int, std::vector<const char*>> LISTS{{C_GB, {"no-intro/Nintendo - Game Boy", "no-intro/Nintendo - Game Boy Color"}}, {C_GBC, {"no-intro/Nintendo - Game Boy Color", "no-intro/Nintendo - Game Boy"}}, {C_GBA, {"no-intro/Nintendo - Game Boy Advance"}}, {C_MD, {"no-intro/Sega - Mega Drive - Genesis"}}, {C_N64, {"no-intro/Nintendo - Nintendo 64"}}, {C_PS1, {"redump/Sony - PlayStation"}}, {C_PS2, {"redump/Sony - PlayStation 2"}}, {C_GC, {"redump/Nintendo - GameCube"}}, {C_XBOX, {"redump/Microsoft - Xbox"}}, {C_NDS, {"no-intro/Nintendo - Nintendo DS"}}, {C_PSP, {"redump/Sony - PlayStation Portable", "no-intro/Sony - PlayStation Portable"}}, {C_WII, {"redump/Nintendo - Wii"}}};
static std::string dbUrl() {
#ifdef RB_TEST
  if (auto u = getenv("RB_DB")) return u;
#endif
  return "https://raw.githubusercontent.com/libretro/libretro-database/master/metadat/"; }
static std::string artUrl() {
#ifdef RB_TEST
  if (auto u = getenv("RB_ART")) return u;
#endif
  return "https://thumbnails.libretro.com/"; }
static std::string wikiUrl() {
#ifdef RB_TEST
  if (auto u = getenv("RB_WIKI")) return u;
#endif
  return "https://en.wikipedia.org/w/api.php"; }
NetReply Scraper::get(const std::string& u, const fs::path& to) { NetReply r = fetch(u, to, stop, &noCurl); if (r.dead() && !stop && !noCurl) { std::this_thread::sleep_for(std::chrono::milliseconds(400)); r = fetch(u, to, stop, &noCurl); } return r; }
bool Scraper::lists(int con, std::vector<GameList*>& o) {
  auto it = LISTS.find(con); if (it == LISTS.end()) return true; bool ok = true; std::error_code e;
  for (std::string n : it->second) {
    auto& g = cache[n]; if (g) { o.push_back(g.get()); continue; } if (failed.count(n)) { ok = false; continue; } std::string sys = n.substr(n.find('/') + 1); bool have = false; auto l = std::make_unique<GameList>();
    for (const char* part : {"", "releaseyear", "developer", "genre"}) {      // kept for a month, so most updates only fetch covers and descriptions
      if (stop) return false; std::string d = *part ? part : n.substr(0, n.find('/')); if (*part && n[0] == 'r') break; fs::path f = dir / upath(d + " - " + sys + ".dat"), t = f; t += ".new"; auto age = fs::file_time_type::clock::now() - fs::last_write_time(f, e); bool old = e || age > std::chrono::hours(24 * 30);
      if (old) { say(current, "Fetching the list of " + sys + " games"); NetReply r = get(dbUrl() + d + "/" + urlPart(sys) + ".dat", t); if (r.ok()) { GameList test; std::map<u32, std::string> m2; if (*part) GameList::readField(t, part, m2); if (*part ? !m2.empty() : test.read(t)) fs::rename(t, f, e); fs::remove(t, e); } }
      if (!*part) have = l->read(f); else GameList::readField(f, part, !strcmp(part, "genre") ? l->genre : !strcmp(part, "developer") ? l->dev : l->year);
    }
    if (!have) { failed.insert(n); ok = false; continue; } g = std::move(l); o.push_back(g.get());
  } return ok;
}
static std::string pictureKind(const fs::path& f) { std::vector<u8> d; if (!readFile(f, d, 12u << 20) || d.size() < 200) return ""; std::string x = !memcmp(d.data(), "\x89PNG", 4) ? ".png" : d[0] == 0xFF && d[1] == 0xD8 ? ".jpg" : ""; if (x.empty()) return ""; int w, h; u32* p = loadPicture(f, 32, w, h); if (!p) return ""; delete[] p; return x; }
bool Scraper::cover(const ScrapeWant& w, const std::vector<GameList*>& l, const std::string& official, bool& sure) {
  std::string title = joined(nameWords(official)); std::vector<std::string> names{official}; for (auto& n : sameTitle(l, title, w.path)) if (std::find(names.begin(), names.end(), n) == names.end()) names.push_back(n); if (names.size() > 8) names.resize(8); fs::path t = dir / "cover.tmp"; sure = true; std::error_code e;
  auto put = [&]() { std::string x = pictureKind(t); if (x.empty()) { fs::remove(t, e); return false; } fs::path to = w.coverTo; to += upath(x); fs::create_directories(to.parent_path(), e); if (w.was.ours) for (auto z : {".png", ".jpg"}) { fs::path q = w.coverTo; q += z; fs::remove(q, e); } else for (auto z : {".png", ".jpg", ".jpeg", ".bmp"}) { fs::path q = w.coverTo; q += z; if (fs::exists(q, e)) { fs::remove(t, e); return false; } }      // never on top of a picture the user put there
    fs::path part = to; part += ".tmp"; e.clear(); fs::copy_file(t, part, fs::copy_options::overwrite_existing, e); if (!e) fs::rename(part, to, e); bool ok = !e; fs::remove(t, e); return ok; };
  for (auto& n : names) for (std::string sysPath : LISTS.at(w.con)) {
    if (stop) { sure = false; return false; } std::string sys = sysPath.substr(sysPath.find('/') + 1), f = n; for (char& c : f) if (strchr("&*/:`<>?\\|\"", c)) c = '_'; bool known = false; for (auto* g : l) for (auto& q : cache) if (q.second.get() == g && q.first == sysPath) { auto i = g->byTitle.find(joined(nameWords(n))); if (i != g->byTitle.end()) for (int k : i->second) known |= g->recs[k].name == n; } if (!known) continue; bool answered = false;
    if (coverFails < 2) { NetReply r = get(artUrl() + urlPart(sys) + "/Named_Boxarts/" + urlPart(f) + ".png", t); if (r.ok()) { coverFails = 0; if (put()) return true; answered = true; } else if (r.status == 404) { answered = true; coverFails = 0; } else coverFails++; }
    if (!answered && coverFails2 < 3) {      // the same pictures on GitHub, if their own site isn't answering. Some are a small file naming another picture.
      std::string repo = sys; std::replace(repo.begin(), repo.end(), ' ', '_'); std::string file = f + ".png"; for (int hop = 0; hop < 3; hop++) { NetReply r = get("https://raw.githubusercontent.com/libretro-thumbnails/" + urlPart(repo) + "/master/Named_Boxarts/" + urlPart(file), t); if (r.status == 404) { answered = true; coverFails2 = 0; break; } if (!r.ok()) { coverFails2++; break; } coverFails2 = 0; answered = true; std::vector<u8> d; if (fs::file_size(t, e) < 300 && readFile(t, d)) { std::string s(d.begin(), d.end()); while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back(); if (s.size() > 4 && s.substr(s.size() - 4) == ".png" && s.find('/') == s.npos && s.find('\\') == s.npos) { file = s; continue; } } if (put()) return true; break; }
    }
    if (!answered) sure = false; if (coverFails >= 2 && coverFails2 >= 3) return false;
  } return false;
}
bool Scraper::words(const ScrapeWant& w, GameInfo& i, bool& sure) {
  sure = false; if (wikiFails >= 2) return false; std::string t = shortTitle(!w.typed.empty() ? w.typed : i.official.empty() || i.official == "-" ? w.name : i.official); fs::path f = dir / "words.tmp"; static const std::map<int, const char*> C{{C_GB, "Game Boy"}, {C_GBC, "Game Boy Color"}, {C_GBA, "Game Boy Advance"}, {C_MD, "Sega Genesis"}, {C_N64, "Nintendo 64"}, {C_PS1, "PlayStation"}, {C_PS2, "PlayStation 2"}, {C_GC, "GameCube"}, {C_XBOX, "Xbox"}, {C_NDS, "Nintendo DS"}, {C_PSP, "PlayStation Portable"}, {C_WII, "Wii"}, {C_SWITCH, "Nintendo Switch"}};
  std::vector<std::string> tries{t}; auto col = t.find(": "); if (col != t.npos) { auto c2 = t.find(" - ", col); if (c2 != t.npos) tries.push_back(t.substr(0, c2)); } auto cn = C.find(w.con);
  for (auto& q : tries) {
    if (stop) return false; std::this_thread::sleep_for(std::chrono::milliseconds(250)); std::string words = q; std::replace(words.begin(), words.end(), ':', ' '); std::replace(words.begin(), words.end(), '"', ' ');
    NetReply r = get(wikiUrl() + "?action=query&format=json&formatversion=2&generator=search&gsrnamespace=0&gsrlimit=6&prop=extracts&exintro=1&explaintext=1&exlimit=6&maxlag=5&gsrsearch=" + urlPart(words + " " + (cn == C.end() ? "" : cn->second) + " video game"), f);
    std::vector<u8> d; std::vector<WikiPage> p; if (!r.ok() || !readFile(f, d) || !readWiki(std::string(d.begin(), d.end()), p)) { std::error_code e; fs::remove(f, e); if (stop) return false; if (r.status == 429 || r.status == 403) { wikiFails = 9; say(trouble, "Wikipedia has asked for a break, so some descriptions are still to come. Try again in an hour or so and it'll carry on from here."); } else if (++wikiFails >= 2) say(trouble, "Wikipedia isn't answering, so some descriptions are still to come. Try again later and it'll carry on from here."); return false; }
    std::error_code e; fs::remove(f, e); wikiFails = 0; int k = pickWiki(p, q, w.con); if (k >= 0) { std::string x = tidyText(p[k].text); if (!x.empty()) { i.wiki = tidyText(p[k].title); i.desc = x; sure = true; return true; } }
  } sure = true; return false;
}
void Scraper::start(std::vector<ScrapeWant> w, const fs::path& d) {
  finish(); std::error_code e; fs::create_directories(d, e); dir = d; todo = std::move(w); total = (int)todo.size(); at = 0; stop = false; over = false; out.clear(); trouble.clear(); current.clear(); failed.clear(); coverFails = coverFails2 = wikiFails = 0; noCurl = false; gotLogos = 0; on = true; th = std::thread([this] { try { work(); } catch (const std::exception&) { say(trouble, "Something went wrong part-way. What was found has been kept."); } over = true; });
}
// The logos in the Carbon theme, on GitHub. A fixed version, so what's fetched never changes underneath us.
static std::string logoUrl() {
#ifdef RB_TEST
  if (auto p = getenv("RB_LOGOS")) return p;
#endif
  return "https://raw.githubusercontent.com/fabricecaruso/es-theme-carbon/619342cb5992754c3a76a4baa0ffc434c7411013/art/logos/"; }
void Scraper::getLogos() {
  static const std::map<int, const char*> N{{C_GB, "gb"}, {C_GBC, "gbc"}, {C_GBA, "gba"}, {C_MD, "megadrive"}, {C_N64, "n64"}, {C_PS1, "psx"}, {C_PS2, "ps2"}, {C_GC, "gc"}, {C_XBOX, "xbox"}, {C_NDS, "nds"}, {C_PSP, "psp"}}; int bad = 0; std::error_code e; fs::path t = dir / "logo.svg";
  for (auto& l : logos) { auto n = N.find(l.first); if (n == N.end()) continue; if (stop || noCurl) return; say(current, "Fetching the console logos"); NetReply r = get(logoUrl() + n->second + ".svg", t); int w, h; u32* p = r.ok() ? loadPicture(t, 64, w, h) : nullptr;
    if (p) { delete[] p; bad = 0; fs::create_directories(l.second.parent_path(), e); fs::path part = l.second; part += ".tmp"; e.clear(); fs::copy_file(t, part, fs::copy_options::overwrite_existing, e); if (!e) fs::rename(part, l.second, e); if (!e) { gotLogos++; for (auto x : {".none", ".png", ".jpg", ".jpeg", ".bmp"}) { fs::path o = l.second; o.replace_extension(x); fs::remove(o, e); } } } else if (!stop && (++bad >= 2 || logos.size() == 1)) { say(trouble, "The console logos couldn't be fetched this time. Try again later."); break; }
    fs::remove(t, e); }
}
void Scraper::work() {
  getLogos(); if (noCurl && todo.empty()) say(trouble, "This needs a small program called curl, which comes with SteamOS and Windows 10 or later, but it isn't on this computer.");
  for (auto& w : todo) {
    if (stop) return; say(current, w.name); ScrapeGot g; g.want = w; g.info = w.was; g.info.done = w.have; std::vector<GameList*> l; bool haveLists = lists(w.con, l);
    if (noCurl) { say(trouble, "This needs a small program called curl, which comes with SteamOS and Windows 10 or later, but it isn't on this computer."); return; }
    if (stop) return; if (!(g.info.done & 1)) {      // which game is it?
      u32 crc = 0; std::string sure = w.chosen; if (sure.empty() && !w.typed.empty()) { g.choices = closest(l, w.typed, sure); }
      else if (sure.empty() && haveLists) {
        if (w.con == C_GB || w.con == C_GBC || w.con == C_GBA || w.con == C_MD || w.con == C_N64) { std::vector<u8> rom; std::string err; if (loadGame(upath(w.path), rom, err)) crc = (u32)mz_crc32(MZ_CRC32_INIT, rom.data(), rom.size()); }
        for (auto* q : l) { auto i = q->byCrc.find(crc); if (crc && i != q->byCrc.end()) { sure = q->recs[i->second].name; break; } } if (sure.empty()) g.choices = closest(l, w.name, sure);
      }
      if (sure.empty() && !g.choices.empty()) { std::lock_guard<std::mutex> k(m); out.push_back(g); at++; continue; }      // ask, rather than guess
      if (!sure.empty() || haveLists) { g.info.official = sure.empty() ? "-" : sure; g.info.done |= 1; g.info.year = g.info.dev = g.info.genre = "";
        for (auto* q : l) { std::vector<u32> c; if (crc && q->byCrc.count(crc)) c.push_back(crc); for (auto& r : q->recs) if (r.name == sure) c.push_back(r.crc); if (sure != "-" && !sure.empty()) { auto i = q->byTitle.find(joined(nameWords(sure))); if (i != q->byTitle.end()) for (int k : i->second) c.push_back(q->recs[k].crc); } for (u32 k : c) for (auto f : {std::make_pair(&q->year, &g.info.year), {&q->dev, &g.info.dev}, {&q->genre, &g.info.genre}}) { auto v = f.first->find(k); if (f.second->empty() && v != f.first->end()) *f.second = v->second; } } }
    }
    bool known = !g.info.official.empty() && g.info.official != "-", sure; if (stop) return;
    if ((g.info.done & 1) && !(g.info.done & 2)) { if (!w.cover || !known) g.info.done |= 2; else { g.cover = cover(w, l, g.info.official, sure); if (g.cover) g.info.ours = true; if (g.cover || sure) g.info.done |= g.cover ? 2 : 10; if (g.cover) g.info.done &= ~8; } }
    if (!stop && !(g.info.done & 4)) { g.info.desc.clear(); g.info.wiki.clear(); g.desc = words(w, g.info, sure); if (sure) g.info.done |= 4; }
    if (stop && !g.cover) return; { std::lock_guard<std::mutex> k(m); out.push_back(g); } at++;
    bool art = !(coverFails >= 2 && coverFails2 >= 3); if (!haveLists && l.empty() && LISTS.count(w.con) && !art && wikiFails >= 2) { say(trouble, "Couldn't connect. Check that you're online, then try again. It'll carry on from here."); return; } if (!art && trouble.empty()) say(trouble, "The covers site isn't answering, so some covers are still to come. Try again later and it'll carry on from here."); if (!haveLists && LISTS.count(w.con) && trouble.empty()) say(trouble, "The list of games couldn't be fetched, so some games are still to do. Try again later.");
    if (!haveLists && l.empty() && LISTS.count(w.con) && wikiFails >= 2) { say(trouble, "Couldn't connect. Check that you're online, then try again. It'll carry on from here."); return; }
  }
}
