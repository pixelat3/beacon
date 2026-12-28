#include "logger.h"

#ifdef _WIN32
#include <windows.h>
#endif

#include <cstdio>
#include <ctime>
#include <mutex>

namespace beacon {

namespace {
std::mutex g_log_mutex;
std::wstring g_log_path;

void WriteLogLine(const char* level, const std::string& msg) {
#ifdef _WIN32
    std::lock_guard<std::mutex> lock(g_log_mutex);
    if (g_log_path.empty()) return;

    SYSTEMTIME st{};
    GetLocalTime(&st);
    char prefix[64];
    std::snprintf(prefix, sizeof(prefix), "[%04u-%02u-%02u %02u:%02u:%02u] [%s] ",
                  st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, level);
    std::string line = std::string(prefix) + msg + "\r\n";

    HANDLE h = CreateFileW(g_log_path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ,
                           nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(h, line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
        CloseHandle(h);
    }
#else
    (void)level;
    (void)msg;
#endif
}
} // namespace

void LogInit(const std::wstring& log_file_path) {
    std::lock_guard<std::mutex> lock(g_log_mutex);
    g_log_path = log_file_path;
}

void LogInfo(const std::string& msg) {
    WriteLogLine("INFO", msg);
}

void LogError(const std::string& msg) {
    WriteLogLine("ERROR", msg);
}

} // namespace beacon
