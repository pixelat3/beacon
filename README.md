# 📡 Beacon

A lightweight, standalone Windows 10/11 (x64) Bluetooth device tracker with a frosted-glass UI — built to help you quickly discover nearby **Bluetooth Low Energy (BLE)** and **Classic Bluetooth** devices, read their names, signal strength, and **MAC addresses** for **Home Assistant**! 🏠✨

![Windows 10/11](https://img.shields.io/badge/Windows-10%20%2F%2011%20(x64)-06B6D4?style=flat-square&logo=windows)
![C++17](https://img.shields.io/badge/C%2B%2B-17%20Native-0EA5E9?style=flat-square)
![Dependencies](https://img.shields.io/badge/Dependencies-Zero-10B981?style=flat-square)
![License](https://img.shields.io/badge/License-MIT-38BDF8?style=flat-square)

---

## ✨ Features

- 📡 **Dual-Mode Live Discovery:** Simultaneously listens for **BLE advertisements** (active scanning mode to capture device names and RSSI) and discovers **Classic Bluetooth** devices (paired, connected, and nearby).
- 🏠 **Home Assistant Ready:** Displays every device's Bluetooth MAC address in exact uppercase `AA:BB:CC:DD:EE:FF` format — click **Copy MAC** (or click the MAC address directly) to copy it to your clipboard in one click! 📋
- 📶 **Live Signal Strength & Vendor Decoding:** Color-coded 4-bar RSSI signal meter (`-XX dBm`) plus built-in Bluetooth SIG Company ID decoding for popular smart-home & consumer brands (`Apple`, `Espressif`, `SwitchBot`, `Govee`, `Xiaomi`, `Shelly`, `Ruuvi`, `Nordic`, `Aqara`, `Samsung`, `Google`, `Tile`, and more!).
- 🧊 **Frosted Glass UI (Acrylic Backdrop):** Built from scratch in native **C++17** with **Direct2D**, **DirectWrite**, and **Windows 11 Acrylic** frosted glass (with automatic Windows 10 blur fallback) and Per-Monitor DPI scaling.
- 🌙 **Instant Dark / Light Glass Toggle:** Switch between **Obsidian Dark Glass** and **Frosted Light Glass** right from the top bar — the Windows backdrop blur updates live! ☀️
- 🔍 **Fast Filtering & Sorting:** Search by device name, MAC address (with or without colons), or vendor; toggle **Hide Unnamed** to cut through raw BLE noise; and sort by **Signal**, **Recent**, or **Name**.
- ⚡ **Zero Dependencies & Portable:** Single standalone `Beacon.exe` (~1.2 MB) linking only built-in Windows system DLLs. No installer, Python, .NET, or extra runtimes needed.

---

## 🚀 Quick Start

1. Download **`Beacon-Portable.zip`** from the [Releases](https://github.com/pixelat3/beacon/releases) page.
2. Extract it anywhere and double-click **`Beacon.exe`**.
3. Beacon starts scanning automatically — find your device and click **Copy MAC** to paste straight into Home Assistant! 🎉

> 💾 Settings (`settings.ini`) and logs (`beacon.log`) are automatically saved to `Desktop\Beacon`.

---

## 🛠️ Building from Source

### Requirements
- **Windows:** Visual Studio 2022 (MSVC) + CMake 3.21+, **or**
- **Linux Cross-Compile:** `x86_64-w64-mingw32-g++-posix` and `x86_64-w64-mingw32-windres`

### Compile on Linux (MinGW-w64)
```bash
x86_64-w64-mingw32-windres resources/app.rc -O coff -o build-win64/app.res
x86_64-w64-mingw32-g++-posix -std=c++17 -O2 -Wall -Wextra -Wpedantic \
  -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -DNOMINMAX -D_WIN32_WINNT=0x0A00 \
  -Isrc \
  src/bt_vendors.cpp src/device_store.cpp src/settings.cpp src/settings_win.cpp \
  src/logger.cpp src/ble_scanner.cpp src/classic_bt_scanner.cpp \
  src/main_window.cpp src/main.cpp build-win64/app.res \
  -o build-win64/Beacon.exe \
  -municode -mwindows -static -static-libgcc -static-libstdc++ -Wl,--gc-sections -s \
  -ld2d1 -ldwrite -ldwmapi -lole32 -luuid -luser32 -lgdi32 -lshell32 -ladvapi32
```

### Run Unit Tests (Linux / macOS / Windows)
```bash
g++ -std=c++17 -O2 -Wall -Wextra -Wpedantic -Isrc \
  src/bt_vendors.cpp src/device_store.cpp src/settings.cpp tests/test_suite.cpp \
  -o build-tests/test_suite && ./build-tests/test_suite
```

---

## 📄 License

MIT License — see [LICENSE](LICENSE) for details.

---

Made by [pixelat3](https://github.com/pixelat3) ❤️ · [☕ Support on Buy Me a Coffee](https://buymeacoffee.com/pixelat3)
