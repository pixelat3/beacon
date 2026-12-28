#ifdef _WIN32
#include <windows.h>
#include <objbase.h>

#include "logger.h"
#include "main_window.h"
#include "settings.h"

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE /*hPrevInstance*/, PWSTR /*pCmdLine*/, int nCmdShow) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    std::wstring data_dir = beacon::GetDataFolder();
    beacon::LogInit(data_dir + L"\\beacon.log");
    beacon::LogInfo("Beacon v0.1.0 starting");

    beacon::MainWindow win;
    int exit_code = 0;
    if (win.Create(hInstance, nCmdShow)) {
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
