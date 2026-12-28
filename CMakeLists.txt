cmake_minimum_required(VERSION 3.21)
project(Beacon VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(WIN32)
    add_executable(Beacon WIN32
        src/bt_vendors.cpp
        src/device_store.cpp
        src/settings.cpp
        src/settings_win.cpp
        src/logger.cpp
        src/ble_scanner.cpp
        src/classic_bt_scanner.cpp
        src/main_window.cpp
        src/main.cpp
        resources/app.rc
    )

    target_include_directories(Beacon PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    target_compile_definitions(Beacon PRIVATE
        UNICODE
        _UNICODE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        _WIN32_WINNT=0x0A00
        NTDDI_VERSION=0x0A000000
    )

    target_link_libraries(Beacon PRIVATE
        d2d1
        dwrite
        dwmapi
        ole32
        uuid
        user32
        gdi32
        shell32
        advapi32
    )

    if(MINGW)
        target_compile_options(Beacon PRIVATE -Wall -Wextra -Wpedantic -O2)
        target_link_options(Beacon PRIVATE
            -municode
            -static
            -static-libgcc
            -static-libstdc++
            -Wl,--gc-sections
            -s
        )
    elseif(MSVC)
        target_compile_options(Beacon PRIVATE /W4 /O2 /MT)
    endif()
endif()
