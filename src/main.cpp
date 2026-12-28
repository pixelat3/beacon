#ifdef _WIN32
#include <windows.h>
#include <objbase.h>
#include <cstdint>
#include <cstdio>

#include "logger.h"
#include "main_window.h"
#include "settings.h"

namespace {

LONG WINAPI BeaconUnhandledExceptionFilter(EXCEPTION_POINTERS* info) {
    if (info && info->ExceptionRecord) {
        DWORD code = info->ExceptionRecord->ExceptionCode;
        void* addr = info->ExceptionRecord->ExceptionAddress;
        HMODULE mod = GetModuleHandleW(nullptr);
        uintptr_t base = reinterpret_cast<uintptr_t>(mod);
        uintptr_t ip = reinterpret_cast<uintptr_t>(addr);
        uintptr_t offset = (ip >= base) ? (ip - base) : 0;

        char buf[256];
        std::snprintf(
            buf, sizeof(buf),
            "Unhandled exception 0x%08lX at 0x%p (Beacon.exe+0x%llX)",
            static_cast<unsigned long>(code),
            addr,
            static_cast<unsigned long long>(offset));
        beacon::LogError(buf);
    } else {
        beacon::LogError("Unhandled exception (no exception record)");
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE /*hPrevInstance*/, PWSTR /*pCmdLine*/, int nCmdShow) {
    std::wstring data_dir = beacon::GetDataFolder();
    beacon::LogInit(data_dir + L"\\beacon.log");
    SetUnhandledExceptionFilter(BeaconUnhandledExceptionFilter);
    beacon::LogInfo("Beacon v0.1.0 starting");

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    beacon::MainWindow win;
    int exit_code = 0;
    if (win.Create(hInstance, nCmdShow)) {
        beacon::LogInfo("Main window created; entering message loop");
        exit_code = win.RunMessageLoop();
    } else {
        beacon::LogError("Failed to create Beacon main window");
        exit_code = 1;
    }

    beacon::LogInfo("Beacon exiting");
    CoUninitialize();
    return exit_code;
}
#endif
