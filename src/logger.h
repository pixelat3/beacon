#pragma once

#include <string>

namespace beacon {

void LogInit(const std::wstring& log_file_path);
void LogInfo(const std::string& msg);
void LogError(const std::string& msg);

} // namespace beacon
