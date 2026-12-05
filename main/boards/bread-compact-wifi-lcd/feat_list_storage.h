// rsa: tiny JSON lists (reminders, RSS feeds, Wake-on-LAN computers) kept in NVS.
// Same API as the mod's LittleFS list_storage, but no extra partition is needed.
#pragma once

#include <cstddef>
#include <string>

namespace list_storage {

constexpr size_t kMaxBytes = 3000;  // per list; NVS is only 16 KB

bool Read(const char* file_name, std::string& text);
bool Write(const char* file_name, const std::string& text);

}  // namespace list_storage
