#ifdef _WIN32
#include "settings.h"

#include <windows.h>
#include <shlobj.h>
#include <fstream>
#include <sstream>

namespace beacon {

static void EnsureDirExists(const std::wstring& path) {
    if (path.empty()) return;
    SHCreateDirectoryExW(nullptr, path.c_str(), nullptr);
}

static std::wstring GetPointerFilePath() {
    wchar_t* local_app_data = nullptr;
    std::wstring base;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local_app_data)) && local_app_data) {
        base = local_app_data;
        CoTaskMemFree(local_app_data);
    } else {
        base = L".";
    }
    std::wstring dir = base + L"\\Beacon";
    EnsureDirExists(dir);
    return dir + L"\\data_dir.txt";
}

static std::wstring GetDefaultDataFolder() {
    wchar_t* desktop = nullptr;
    std::wstring base;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop, 0, nullptr, &desktop)) && desktop) {
        base = desktop;
        CoTaskMemFree(desktop);
        return base + L"\\Beacon";
    }
    wchar_t* local_app_data = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local_app_data)) && local_app_data) {
        base = local_app_data;
        CoTaskMemFree(local_app_data);
        return base + L"\\Beacon";
    }
    return L".\\Beacon";
}

static std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), out.data(), needed, nullptr, nullptr);
    return out;
}

static std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int needed = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

std::wstring GetDataFolder() {
    std::wstring ptr_file = GetPointerFilePath();
    {
        HANDLE h = CreateFileW(ptr_file.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h != INVALID_HANDLE_VALUE) {
            char buf[2048];
            DWORD read_bytes = 0;
            if (ReadFile(h, buf, sizeof(buf) - 1, &read_bytes, nullptr) && read_bytes > 0) {
                buf[read_bytes] = '\0';
                std::string raw(buf, read_bytes);
                while (!raw.empty() && (raw.back() == '\r' || raw.back() == '\n' || raw.back() == ' ')) {
                    raw.pop_back();
                }
                if (!raw.empty()) {
                    CloseHandle(h);
                    std::wstring folder = Utf8ToWide(raw);
                    EnsureDirExists(folder);
                    return folder;
                }
            }
            CloseHandle(h);
        }
    }

    std::wstring def = GetDefaultDataFolder();
    EnsureDirExists(def);

    std::string utf8 = WideToUtf8(def);
    HANDLE h = CreateFileW(ptr_file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        WriteFile(h, utf8.data(), static_cast<DWORD>(utf8.size()), &written, nullptr);
        CloseHandle(h);
    }
    return def;
}

AppSettings LoadSettingsFromDisk() {
    std::wstring path = GetDataFolder() + L"\\settings.ini";
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        return AppSettings{};
    }
    std::string content;
    char buf[1024];
    DWORD n = 0;
    while (ReadFile(h, buf, sizeof(buf), &n, nullptr) && n > 0) {
        content.append(buf, n);
    }
    CloseHandle(h);
    return ParseSettings(content);
}

bool SaveSettingsToDisk(const AppSettings& s) {
    std::wstring folder = GetDataFolder();
    EnsureDirExists(folder);
    std::wstring path = folder + L"\\settings.ini";
    std::string data = SerializeSettings(s);
    HANDLE h = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD written = 0;
    BOOL ok = WriteFile(h, data.data(), static_cast<DWORD>(data.size()), &written, nullptr);
    CloseHandle(h);
    return ok && written == data.size();
}

} // namespace beacon
#endif
