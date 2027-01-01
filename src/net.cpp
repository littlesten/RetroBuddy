#include "net.h"
#include <chrono>
#include <thread>
#ifdef _WIN32
#include <windows.h>
#else
#include <csignal>
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif
#ifndef APP_VERSION
#define APP_VERSION "0.12.0"
#endif
std::string urlPart(const std::string& s) { std::string o; for (unsigned char c : s) { bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~'; if (plain) o += (char)c; else o += fmt("%%%02X", c); } return o; }
NetReply fetch(const std::string& url, const fs::path& to, const std::atomic<bool>& stop, bool* noCurl, u64 most, int secs) {
  NetReply r; std::error_code e; fs::path code = to; code += ".code"; fs::remove(to, e); fs::remove(code, e);
  std::string proto = "=https";
#ifdef RB_TEST
  proto = "=https,http";
#endif
  std::vector<std::string> a{"curl", "-q", "-sS", "-L", "--max-redirs", "4", "--proto", proto, "--proto-redir", proto, "--connect-timeout", "10", "--max-time", std::to_string(secs), "--speed-limit", "500", "--speed-time", "40", "--max-filesize", std::to_string(most), "-A", std::string("RetroBuddy/") + APP_VERSION + " (personal game library app)", "-w", "%{http_code}", "-o", pstr(to), url};
#ifdef _WIN32
  auto wide = [](const std::string& s) { return upath(s).wstring(); }; std::wstring cmd; for (auto& s : a) cmd += (cmd.empty() ? L"\"" : L" \"") + (s.rfind("http", 0) == 0 ? std::wstring(s.begin(), s.end()) : wide(s)) + L"\"";
  wchar_t sys[MAX_PATH]; UINT n = GetSystemDirectoryW(sys, MAX_PATH); fs::path exe = fs::path(std::wstring(sys, n)) / "curl.exe"; if (!fs::exists(exe, e)) { if (noCurl) *noCurl = true; return r; }
  SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE}; HANDLE out = CreateFileW(code.wstring().c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, nullptr); if (out == INVALID_HANDLE_VALUE) return r; HANDLE nul = CreateFileW(L"NUL", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);
  STARTUPINFOW si{}; si.cb = sizeof si; si.dwFlags = STARTF_USESTDHANDLES; si.hStdOutput = out; si.hStdError = nul; si.hStdInput = nul; PROCESS_INFORMATION pi{}; BOOL ok = CreateProcessW(exe.wstring().c_str(), &cmd[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi); CloseHandle(out); CloseHandle(nul); if (!ok) return r;
  while (WaitForSingleObject(pi.hProcess, 50) == WAIT_TIMEOUT) if (stop) TerminateProcess(pi.hProcess, 1);
  DWORD rc = 1; GetExitCodeProcess(pi.hProcess, &rc); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); bool good = rc == 0;
#else
  // Steam swaps in its own copies of some libraries for the games it starts; the system's curl needs the system's
  std::vector<char*> env, av; for (char** p = environ; *p; p++) if (strncmp(*p, "LD_LIBRARY_PATH=", 16) && strncmp(*p, "LD_PRELOAD=", 11)) env.push_back(*p); env.push_back(nullptr); for (auto& s : a) av.push_back(&s[0]); av.push_back(nullptr);
  posix_spawn_file_actions_t f; posix_spawn_file_actions_init(&f); posix_spawn_file_actions_addopen(&f, 0, "/dev/null", O_RDONLY, 0); posix_spawn_file_actions_addopen(&f, 1, code.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600); posix_spawn_file_actions_addopen(&f, 2, "/dev/null", O_WRONLY, 0);
  pid_t pid; int bad = posix_spawnp(&pid, "curl", &f, nullptr, av.data(), env.data()); posix_spawn_file_actions_destroy(&f); if (bad) { if (noCurl) *noCurl = true; return r; }
  int st = 0; for (;;) { pid_t w = waitpid(pid, &st, WNOHANG); if (w == pid || w < 0) break; if (stop) kill(pid, SIGKILL); std::this_thread::sleep_for(std::chrono::milliseconds(10)); }
  if (WIFEXITED(st) && WEXITSTATUS(st) == 127) { if (noCurl) *noCurl = true; return r; } bool good = WIFEXITED(st) && WEXITSTATUS(st) == 0;
#endif
  std::vector<u8> d; if (good && readFile(code, d)) r.status = atoi(std::string(d.begin(), d.end()).c_str()); fs::remove(code, e); if (!r.ok()) fs::remove(to, e); return r;
}
