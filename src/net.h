// Fetches a web address with the system's own curl (part of SteamOS and of Windows 10 and 11), so there's nothing extra to install.
#pragma once
#include "util.h"
#include <atomic>
#include <cstring>
struct NetReply { int status = 0; bool ok() const { return status == 200; } bool dead() const { return status == 0; } };      // status 0: nothing answered
NetReply fetch(const std::string& url, const fs::path& to, const std::atomic<bool>& stop, bool* noCurl = nullptr, u64 most = 12000000, int secs = 45);
std::string urlPart(const std::string& s);       // makes text safe inside an address
