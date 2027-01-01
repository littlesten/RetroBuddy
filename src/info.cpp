// Game info: keeps what the scraper finds, shows its progress, and the page about each game.
#include "app.h"
std::string plain(const std::string& s);
static std::string packed(const std::string& s) { std::string o; for (char c : s) o += c == '\n' ? std::string("\\n") : std::string(1, c == '\t' ? ' ' : c); return o; }
static std::string unpacked(const std::string& s) { std::string o; for (size_t i = 0; i < s.size(); i++) if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == 'n') { o += '\n'; i++; } else o += s[i]; return o; }
std::string App::infoKey(const Game& g) { std::string n = plain(stemOf(upath(g.path))); return std::string(CONSOLES[g.con].id) + "/" + (n.empty() ? stemOf(upath(g.path)) : n); }      // by name, so it survives the game being moved
void App::loadInfo() { for (auto& l : readLines(data / "gameinfo.txt")) { auto f = split(l, '\t'); if (f.size() < 9) continue; GameInfo i; i.done = atoi(f[1].c_str()) & 15; i.ours = f[2] == "1"; i.official = f[3]; i.year = f[4]; i.dev = f[5]; i.genre = f[6]; i.wiki = f[7]; i.desc = unpacked(f[8]); info[f[0]] = i; } }
void App::saveInfo() { std::string o; for (auto& i : info) { auto& g = i.second; o += packed(i.first) + fmt("\t%d\t%d\t", g.done, g.ours) + packed(g.official) + "\t" + packed(g.year) + "\t" + packed(g.dev) + "\t" + packed(g.genre) + "\t" + packed(g.wiki) + "\t" + packed(g.desc) + "\n"; } if (!writeFile(data / "gameinfo.txt", o.data(), o.size())) toast("Couldn't save the game info. Is the disk full?"); }
static bool canLook(const Game& g) { return g.present && consoleFolder(g.con); }
// A game that was looked up but has no picture gets its cover looked for again, unless there isn't one
static int haveNow(const Game& g, const GameInfo& i) { bool lost = g.art.empty() && !i.official.empty() && i.official != "-" && !(i.done & 8); return lost ? i.done & ~2 : i.done; }
int App::infoToDo() const { int n = 0; for (auto& g : games) if (canLook(g)) { auto i = info.find(infoKey(g)); n += i == info.end() || (haveNow(g, i->second) & 7) != 7; } return n; }
ScrapeWant App::wantInfo(const Game& g) {
  ScrapeWant w; w.key = infoKey(g); w.path = g.path; w.name = g.name; w.con = g.con; auto i = info.find(w.key); if (i != info.end()) { w.was = i->second; w.have = haveNow(g, i->second); } w.cover = g.art.empty() || w.was.ours; w.coverTo = base / "art" / consoleFolder(g.con) / upath(stemOf(upath(g.path))); return w;
}
void App::offerCovers() {      // games that have turned up in the folders since last time
#ifdef RB_TEST
  if (!SDL_getenv("RB_FRESH")) fresh = 0;
#endif
  if (!fresh) return; int n = fresh; fresh = 0; ask(fmt("%d new game%s", n, n == 1 ? "" : "s"), "Would you like to get covers and descriptions? This needs the internet, but no account.", {"Get them now", "Not now"}, [this](int k) { if (!k) startInfo(true, false); });
}
void App::askInfo() {
  int all = 0, n = infoToDo(); for (auto& g : games) all += canLook(g); if (!all) { message("No games yet", "Add some games first, then come back here."); return; }
  std::string b = "This looks up each game by name and saves its cover, details and description, along with a logo for each console, so they're there when you're offline. Pictures you chose yourself are kept. Game names are sent to Wikipedia, and to libretro and GitHub for pictures. No account needed.";
  int lg = (int)logosToDo().size(); if (!n && lg) { ask("Update game info", b, {fmt("Get %d console logo%s", lg, lg == 1 ? "" : "s"), fmt("Check all %d again", all), "Not now"}, [=](int k) { if (k < 2) startInfo(true, k == 1); }); return; }
  if (n) ask("Update game info", b, n < all ? std::vector<std::string>{fmt("Update %d game%s", n, n == 1 ? "" : "s"), fmt("Check all %d again", all), "Not now"} : std::vector<std::string>{fmt("Update %d game%s", n, n == 1 ? "" : "s"), "Not now"}, [=](int k) { if (k == 0) startInfo(true, false); if (k == 1 && n < all) startInfo(true, true); });
  else ask("Your game info is up to date", b, {"Close", fmt("Check all %d again", all)}, [=](int k) { if (k == 1) startInfo(true, true); });
}
void App::startInfo(bool all, bool again) {
  std::vector<ScrapeWant> w; std::set<std::string> seen; for (auto& g : games) if (canLook(g)) { ScrapeWant q = wantInfo(g); if (again) { q.have = q.was.official == "-" || q.was.official.empty() ? 0 : 1; if (!q.cover) q.have |= 2; if (q.have & 1) q.chosen = q.was.official; } if ((q.have & 7) == 7 || !seen.insert(q.key).second) continue; w.push_back(q); }
  auto lg = logosToDo(); if (w.empty() && lg.empty()) return; scrapeAll = all; gotCovers = gotWords = 0; unsure.clear(); scraper.finish(); scraper.logos = lg; scraper.start(std::move(w), data / "gameinfo"); ui.eat();
}
void App::getLogo(int con) { auto f = consoleFolder((Console)con); if (!f) return; scrapeAll = true; gotCovers = gotWords = 0; unsure.clear(); scraper.finish(); scraper.logos = {{con, base / "art" / "consoles" / upath(std::string(f) + ".svg")}}; scraper.start({}, data / "gameinfo"); ui.eat(); }
void App::oneInfo(const std::string& path, const std::string& chosen, const std::string& typed) {
  for (auto& g : games) if (g.path == path && canLook(g)) { ScrapeWant w = wantInfo(g); w.have = 0; w.chosen = chosen; w.typed = typed; scrapeAll = false; gotCovers = gotWords = 0; scraper.finish(); scraper.logos.clear(); scraper.start({w}, data / "gameinfo"); ui.eat(); return; }
}
void App::stepInfo() {
  bool over = scraper.over || scraper.stop; if (over) scraper.finish(); ScrapeGot g; int n = 0; static ScrapeGot last; static bool any = false;
  while (scraper.take(g)) { n++; any = true; last = g; if (!g.choices.empty()) { unsure.push_back(g); continue; } GameInfo& was = info[g.want.key]; if (g.info.desc.empty() && !(g.info.done & 4)) { g.info.desc = was.desc; g.info.wiki = was.wiki; } was = g.info; gotCovers += g.cover; gotWords += g.desc; }
  if (n && (over || scraper.at % 10 == 0)) saveInfo(); if (!over) return;
  saveInfo(); std::string trouble = scraper.problem(); bool stopped = scraper.stop && !scraper.over; int newLogos = scraper.gotLogos; if (newLogos) plates.clear(); if (gotCovers || newLogos) { for (auto& a : arts) if (a.second) SDL_DestroyTexture(a.second); arts.clear(); } if (!ui.quit) scan(); ui.eat(); bool had = any; any = false; if (ui.quit) return;
  if (!scrapeAll) {
    if (!unsure.empty()) { ScrapeGot q = unsure.back(); unsure.clear(); choose(q); return; } if (!trouble.empty()) { message("Not everything could be fetched", trouble); return; }
    if (had && !gotCovers && !gotWords) message("Nothing found for this game", "It may be homebrew, or listed under a different name. Choose Wrong game? to type its name, or add a picture of your own."); else if (had) toast("Game info updated"); return;
  }
  std::string t = fmt("%d cover%s and %d description%s added", gotCovers, gotCovers == 1 ? "" : "s", gotWords, gotWords == 1 ? "" : "s"), b = trouble; if (!gotCovers && !gotWords) t = newLogos ? "" : "Nothing new was added"; std::string ls = newLogos ? fmt("%d console logo%s added", newLogos, newLogos == 1 ? "" : "s") : ""; if (t.empty()) t = ls; else if (newLogos) b = ls + "." + (b.empty() ? "" : " ") + b; if (stopped) b += std::string(b.empty() ? "" : " ") + "You stopped before the end. What was found has been kept, and it'll carry on from there next time.";
  if (!unsure.empty()) { int k = (int)unsure.size(); b += std::string(b.empty() ? "" : " ") + fmt("%d game%s could be more than one thing, so you'll need to pick.", k, k == 1 ? "" : "s"); ask(t, b, {k == 1 ? "Pick it now" : "Pick them now", "Later"}, [this](int k) { if (k == 0) nextUnsure(); else unsure.clear(); }); } else if (b.empty()) toast(t); else message(t, b);
}
// Goes through the unclear ones, then looks them all up together
void App::nextUnsure() {
  size_t i = 0; while (i < unsure.size() && !unsure[i].want.chosen.empty()) i++;
  if (i == unsure.size()) { std::vector<ScrapeWant> w; for (auto& u : unsure) if (u.want.chosen != "?") w.push_back(u.want); unsure.clear(); if (w.empty()) return; scrapeAll = true; gotCovers = gotWords = 0; scraper.finish(); scraper.logos.clear(); scraper.start(std::move(w), data / "gameinfo"); ui.eat(); return; }
  auto o = unsure[i].choices; for (auto& s : o) s = ui.fit(F_BODY, 21, shortTitle(s), 520); o.push_back("None of these"); o.push_back("Decide later"); auto c = unsure[i].choices; ask(unsure[i].want.name, std::string(CONSOLES[unsure[i].want.con].name) + ". Which game is this?", o, [=](int k) { if (i >= unsure.size()) return; unsure[i].want.chosen = k < (int)c.size() ? c[k] : k == (int)c.size() ? "-" : "?"; nextUnsure(); });
}
void App::choose(const ScrapeGot& g) {
  auto o = g.choices; for (auto& s : o) s = ui.fit(F_BODY, 21, shortTitle(s), 520); o.push_back("Type its name"); o.push_back("None of these"); auto c = g.choices; std::string p = g.want.path;
  ask(g.want.name, "Which game is this?", o, [=](int k) { if (k < (int)c.size()) oneInfo(p, c[k]); else if (k == (int)c.size()) typeName(p); else oneInfo(p, "-"); });
}
void App::typeName(const std::string& p) { enter("What's this game called?", "The name on the box works best.", 2, 40, "", [=](const std::string& t) { if (!t.empty()) oneInfo(p, "", t); }); }
void App::drawInfo() {
  using namespace col; ui.rect({0, 0, ui.W, ui.H}, night, 150); Rect r{(ui.W - 620) / 2, (ui.H - 250) / 2, 620, 250}; ui.round(r, 20, raise); int at = scraper.at, n = std::max(1, scraper.total); float f = (float)at / n;
  ui.text(F_HEAD, 28, r.x + 40, r.y + 30, "Getting game info", ink); ui.text(F_BODY, 20, r.x + 40, r.y + 76, ui.fit(F_BODY, 20, scraper.now(), 540), soft); ui.round({r.x + 40, r.y + 118, 540, 20}, 10, shell); if (f > .02f) ui.round({r.x + 40, r.y + 118, 540 * f, 20}, 10, berry); ui.text(F_BODY, 18, r.x + 40, r.y + 148, fmt("%d of %d", std::min(at + 1, n), n), soft); if (scrapeAll) ui.text(F_BODY, 18, r.x + 580, r.y + 148, fmt("%d cover%s", gotCovers, gotCovers == 1 ? "" : "s"), soft, 2);
  Rect b{r.x + 210, r.y + 184, 200, 46}; ui.round(b, 12, ink); ui.text(F_BODY, 20, b.x + 100, b.y + 10, "Stop  (" + btnLabel(B_B) + ")", white, 1); if (ui.clicked(b) || ui.hit[B_B]) scraper.stop = true;
}
// ---- the page about one game
void App::openInfo(int idx) { infoPath = games[idx].path; sel[S_INFO] = 0; scr[S_INFO] = 0; go(S_INFO); }
void App::infoScreen() {
  using namespace col; int idx = -1; for (int i = 0; i < (int)games.size(); i++) if (games[i].path == infoPath && games[i].present) idx = i; if (idx < 0) { infoPath.clear(); back(); return; }
  Game& g = games[idx]; auto it = info.find(infoKey(g)); const GameInfo* gi = it == info.end() ? nullptr : &it->second; bool ours = !g.art.empty() && upath(g.art).parent_path().parent_path() == base / "art"; artBudget = 2;
  Rect box{48, 32, 330, 330}; if (SDL_Texture* t = artTex(g.art)) { int w0, h0; SDL_QueryTexture(t, nullptr, nullptr, &w0, &h0); float k = std::min(box.w / w0, box.h / h0), w = w0 * k, h = h0 * k; Rect b{box.x + (box.w - w) / 2, box.y + (box.h - h) / 2, w, h}; ui.rect({b.x + 4, b.y + 5, w, h}, 0, 60); ui.image(t, b); }
  else { ui.round(box, 16, CONSOLES[g.con].colour); Rect lb{box.x + 24, box.y + 24, box.w - 48, box.h - 48}; if (SDL_Texture* t2 = thumb(g.crc)) showThumb(t2, g.con, lb); else ui.text(F_HEAD, 30, box.x + box.w / 2, box.y + box.h / 2 - 20, CONSOLES[g.con].shortName, white, 1); }
  std::vector<Row> r; std::vector<int> id; auto add = [&](int k, const char* s) { Row q; q.label = s; r.push_back(q); id.push_back(k); }; if (CONSOLES[g.con].playable) add(0, "Play"); if (canLook(g)) { add(1, gi && gi->done ? "Update game info" : "Get game info"); add(2, "Wrong game?"); add(3, g.art.empty() ? "Choose box art" : "Change box art"); } if (ours) add(4, "Remove box art");
  int k = rows(S_INFO, {48, 378, 330, ui.H - 378 - 74}, r, nullptr, 52); float x = 424, w = ui.W - x - 48, y = 30; std::string title = gi && !gi->official.empty() && gi->official != "-" ? shortTitle(gi->official) : g.name;
  auto tl = ui.wrap(F_HEAD, 36, title, w); if (tl.size() > 2) { tl.resize(2); tl[1] += "\xE2\x80\xA6"; } for (auto& l : tl) { ui.text(F_HEAD, 36, x, y, ui.fit(F_HEAD, 36, l, w), ink); y += 44; } std::string m = CONSOLES[g.con].name; if (gi) for (auto* s : {&gi->year, &gi->dev, &gi->genre}) if (!s->empty()) m += " \xE2\x80\xA2 " + *s; ui.text(F_BODY, 20, x, y + 4, ui.fit(F_BODY, 20, m, w), berry); y += 34;
  std::string pl = g.played < 1 ? "Not played yet" : g.played < 60 ? "Played for under a minute" : g.played < 3600 ? fmt("Played for %u min", g.played / 60) : fmt("Played for %u h %u min", g.played / 3600, g.played / 60 % 60); ui.text(F_BODY, 18, x, y + 2, pl + (g.fav ? " \xE2\x80\xA2 Favourite" : ""), soft); y += 42;
  Rect a{x, y, w, ui.H - 64 - 20 - y}; ui.round(a, 16, panel); bool has = gi && !gi->desc.empty(); std::vector<std::string> L; if (has) { for (auto& p : split(gi->desc, '\n')) { if (!L.empty()) L.push_back(""); for (auto& l : ui.wrap(F_BODY, 20, p, w - 56)) L.push_back(l); } }
  else L = ui.wrap(F_BODY, 20, !gi || !(gi->done & 4) ? "No description yet. Get game info fetches one, along with a cover if there isn't one." : "No description was found for this game.", w - 56);
  float th = 20; for (auto& l : L) th += l.empty() ? 12 : 28; Rect in{a.x, a.y + 12, a.w, a.h - 24 - (has ? 30 : 0)}; float over = std::max(0.f, th - in.h); float& sc = scr[S_INFO + 100]; if (a.has(ui.mx, ui.my)) sc -= ui.wheel * 56; if (ui.rep[B_LEFT]) sc -= 112; if (ui.rep[B_RIGHT] || ui.hit[B_RIGHT]) sc += 112; sc = std::max(0.f, std::min(sc, over)); float ty = in.y + 8 - sc; ui.clip(&in); for (auto& l : L) { if (!l.empty()) ui.text(F_BODY, 20, x + 28, ty, l, has ? ink : soft); ty += l.empty() ? 12 : 28; } ui.clip(nullptr);
  if (over > 0) { float bh = in.h * in.h / th; ui.round({a.x + a.w - 14, in.y + sc / over * (in.h - bh), 6, bh}, 3, soft); } if (has) ui.text(F_BODY, 15, x + 28, a.y + a.h - 32, ui.fit(F_BODY, 15, "From the Wikipedia article \"" + gi->wiki + "\", shortened. CC BY-SA 4.0.", w - 56), soft);
  if (over > 0) hints({{B_RIGHT, "Read more"}, {B_X, g.fav ? "Unfavourite" : "Favourite"}, {B_B, "Back"}, {B_A, "Choose"}}); else hints({{B_X, g.fav ? "Unfavourite" : "Favourite"}, {B_B, "Back"}, {B_A, "Choose"}});
  if (ui.hit[B_B]) { std::string p = infoPath; infoPath.clear(); back(); buildView(); for (size_t i = 0; i < view.size(); i++) if (games[view[i]].path == p) sel[S_LIBRARY] = (int)i; return; } if (ui.hit[B_X]) { g.fav = !g.fav; saveLib(); } if (k < 0) return; std::string p = g.path;
  switch (id[k]) { case 0: open(idx); break; case 1: oneInfo(p, gi && !gi->official.empty() && gi->official != "-" ? gi->official : ""); break; case 2: typeName(p); break; case 3: artFor = p; chooseFolder(PICK_ART); break; case 4: setArt(p, {}); }
}
