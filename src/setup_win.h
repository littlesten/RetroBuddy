// The Windows side of the installer: where things go, shortcuts, and the entry in Windows' list of installed apps. No administrator rights are needed.
#define HOMEWORD "user folder"
#include <windows.h>
#include <shlobj.h>
#include <knownfolders.h>
static const int WAITS = 10; static const char* const UNTEXT = "This removes the app and its shortcuts."; static const char* const EXE = "RetroBuddy.exe";
static const std::vector<const char*> PARTS{"RetroBuddy.exe", "SDL2.dll", "cores", "licenses", "README.txt"}, LOOSE{"RetroBuddy.exe", "SDL2.dll", "cores", "licenses", "README.txt"};
static const wchar_t* const APPKEY = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\RetroBuddy";
static fs::path known(REFKNOWNFOLDERID id) { PWSTR p = nullptr; fs::path r; if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &p)) && p) r = p; CoTaskMemFree(p); return r; }
static fs::path home() { return known(FOLDERID_Profile); }
static fs::path tempDir() { wchar_t b[MAX_PATH + 2]; DWORD n = GetTempPathW(MAX_PATH + 1, b); return n && n <= MAX_PATH ? fs::path(b) : home(); }
static std::vector<fs::path> shortcuts() { std::vector<fs::path> r; for (auto id : {&FOLDERID_Programs, &FOLDERID_Desktop}) { fs::path p = known(*id); if (!p.empty()) r.push_back(p / "RetroBuddy.lnk"); } return r; }
static bool portable(const fs::path& p) { std::error_code e; return fs::is_regular_file(p / "RetroBuddy.exe", e) && fs::is_regular_file(p / "SDL2.dll", e) && fs::is_directory(p / "licenses", e); }      // a copy from the zip, which could be put anywhere
static std::string looseVersion(const fs::path& p) { auto v = readLines(p / "README.txt"); size_t k = v.empty() ? std::string::npos : v[0].find_first_of("0123456789"); std::string r = k == std::string::npos ? "" : v[0].substr(k); while (!r.empty() && !isdigit((u8)r.back())) r.pop_back(); return r.empty() ? "0.1" : r; }
// Its files can't be replaced while it's running. The app holds a mutex while it's open; copies from before that are caught by their program file being in use.
static bool inUse(const fs::path& dir) { std::error_code e; if (!fs::exists(dir / "RetroBuddy.exe", e)) return false; HANDLE h = CreateFileW((dir / "RetroBuddy.exe").c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr); if (h != INVALID_HANDLE_VALUE) { CloseHandle(h); return false; } return GetLastError() == ERROR_SHARING_VIOLATION; }
static bool openNow(const fs::path& root, const std::vector<fs::path>& old) { if (HANDLE m = OpenMutexW(SYNCHRONIZE, FALSE, L"RetroBuddy-open")) { CloseHandle(m); return true; } bool r = inUse(root / "app") || inUse(root); for (auto& o : old) r |= inUse(o); return r; }
static bool appOpen(const fs::path& root, const std::vector<fs::path>& old) { for (int i = 0; i < 10; i++) { if (!openNow(root, old)) return false; SDL_Delay(250); } return true; }      // one that's just closing gets a moment to finish
void markOpen() { CreateMutexW(nullptr, FALSE, L"RetroBuddy-open"); }      // let go by Windows when the app closes
static bool start(const fs::path& exe, const std::wstring& args) { std::wstring c = L"\"" + exe.wstring() + L"\"" + (args.empty() ? L"" : L" " + args); STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{}; if (!CreateProcessW(exe.c_str(), &c[0], nullptr, nullptr, FALSE, 0, nullptr, exe.parent_path().c_str(), &si, &pi)) return false; CloseHandle(pi.hThread); CloseHandle(pi.hProcess); return true; }
static void reopen(const fs::path& app, const char* arg) { SetEnvironmentVariableW(L"RB_UPDATE", nullptr); start(app / "RetroBuddy.exe", upath(arg).wstring()); }
static bool gone(long pid) { HANDLE h = pid > 0 ? OpenProcess(SYNCHRONIZE, FALSE, (DWORD)pid) : nullptr; if (!h) return true; bool g = WaitForSingleObject(h, 0) == WAIT_OBJECT_0; CloseHandle(h); return g; }
bool App::startUpdate(const fs::path& f, std::string& err) { SetEnvironmentVariableW(L"RB_UPDATE", std::to_wstring(GetCurrentProcessId()).c_str()); if (start(f, L"")) return true; SetEnvironmentVariableW(L"RB_UPDATE", nullptr); err = "The installer couldn't start. Your virus checker may have stopped it."; return false; }
static void launch(std::vector<std::string> a) { start(upath(a[0]), L""); }
// A running program can't delete itself, so uninstalling carries on from a copy in the temporary folder
static bool setupMoved(bool un) {
  wchar_t b[4096]; if (!un || !GetModuleFileNameW(nullptr, b, 4096)) return false; std::error_code e; fs::path me = b, dir = tempDir() / "RetroBuddy-Uninstall"; SetCurrentDirectoryW(tempDir().c_str()); if (fs::equivalent(me.parent_path(), dir, e)) return false;
  fs::create_directories(dir, e); for (auto n : {"RetroBuddy.exe", "SDL2.dll"}) { e.clear(); fs::copy_file(me.parent_path() / n, dir / n, fs::copy_options::overwrite_existing, e); if (e) return false; } return start(dir / "RetroBuddy.exe", L"--uninstall");
}
static void link(const fs::path& at, const fs::path& to) {
  IShellLinkW* l = nullptr; if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_IShellLinkW, (void**)&l))) return; l->SetPath(to.c_str()); l->SetWorkingDirectory(to.parent_path().c_str()); l->SetIconLocation(to.c_str(), 0); l->SetDescription(L"Play your retro games");
  IPersistFile* f = nullptr; if (SUCCEEDED(l->QueryInterface(IID_IPersistFile, (void**)&f))) { f->Save(at.c_str(), TRUE); f->Release(); } l->Release();
}
static void removeShortcuts(const fs::path&) { std::error_code e; for (auto& f : shortcuts()) fs::remove(f, e); RegDeleteKeyW(HKEY_CURRENT_USER, APPKEY); SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr); }
void App::writeShortcuts() {
  std::error_code e; fs::path app = setup.root / "app", exe = app / EXE; bool com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)); auto to = shortcuts(); HKEY was; bool again = !RegOpenKeyExW(HKEY_CURRENT_USER, APPKEY, 0, KEY_READ, &was); if (again) RegCloseKey(was);
  for (size_t i = 0; i < to.size(); i++) if (i == 0 || !again || fs::exists(to[i], e)) link(to[i], exe);      // an update doesn't bring back a desktop icon that was deleted
  if (com) CoUninitialize(); u64 size = 0; for (fs::recursive_directory_iterator it(app, e), z; !e && it != z; it.increment(e)) { std::error_code q; if (it->is_regular_file(q)) size += it->file_size(q); }
  HKEY k; if (RegCreateKeyExW(HKEY_CURRENT_USER, APPKEY, 0, nullptr, 0, KEY_WRITE, nullptr, &k, nullptr)) return; auto str = [&](const wchar_t* n, const std::wstring& v) { RegSetValueExW(k, n, 0, REG_SZ, (const BYTE*)v.c_str(), (DWORD)((v.size() + 1) * 2)); }; auto num = [&](const wchar_t* n, DWORD v) { RegSetValueExW(k, n, 0, REG_DWORD, (const BYTE*)&v, 4); };
  str(L"DisplayName", L"RetroBuddy"); str(L"DisplayVersion", upath(APP_VERSION).wstring()); str(L"DisplayIcon", exe.wstring()); str(L"InstallLocation", setup.root.wstring()); str(L"UninstallString", L"\"" + exe.wstring() + L"\" --uninstall"); num(L"NoModify", 1); num(L"NoRepair", 1); num(L"EstimatedSize", (DWORD)(size >> 10)); RegCloseKey(k); SHChangeNotify(SHCNE_ASSOCCHANGED, SHCNF_IDLIST, nullptr, nullptr);
}
void App::steamStart(bool) {} void App::steamStep() {} void App::steamFinish() {}
