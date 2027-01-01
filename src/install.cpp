// "Install games": moves or copies games from any folder into RetroBuddy's own console folders.
#include "app.h"
#include "bios.h"
#include <cmath>
static std::string mb(u64 b) { return b >= 1000000000ull ? fmt("%.1f GB", b / 1e9) : b >= 1000000 ? fmt("%.0f MB", b / 1e6) : fmt("%.0f KB", std::max(1.0, b / 1e3)); }
static bool inside(const fs::path& p, const fs::path& dir) { std::error_code e; auto a = fs::weakly_canonical(p, e), b = fs::weakly_canonical(dir, e); auto x = std::mismatch(b.begin(), b.end(), a.begin(), a.end()); return x.first == b.end(); }
void App::findInstall(const fs::path& from) {
  fs::path roms = base / "roms"; std::error_code ec;
  if (from == from.root_path() || pstr(from) == "/home") { message("Choose a folder inside this one", "That covers the whole drive. Open the folder your games are in, then install from there."); return; }
  if (inside(from, roms)) { message("Those are already installed", "That folder is part of " APP_NAME "'s own games folder."); return; }
  std::vector<fs::path> found, inCue; std::vector<std::string> odd; bool sys = inside(from, exeDir);
  for (fs::recursive_directory_iterator it(from, fs::directory_options::skip_permission_denied, ec), e; !ec && it != e; it.increment(ec)) {
    std::error_code e2; std::string n = pstr(it->path().filename()); if (it->is_directory(e2)) { if (it.depth() > 6 || n[0] == '.' || fs::equivalent(it->path(), roms, e2) || fs::equivalent(it->path(), exeDir, e2) || fs::equivalent(it->path(), data, e2)) it.disable_recursion_pending(); continue; }
    if (!it->is_regular_file(e2) || it->is_symlink(e2)) continue; if (worthChecking(it->path())) { found.push_back(it->path()); if (extOf(it->path()) == ".cue") for (auto& b : cueFiles(it->path())) inCue.push_back(it->path().parent_path() / upath(b)); } else if (biosIn(it->path()).kind) found.push_back(it->path()); else if (looksLikeGame(it->path())) odd.push_back(n);
  }
  std::sort(found.begin(), found.end()); std::sort(inCue.begin(), inCue.end()); job = Job(); std::map<int, int> per; if (sys) found.clear();
  for (auto& p : found) {
    if (std::binary_search(inCue.begin(), inCue.end(), p)) continue; Console c = detectFile(p).console; if (!consoleFolder(c)) { Bios b = biosIn(p); if (b.kind && !inside(p, base / "bios")) { Set s; s.con = C_NONE; s.files = biosParts(b); for (auto& f : s.files) s.bytes += fs::file_size(f, ec); job.total += s.bytes; per[C_NONE]++; job.sets.push_back(s); continue; } if (b.kind) continue; if (looksLikeGame(p)) odd.push_back(pstr(p.filename())); continue; }
    Set s; s.con = c; s.files.push_back(p); bool ok = true; if (extOf(p) == ".cue") for (auto& b : cueFiles(p)) { fs::path q = p.parent_path() / upath(b); if (q.parent_path() != p.parent_path() || !fs::is_regular_file(q, ec)) ok = false; else if (std::find(s.files.begin(), s.files.end(), q) == s.files.end()) s.files.push_back(q); }
    fs::path sv = p.parent_path() / upath(stemOf(p) + ".sav"); if (fs::is_regular_file(sv, ec)) s.files.push_back(sv); for (auto x : {".png", ".jpg", ".jpeg"}) { fs::path q = p.parent_path() / upath(stemOf(p) + x); if (fs::is_regular_file(q, ec)) s.files.push_back(q); } if (!ok) { odd.push_back(pstr(p.filename())); continue; }
    for (auto& f : s.files) s.bytes += fs::file_size(f, ec); job.total += s.bytes; per[c]++; job.sets.push_back(s);
  }
  std::string left; if (!odd.empty()) { left = " Not recognised, so left alone: "; for (size_t i = 0; i < odd.size() && i < 3; i++) left += (i ? ", " : "") + odd[i]; if (odd.size() > 3) left += fmt(" and %d more", (int)odd.size() - 3); left += "."; for (auto& o : odd) if (extOf(upath(o)) == ".7z" || extOf(upath(o)) == ".rar") { left += " Extract .7z and .rar files first."; break; } }
  if (job.sets.empty()) { message("No games found there", "Try the folder your games are in, or check that they've been extracted." + left); return; }
  std::string l; for (auto& q : per) l += (l.empty() ? "" : ", ") + fmt("%d ", q.second) + (q.first ? CONSOLES[q.first].name : q.second == 1 ? "BIOS file" : "BIOS files"); const int nb = per.count(C_NONE) ? per[C_NONE] : 0, n = (int)job.sets.size() - nb; const std::string what = n && nb ? fmt("%d game%s and %d BIOS file%s", n, n == 1 ? "" : "s", nb, nb == 1 ? "" : "s") : nb ? fmt("%d BIOS file%s", nb, nb == 1 ? "" : "s") : fmt("%d game%s", n, n == 1 ? "" : "s");
  ask("Install " + what + "?", l + " (" + mb(job.total) + "). Moving takes them out of the folder they're in now, so if another app uses that folder, copy them instead." + left, {"Move them", "Copy them", "Cancel"}, [this](int k) {
    if (k > 1) return; job.copy = k == 1; std::error_code e; fs::create_directories(base / "roms", e); auto sp = fs::space(base / "roms", e); bool same = false; if (!job.copy) { auto o = fs::space(job.sets[0].files[0], e); same = o.capacity == sp.capacity && o.free == sp.free; }
    if (!e && !same && sp.available < job.total + (200ull << 20)) { message("Not enough space", "These games need " + mb(job.total) + " and there's " + mb(sp.available) + " free where " APP_NAME " is installed."); return; }
    job.on = true; });
}
static bool sameFile(const fs::path& a, const fs::path& b) {
  std::error_code e; if (fs::file_size(a, e) != fs::file_size(b, e) || e) return false; std::ifstream x(a, std::ios::binary), y(b, std::ios::binary); std::vector<char> p(1 << 20), q(1 << 20);
  while (x && y) { x.read(p.data(), p.size()); y.read(q.data(), q.size()); if (x.gcount() != y.gcount() || !std::equal(p.begin(), p.begin() + x.gcount(), q.begin())) return false; } return true;
}
void App::endSet(bool good, const std::string& why) {
  Set& s = job.sets[job.set]; std::error_code e; job.in.close(); job.out.close(); job.in.clear(); job.out.clear(); if (!job.tmp.empty()) fs::remove(job.tmp, e); job.tmp.clear();
  if (!good) { // put everything back the way it was
    for (size_t i = 0; i < job.made.size(); i++) { if (fs::exists(s.files[i], e)) fs::remove(job.made[i], e); else fs::rename(job.made[i], s.files[i], e); }
    if (!why.empty()) { job.bad++; job.why = why; }
  } else {
    if (!job.copy) for (size_t i = 0; i < job.made.size(); i++) if (fs::exists(s.files[i], e)) fs::remove(s.files[i], e);      // only after every file has arrived safely
    std::string was = pstr(s.files[0]), now = pstr(job.made[0]); if (!job.copy) for (auto& g : games) if (g.path == was) g.path = now; if (s.con) job.ok++; else job.bios++;
  }
  job.made.clear(); job.names.clear(); job.file = 0; job.set++;
}
void App::stepJob() {
  Uint32 t0 = SDL_GetTicks(); static std::vector<char> buf(4 << 20); std::error_code e;
  while (job.on && SDL_GetTicks() - t0 < 25) {
    if (job.cancel && job.set < job.sets.size()) { if (job.file || !job.tmp.empty()) endSet(false); job.set = job.sets.size(); }
    if (job.set >= job.sets.size()) { finishJob(); return; }
    Set& s = job.sets[job.set]; fs::path to = s.con ? base / "roms" / consoleFolder(s.con) : base / "bios";
    if (!job.file && job.tmp.empty() && job.names.empty()) {      // starting a game: pick names that don't clash with what's there
      fs::create_directories(to, e); bool clash = false; for (auto& f : s.files) clash |= fs::exists(to / f.filename(), e);
      if (clash && fs::exists(to / s.files[0].filename(), e) && sameFile(s.files[0], to / s.files[0].filename())) { job.dup++; job.done += s.bytes; job.set++; continue; }      // already have it; leave the original alone
      if (clash && extOf(s.files[0]) == ".cue") { job.done += s.bytes; endSet(false, "A different game with the same name is already installed"); continue; }
      std::string add; for (int k = 2; clash && k < 100; k++) { add = fmt(" (%d)", k); clash = false; for (auto& f : s.files) clash |= fs::exists(to / upath(stemOf(f) + add + extOf(f)), e); }
      for (auto& f : s.files) { std::string x = pstr(f.filename()).substr(stemOf(f).size()); job.names.push_back(add.empty() ? pstr(f.filename()) : stemOf(f) + add + x); }
    }
    fs::path src = s.files[job.file], dst = to / upath(job.names[job.file]);
    if (job.tmp.empty()) {
      if (!job.copy) { u64 z = fs::file_size(src, e); fs::rename(src, dst, e); if (!e) { job.done += z; job.made.push_back(dst); if (++job.file == s.files.size()) endSet(true); continue; } }
      job.in.open(src, std::ios::binary); job.tmp = dst; job.tmp += ".part"; job.out.open(job.tmp, std::ios::binary | std::ios::trunc); if (!job.in || !job.out) { endSet(false, "A file couldn't be opened"); continue; }
    }
    job.in.read(buf.data(), buf.size()); std::streamsize n = job.in.gcount(); if (n > 0) { job.out.write(buf.data(), n); job.done += n; } if (!job.out) { endSet(false, "The disk may be full"); continue; }
    if (!job.in) {      // end of this file: check it arrived whole before giving it its real name
      bool eof = job.in.eof(); job.in.close(); job.in.clear(); job.out.close(); bool wrote = !job.out.fail(); job.out.clear(); auto mt = fs::last_write_time(src, e);
      if (!eof || !wrote || fs::file_size(src, e) != fs::file_size(job.tmp, e) || e) { endSet(false, "A file didn't copy properly"); continue; }
      fs::last_write_time(job.tmp, mt, e); fs::rename(job.tmp, dst, e); if (e) { endSet(false, "A file couldn't be saved"); continue; } job.tmp.clear(); job.made.push_back(dst); if (++job.file == s.files.size()) endSet(true);
    }
  }
}
void App::finishJob() {
  Job j; std::swap(j, job); saveLib(); std::error_code e; bool used = fs::equivalent(mainFolder(), base / "roms", e); for (auto& f : folders) used |= fs::equivalent(upath(f), base / "roms", e);
  if (!used) { folders.push_back(pstr(base / "roms")); saveConfig(); }      // the user keeps games elsewhere too: show both
  scan(); lastSeen.clear(); st = {S_LIBRARY}; tab = T_LIBRARY; shelf = -1; buildView(); ui.eat(); std::string b;
  if (j.dup) b += fmt("%d %s already installed, so the original%s been left where %s. ", j.dup, j.dup == 1 ? "was" : "were", j.dup == 1 ? " has" : "s have", j.dup == 1 ? "it was" : "they were"); if (j.bad) b += fmt("%d couldn't be installed and %s been left where %s. ", j.bad, j.bad == 1 ? "has" : "have", j.bad == 1 ? "it was" : "they were") + j.why + "."; if (j.cancel) b += "You stopped before the end. Anything not installed is still in its old folder.";
  std::string t = !j.ok && j.bios ? "" : fmt("%d game%s", j.ok, j.ok == 1 ? "" : "s"); if (j.bios) t += (t.empty() ? "" : " and ") + fmt("%d BIOS file%s", j.bios, j.bios == 1 ? "" : "s"); t += " installed"; if (j.ok && infoToDo()) ask(t, b + (b.empty() ? "" : " ") + "Would you like to get covers and descriptions for them? This needs the internet, but no account.", {"Get them now", "Not now"}, [this](int k) { if (!k) startInfo(true, false); }); else if (b.empty()) toast(t); else message(t, b);
}
void App::drawJob() {
  using namespace col; ui.rect({0, 0, ui.W, ui.H}, night, 150); Rect r{(ui.W - 620) / 2, (ui.H - 250) / 2, 620, 250}; ui.round(r, 20, raise); size_t i = std::min(job.set, job.sets.size() - 1); float f = job.total ? std::min(1.0, (double)job.done / job.total) : 0;
  ui.text(F_HEAD, 28, r.x + 40, r.y + 30, "Installing games", ink); ui.text(F_BODY, 20, r.x + 40, r.y + 76, ui.fit(F_BODY, 20, pstr(job.sets[i].files[0].filename()), 540), soft); ui.round({r.x + 40, r.y + 118, 540, 20}, 10, shell); if (f > .02f) ui.round({r.x + 40, r.y + 118, 540 * f, 20}, 10, berry);
  ui.text(F_BODY, 18, r.x + 40, r.y + 148, fmt("%d of %d", (int)i + 1, (int)job.sets.size()), soft); ui.text(F_BODY, 18, r.x + 580, r.y + 148, mb(job.done) + " of " + mb(job.total), soft, 2); Rect b{r.x + 210, r.y + 184, 200, 46}; ui.round(b, 12, ink); ui.text(F_BODY, 20, b.x + 100, b.y + 10, "Stop  (" + btnLabel(B_B) + ")", white, 1); if (ui.clicked(b) || ui.hit[B_B]) job.cancel = true;
}
