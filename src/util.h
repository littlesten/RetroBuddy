#pragma once
#include <cstdint>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
namespace fs = std::filesystem;
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int16_t s16;
inline std::string pstr(const fs::path& p) { return p.u8string(); }
inline fs::path upath(const std::string& s) { return fs::u8path(s); }
inline std::string lower(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }
inline std::string fmt(const char* f, ...) { char b[600]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return b; }
inline bool readFile(const fs::path& p, std::vector<u8>& out, size_t max = 80u << 20) {
  std::ifstream f(p, std::ios::binary | std::ios::ate); if (!f) return false;
  std::streamoff n = f.tellg(); if (n < 0 || (u64)n > max) return false;
  out.resize((size_t)n); f.seekg(0); if (n) f.read((char*)out.data(), n); return (bool)f;
}
// Written to a temporary name first, so losing power mid-save can't destroy the old file.
inline bool writeFile(const fs::path& p, const void* d, size_t n) {
  fs::path t = p; t += ".tmp"; std::error_code ec;
  { std::ofstream f(t, std::ios::binary | std::ios::trunc); if (!f) return false; f.write((const char*)d, (std::streamsize)n); f.flush(); if (!f) return false; }
  fs::rename(t, p, ec); if (ec) { fs::remove(p, ec); fs::rename(t, p, ec); } return !ec;
}
inline std::vector<std::string> split(const std::string& s, char c) { std::vector<std::string> v(1); for (char x : s) if (x == c) v.emplace_back(); else v.back() += x; return v; }
inline std::vector<std::string> readLines(const fs::path& p) { std::vector<u8> d; std::vector<std::string> v; if (!readFile(p, d)) return v; for (auto& l : split(std::string(d.begin(), d.end()), '\n')) { if (!l.empty() && l.back() == '\r') l.pop_back(); if (!l.empty()) v.push_back(l); } return v; }
