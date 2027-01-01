// RetroBuddy Setup.exe: unpacks the zip stuck to its own end into a temporary folder, runs the installer from there, then tidies up.
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include "miniz.h"
namespace fs = std::filesystem;
static int fail(const wchar_t* t) { MessageBoxW(nullptr, t, L"RetroBuddy Setup", MB_ICONERROR); return 1; }
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  std::vector<wchar_t> b(32768); if (!GetModuleFileNameW(nullptr, b.data(), 32768)) return fail(L"Setup couldn't read its own file."); std::ifstream f(fs::path(b.data()), std::ios::binary | std::ios::ate); long long size = f ? (long long)f.tellg() : 0; char tail[16] = {}; unsigned long long n = 0;
  if (size > 16) { f.seekg(size - 16); f.read(tail, 16); memcpy(&n, tail + 8, 8); } if (memcmp(tail, "RBSETUP1", 8) || n > (unsigned long long)size - 16) return fail(L"This file is incomplete. Please download it again."); std::vector<char> z((size_t)n); f.seekg(size - 16 - (long long)n); if (!f.read(z.data(), (std::streamsize)n)) return fail(L"This file is incomplete. Please download it again."); f.close();
  wchar_t t[MAX_PATH + 2]; DWORD l = GetTempPathW(MAX_PATH + 1, t); if (!l || l > MAX_PATH) return fail(L"Setup couldn't find the temporary folder."); std::error_code e; fs::path dir = fs::path(t) / (L"RetroBuddy-Setup-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64())); if (!fs::create_directories(dir, e)) return fail(L"Setup couldn't make a temporary folder.");
  mz_zip_archive a{}; bool ok = mz_zip_reader_init_mem(&a, z.data(), z.size(), 0);
  for (mz_uint i = 0; ok && i < mz_zip_reader_get_num_files(&a); i++) { char name[512]; mz_zip_reader_get_filename(&a, i, name, sizeof name); std::string s = name; if (s.find("..") != s.npos) continue; fs::path p = dir / fs::u8path(s); if (mz_zip_reader_is_file_a_directory(&a, i)) { fs::create_directories(p, e); continue; } fs::create_directories(p.parent_path(), e); size_t k = 0; void* d = mz_zip_reader_extract_to_heap(&a, i, &k, 0); std::ofstream o(p, std::ios::binary); ok = d && o.write((char*)d, (std::streamsize)k) && (o.close(), !o.fail()); mz_free(d); }
  mz_zip_reader_end(&a); int code = 0;
  if (!ok) code = fail(L"Setup couldn't unpack its files. Is the disk full?"); else { fs::path exe = dir / L"RetroBuddy\\RetroBuddy.exe"; std::wstring c = L"\"" + exe.wstring() + L"\" --setup"; STARTUPINFOW si{}; si.cb = sizeof si; PROCESS_INFORMATION pi{}; if (!CreateProcessW(exe.c_str(), &c[0], nullptr, nullptr, FALSE, 0, nullptr, t, &si, &pi)) code = fail(L"Setup couldn't start. Your virus checker may have stopped it."); else { AllowSetForegroundWindow(pi.dwProcessId); WaitForSingleObject(pi.hProcess, INFINITE); CloseHandle(pi.hThread); CloseHandle(pi.hProcess); } }
  for (int i = 0; i < 20; i++) { e.clear(); fs::remove_all(dir, e); if (!e) break; Sleep(250); } return code;
}
