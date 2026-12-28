#pragma once

#include "device_store.h"
#include <string>

namespace beacon {

struct AppSettings {
    bool dark_theme = true;
    bool hide_unnamed = false;
    SortMode sort_mode = SortMode::kSignal;
};

std::string SerializeSettings(const AppSettings& s);
AppSettings ParseSettings(const std::string& content);

#ifdef _WIN32
std::wstring GetDataFolder();
AppSettings LoadSettingsFromDisk();
bool SaveSettingsToDisk(const AppSettings& s);
#endif

} // namespace beacon
