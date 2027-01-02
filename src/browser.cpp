#include "browser.h"
#include "net.h"
#include "update.h"
#include "browser_js.h"
#include <chrono>
#include <cstring>
#include <random>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
typedef SOCKET Sock; static void shut(long long s) { shutdown((SOCKET)s, SD_BOTH); closesocket((SOCKET)s); }
#else
#include <arpa/inet.h>
#include <csignal>
#include <fcntl.h>
#include <netinet/tcp.h>
#include <spawn.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ; typedef int Sock; static void shut(long long s) { shutdown((int)s, SHUT_RDWR); close((int)s); }
#endif
// Electron, from its own project on GitHub. The fingerprint is part of RetroBuddy, so nothing else can be put in its place.
const char* ENGINE_VER = "45.8.3";
#ifdef _WIN32
static const char *KIT = "win32-x64", *KIT_SHA = "ecd177071a451c969516cc945187ea1c9dcd5c95804c852081e8d36a994c7600", *KIT_EXE = "electron.exe"; static const u64 KIT_SIZE = 158593296, KIT_ROOM = 620u << 20;
#else
static const char *KIT = "linux-x64", *KIT_SHA = "274b637d90afc70e027efac2423161769b4ccc953c3af248d0287af6e6fe5d4c", *KIT_EXE = "electron"; static const u64 KIT_SIZE = 123816124, KIT_ROOM = 480u << 20;
#endif
bool unpackAll(const fs::path& zip, const fs::path& to, const std::atomic<bool>& stop, std::atomic<u64>& done);
u64 BrowserKit::bytes() { return KIT_SIZE; }
bool BrowserKit::have(const fs::path& d) { std::error_code e; return fs::is_regular_file(d / ENGINE_VER / "ready", e) && fs::is_regular_file(d / ENGINE_VER / KIT_EXE, e); }
float BrowserKit::progress() const { std::error_code e; int s = state; if (s == GETTING) { u64 n = fs::file_size(file, e); return e ? 0 : std::min(1.f, (float)n / KIT_SIZE); } return s == UNPACKING ? std::min(1.f, done / 330e6f) : s == CHECKING || s == READY ? 1.f : 0; }
void BrowserKit::get(const fs::path& d) {
  if (busy()) return; end(); err.clear(); file = d / "browser.zip"; done = 0; state = GETTING;
  th = std::thread([this, d] {
    std::error_code e; fs::create_directories(d, e); auto bad = [&](const std::string& w) { std::error_code q; fs::remove(file, q); fs::remove_all(d / "new", q); if (stop) { state = IDLE; return; } err = w; state = BAD; }; auto sp = fs::space(d, e); if (!e && sp.available < KIT_ROOM) return bad(fmt("It needs about %d MB of free space while it's being set up.", (int)(KIT_ROOM >> 20)));
    std::string url = std::string("https://github.com/electron/electron/releases/download/v") + ENGINE_VER + "/electron-v" + ENGINE_VER + "-" + KIT + ".zip";
#ifdef RB_TEST
    if (auto p = getenv("RB_KIT")) url = p;
#endif
    bool none = false; NetReply r = fetch(url, file, stop, &none, KIT_SIZE + 1, 7200); if (none) return bad("The part of the system that downloads things (curl) is missing."); if (!r.ok()) return bad("The download didn't finish. Check you're online, then try again.");
    state = CHECKING; if (fs::file_size(file, e) != KIT_SIZE || sha256(file) != KIT_SHA) return bad("The download was damaged, so it wasn't used. Try again.");
    state = UNPACKING; fs::remove_all(d / "new", e); if (!unpackAll(file, d / "new", stop, done)) return bad("It couldn't be unpacked. Is the disk full?"); fs::remove(file, e);
    for (fs::directory_iterator it(d, e), x; !e && it != x; it.increment(e)) { std::error_code q; std::string n = pstr(it->path().filename()); if (n != "new" && n != "app" && n != "profile") fs::remove_all(it->path(), q); }      // older ones
    e.clear(); for (int k = 0; k < 20; k++) { e.clear(); fs::rename(d / "new", d / ENGINE_VER, e); if (!e) break; std::this_thread::sleep_for(std::chrono::milliseconds(250)); } if (e || !writeFile(d / ENGINE_VER / "ready", "1\n", 2)) return bad("It couldn't be put in its folder."); state = READY;
  });
}
static double clockS() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static std::string escape(const std::string& s) { std::string o; for (char c : s) { if (c == '\\') o += "\\\\"; else if (c == '\t') o += "\\t"; else if (c == '\n') o += "\\n"; else if (c != '\r') o += c; } return o; }
static std::string plain(const std::string& s) { std::string o; for (size_t i = 0; i < s.size(); i++) if (s[i] == '\\' && i + 1 < s.size()) { char c = s[++i]; o += c == 't' ? '\t' : c == 'n' ? '\n' : c; } else o += s[i]; return o; }
bool Browser::start(const fs::path& dir, const fs::path& profile, const fs::path& downloads, const std::string& home, const fs::path& log, bool soft, bool real) {
  end(); stop = gone = linked = false; std::error_code e; fs::create_directories(dir / "app", e); fs::create_directories(profile, e); fs::create_directories(downloads, e); writeFile(dir / "app" / "main.js", MAIN_JS, sizeof MAIN_JS - 1); writeFile(dir / "app" / "bars.js", BARS_JS, sizeof BARS_JS - 1); writeFile(dir / "app" / "preload.js", PRELOAD_JS, sizeof PRELOAD_JS - 1); writeFile(dir / "app" / "package.json", PACKAGE_JSON, sizeof PACKAGE_JSON - 1);
#ifdef _WIN32
  static bool ws = false; if (!ws) { WSADATA w; WSAStartup(MAKEWORD(2, 2), &w); ws = true; }
#endif
  Sock l = socket(AF_INET, SOCK_STREAM, 0); sockaddr_in a{}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); if (bind(l, (sockaddr*)&a, sizeof a) || listen(l, 2)) { shut(l); return false; } socklen_t n = sizeof a; getsockname(l, (sockaddr*)&a, &n); ls = (long long)l;
  std::random_device rd; token.clear(); for (int i = 0; i < 6; i++) token += fmt("%08x", (unsigned)rd()); const fs::path exe = dir / ENGINE_VER / KIT_EXE; std::vector<std::pair<std::string, std::string>> ev{{"RB_PORT", std::to_string(ntohs(a.sin_port))}, {"RB_TOKEN", token}, {"RB_DOWN", pstr(downloads)}, {"RB_PROFILE", pstr(profile)}, {"RB_HOME", home}, {"RB_SOFT", soft ? "1" : "0"}, {"RB_WINDOW", real ? "1" : "0"}, {"RB_BARS", real && WEB_BARS ? "1" : "0"}}; std::vector<std::string> av{pstr(exe)};
#ifdef RB_TEST
  if (real && getenv("DISPLAY")) av.push_back("--ozone-platform=x11");      // the same kind of window as ours, so they can be lined up
  if (getenv("RB_NOSANDBOX")) av.push_back("--no-sandbox");
#endif
  av.push_back(pstr(dir / "app"));
#ifdef _WIN32
  auto wide = [](const std::string& s) { return upath(s).wstring(); }; std::wstring cmd; for (auto& s : av) cmd += (cmd.empty() ? L"\"" : L" \"") + wide(s) + L"\""; for (auto& q : ev) SetEnvironmentVariableW(wide(q.first).c_str(), wide(q.second).c_str()); SetEnvironmentVariableW(L"ELECTRON_RUN_AS_NODE", nullptr);
  SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE}; HANDLE o = CreateFileW(log.wstring().c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, nullptr); STARTUPINFOW si{}; si.cb = sizeof si; if (o != INVALID_HANDLE_VALUE) { si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = si.hStdError = o; } PROCESS_INFORMATION pi{};
  BOOL ok = CreateProcessW(exe.wstring().c_str(), &cmd[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, dir.wstring().c_str(), &si, &pi); if (o != INVALID_HANDLE_VALUE) CloseHandle(o); for (auto& q : ev) SetEnvironmentVariableW(wide(q.first).c_str(), nullptr); if (!ok) { shut(ls); ls = -1; return false; } CloseHandle(pi.hThread); proc = pi.hProcess;
#else
  std::vector<std::string> es; for (char** p = environ; *p; p++) { std::string s = *p; bool no = false; for (auto x : {"LD_LIBRARY_PATH=", "LD_PRELOAD=", "ELECTRON_RUN_AS_NODE=", "RB_PORT=", "RB_TOKEN=", "RB_DOWN=", "RB_PROFILE=", "RB_HOME=", "RB_SOFT=", "RB_WINDOW=", "RB_BARS="}) no |= s.rfind(x, 0) == 0; if (!no) es.push_back(s); } for (auto& q : ev) es.push_back(q.first + "=" + q.second);
  std::vector<char*> ep, ap; for (auto& s : es) ep.push_back(&s[0]); ep.push_back(nullptr); for (auto& s : av) ap.push_back(&s[0]); ap.push_back(nullptr); posix_spawn_file_actions_t f; posix_spawn_file_actions_init(&f); posix_spawn_file_actions_addopen(&f, 0, "/dev/null", O_RDONLY, 0); posix_spawn_file_actions_addopen(&f, 1, log.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600); posix_spawn_file_actions_adddup2(&f, 1, 2);
  fcntl(l, F_SETFD, FD_CLOEXEC); pid_t p; int bad = posix_spawn(&p, exe.c_str(), &f, nullptr, ap.data(), ep.data()); posix_spawn_file_actions_destroy(&f); if (bad) { shut(ls); ls = -1; return false; } pid = p;
#endif
  up = true; began = clockS(); th = std::thread([this] { run(); }); return true;
}
static bool waitFor(long long s, int ms) { fd_set r; FD_ZERO(&r); FD_SET((Sock)s, &r); timeval t{ms / 1000, ms % 1000 * 1000}; return select((int)s + 1, &r, nullptr, nullptr, &t) > 0; }
void Browser::run() {
  auto all = [&](long long s, void* d, size_t n) { char* p = (char*)d; while (n) { if (stop) return false; if (!waitFor(s, 200)) continue; int g = (int)recv((Sock)s, p, (int)std::min<size_t>(n, 1 << 20), 0); if (g <= 0) return false; p += g; n -= g; } return true; };
  while (!stop && !linked) {      // the first thing it says has to be the password it was given
    if (!waitFor(ls, 200)) continue; Sock c = accept((Sock)ls, nullptr, nullptr); if ((long long)c < 0) continue; std::string t(token.size() + 1, 0); if (all((long long)c, &t[0], t.size()) && t == token + "\n") { int y = 1; setsockopt(c, IPPROTO_TCP, TCP_NODELAY, (const char*)&y, sizeof y); cs = (long long)c; linked = true; } else shut((long long)c);
  }
  std::vector<u8> b; while (!stop) {
    u8 h[5]; if (!all(cs, h, 5)) break; u32 n = h[1] | h[2] << 8 | h[3] << 16 | (u32)h[4] << 24; if (n > (100u << 20)) break; b.resize(n); if (n && !all(cs, b.data(), n)) break;
    if (h[0] == 'F' && n >= 24) { u32 v[6]; memcpy(v, b.data(), 24); if (v[0] < 1 || v[1] < 1 || v[0] > 4096 || v[1] > 4096 || v[2] >= v[0] || v[3] >= v[1] || v[4] > v[0] - v[2] || v[5] > v[1] - v[3] || (u64)v[4] * v[5] * 4 != n - 24) continue;
      std::lock_guard<std::mutex> k(pm); if ((int)v[0] != pw || (int)v[1] != ph) { pw = v[0]; ph = v[1]; pic.assign((size_t)pw * ph, 0xFFFFFFFF); x0 = y0 = 0; x1 = pw; y1 = ph; } for (u32 y = 0; y < v[5]; y++) memcpy(&pic[(size_t)(v[3] + y) * pw + v[2]], b.data() + 24 + (size_t)y * v[4] * 4, v[4] * 4);
      int a = v[2], c = v[3], d = a + v[4], e = c + v[5]; if (x1 <= x0) { x0 = a; y0 = c; x1 = d; y1 = e; } else { x0 = std::min(x0, a); y0 = std::min(y0, c); x1 = std::max(x1, d); y1 = std::max(y1, e); } }
    else if (h[0] == 'T') { auto q = split(std::string(b.begin(), b.end()), '\t'); for (auto& s : q) s = plain(s); std::lock_guard<std::mutex> k(m); if (in.size() < 20000) in.push_back(std::move(q)); }
  } gone = true;
}
void Browser::send(const std::vector<std::string>& a) {
  if (!linked || gone) return; std::string s; for (auto& q : a) s += (s.empty() ? "" : "\t") + escape(q); s += '\n'; std::lock_guard<std::mutex> k(sm); size_t i = 0; while (i < s.size()) { int n = (int)::send((Sock)cs, s.data() + i, (int)(s.size() - i),
#ifdef _WIN32
    0
#else
    MSG_NOSIGNAL
#endif
    ); if (n <= 0) break; i += n; }
}
bool Browser::take(std::vector<std::string>& q) { std::lock_guard<std::mutex> l(m); if (in.empty()) return false; q = std::move(in.front()); in.pop_front(); return true; }
double Browser::age() const { return clockS() - began; }
bool Browser::lost() {
  if (!up) return false; bool dead = gone;
#ifdef _WIN32
  dead |= proc && WaitForSingleObject((HANDLE)proc, 0) == WAIT_OBJECT_0;
#else
  if (pid > 0) { int st; if (waitpid((pid_t)pid, &st, WNOHANG) == pid) { pid = 0; dead = true; } } else dead = true;
#endif
  return dead || (!linked && clockS() - began > 40);
}
void Browser::end() {
  if (!up) return; send({"quit"}); double t = clockS(); auto alive = [&] {
#ifdef _WIN32
    return proc && WaitForSingleObject((HANDLE)proc, 20) == WAIT_TIMEOUT;
#else
    int st; if (pid <= 0) return false; if (waitpid((pid_t)pid, &st, WNOHANG) != 0) { pid = 0; return false; } std::this_thread::sleep_for(std::chrono::milliseconds(20)); return true;
#endif
  }; const double most = linked ? 3 : .2; while (alive() && clockS() - t < most) {}
#ifdef _WIN32
  if (proc) { if (alive()) TerminateProcess((HANDLE)proc, 1); CloseHandle((HANDLE)proc); proc = nullptr; }
#else
  if (pid > 0) { kill((pid_t)pid, SIGKILL); int st; waitpid((pid_t)pid, &st, 0); pid = 0; }
#endif
  stop = true; if (th.joinable()) th.join(); if (cs >= 0) shut(cs); if (ls >= 0) shut(ls); cs = ls = -1; up = false; linked = false; std::lock_guard<std::mutex> k(pm); pw = ph = 0; pic.clear(); in.clear();
}
std::string Browser::trouble(const fs::path& log) const {      // why it didn't start, if it said
  for (auto& l : readLines(log)) { size_t p = l.find("error while loading shared libraries: "); if (p != l.npos) return "This system doesn't have a part it needs (" + l.substr(p + 38, l.find(':', p + 38) - p - 38) + ")."; if (l.find("No usable sandbox") != l.npos) return "This system doesn't allow the protection it needs around web pages."; } return "It stopped before it was ready.";
}
