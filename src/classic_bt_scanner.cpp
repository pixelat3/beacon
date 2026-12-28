#ifdef _WIN32
#include "classic_bt_scanner.h"
#include "logger.h"

#include <windows.h>
#include <bluetoothapis.h>
#include <chrono>
#include <cstring>

namespace beacon {

namespace {

using PFN_BluetoothFindFirstRadio = HBLUETOOTH_RADIO_FIND(WINAPI*)(const BLUETOOTH_FIND_RADIO_PARAMS*, HANDLE*);
using PFN_BluetoothFindRadioClose = BOOL(WINAPI*)(HBLUETOOTH_RADIO_FIND);
using PFN_BluetoothFindFirstDevice = HBLUETOOTH_DEVICE_FIND(WINAPI*)(const BLUETOOTH_DEVICE_SEARCH_PARAMS*, BLUETOOTH_DEVICE_INFO*);
using PFN_BluetoothFindNextDevice = BOOL(WINAPI*)(HBLUETOOTH_DEVICE_FIND, BLUETOOTH_DEVICE_INFO*);
using PFN_BluetoothFindDeviceClose = BOOL(WINAPI*)(HBLUETOOTH_DEVICE_FIND);

template <typename Fn>
inline Fn LoadProc(HMODULE mod, const char* name) {
    FARPROC p = GetProcAddress(mod, name);
    Fn fn = nullptr;
    std::memcpy(&fn, &p, sizeof(fn));
    return fn;
}

struct BthPropsApi {
    HMODULE mod = nullptr;
    PFN_BluetoothFindFirstRadio FindFirstRadio = nullptr;
    PFN_BluetoothFindRadioClose FindRadioClose = nullptr;
    PFN_BluetoothFindFirstDevice FindFirstDevice = nullptr;
    PFN_BluetoothFindNextDevice FindNextDevice = nullptr;
    PFN_BluetoothFindDeviceClose FindDeviceClose = nullptr;

    bool Load() {
        mod = LoadLibraryW(L"bthprops.cpl");
        if (!mod) return false;
        FindFirstRadio = LoadProc<PFN_BluetoothFindFirstRadio>(mod, "BluetoothFindFirstRadio");
        FindRadioClose = LoadProc<PFN_BluetoothFindRadioClose>(mod, "BluetoothFindRadioClose");
        FindFirstDevice = LoadProc<PFN_BluetoothFindFirstDevice>(mod, "BluetoothFindFirstDevice");
        FindNextDevice = LoadProc<PFN_BluetoothFindNextDevice>(mod, "BluetoothFindNextDevice");
        FindDeviceClose = LoadProc<PFN_BluetoothFindDeviceClose>(mod, "BluetoothFindDeviceClose");
        return FindFirstRadio && FindRadioClose && FindFirstDevice && FindNextDevice && FindDeviceClose;
    }

    ~BthPropsApi() {
        if (mod) FreeLibrary(mod);
    }
};

inline int64_t NowEpochMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

static std::string WideToUtf8(const wchar_t* ws) {
    if (!ws || !*ws) return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, ws, -1, nullptr, 0, nullptr, nullptr);
    if (needed <= 1) return {};
    std::string out(static_cast<size_t>(needed - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws, -1, out.data(), needed - 1, nullptr, nullptr);
    return out;
}

} // namespace

ClassicBtScanner::ClassicBtScanner(DeviceStore* store) : store_(store) {
    stop_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
}

ClassicBtScanner::~ClassicBtScanner() {
    Stop();
    if (stop_event_) {
        CloseHandle(static_cast<HANDLE>(stop_event_));
        stop_event_ = nullptr;
    }
}

bool ClassicBtScanner::Start() {
    if (running_.load()) return true;
    if (worker_.joinable()) {
        worker_.join();
    }
    stop_requested_.store(false);
    if (stop_event_) ResetEvent(static_cast<HANDLE>(stop_event_));
    running_.store(true);
    worker_ = std::thread(&ClassicBtScanner::WorkerMain, this);
    return true;
}

void ClassicBtScanner::Stop() {
    stop_requested_.store(true);
    if (stop_event_) SetEvent(static_cast<HANDLE>(stop_event_));
    if (worker_.joinable()) {
        worker_.join();
    }
    running_.store(false);
}

std::string ClassicBtScanner::StatusMessage() const {
    std::lock_guard<std::mutex> lock(status_mutex_);
    return status_msg_;
}

void ClassicBtScanner::SetStatus(const std::string& msg) {
    std::lock_guard<std::mutex> lock(status_mutex_);
    status_msg_ = msg;
}

void ClassicBtScanner::WorkerMain() {
    BthPropsApi api;
    if (!api.Load()) {
        has_radio_.store(false);
        SetStatus("Classic Bluetooth API (bthprops.cpl) unavailable");
        LogError("Classic BT: failed to load bthprops.cpl");
        running_.store(false);
        return;
    }

    bool logged_first_pass = false;

    auto scan_once = [&](bool issue_inquiry) {
        BLUETOOTH_FIND_RADIO_PARAMS rparams{};
        rparams.dwSize = sizeof(rparams);
        HANDLE h_radio = nullptr;
        HBLUETOOTH_RADIO_FIND h_rfind = api.FindFirstRadio(&rparams, &h_radio);
        if (!h_rfind) {
            has_radio_.store(false);
            SetStatus("No Bluetooth adapter found or Bluetooth is off");
            return;
        }
        has_radio_.store(true);
        SetStatus("Classic BT active");
        if (h_radio) CloseHandle(h_radio);
        api.FindRadioClose(h_rfind);

        BLUETOOTH_DEVICE_SEARCH_PARAMS sparams{};
        sparams.dwSize = sizeof(sparams);
        sparams.fReturnAuthenticated = TRUE;
        sparams.fReturnRemembered = TRUE;
        sparams.fReturnUnknown = TRUE;
        sparams.fReturnConnected = TRUE;
        sparams.fIssueInquiry = issue_inquiry ? TRUE : FALSE;
        sparams.cTimeoutMultiplier = 2; // ~2.56 seconds inquiry
        sparams.hRadio = nullptr;

        BLUETOOTH_DEVICE_INFO info{};
        info.dwSize = sizeof(info);

        HBLUETOOTH_DEVICE_FIND h_find = api.FindFirstDevice(&sparams, &info);
        if (!h_find) {
            return;
        }

        size_t found = 0;
        do {
            if (stop_requested_.load()) break;
            info.szName[BLUETOOTH_MAX_NAME_SIZE - 1] = L'\0';
            uint64_t addr = static_cast<uint64_t>(info.Address.ullLong);
            std::string name = WideToUtf8(info.szName);
            bool paired = (info.fAuthenticated != FALSE) || (info.fRemembered != FALSE);
            bool connected = (info.fConnected != FALSE);
            if (store_) {
                store_->UpsertClassic(addr, name, paired, connected, NowEpochMs());
                ++found;
            }
            std::memset(&info, 0, sizeof(info));
            info.dwSize = sizeof(info);
        } while (api.FindNextDevice(h_find, &info));

        api.FindDeviceClose(h_find);

        if (!logged_first_pass) {
            logged_first_pass = true;
            LogInfo("Classic BT: initial pass completed (" + std::to_string(found) + " devices)");
        }
    };

    // Immediate cached pass so paired/connected devices show up right away
    scan_once(false);

    while (!stop_requested_.load()) {
        scan_once(true);
        if (stop_requested_.load()) break;
        if (stop_event_) {
            WaitForSingleObject(static_cast<HANDLE>(stop_event_), 4500);
        }
    }

    running_.store(false);
}

} // namespace beacon
#endif
