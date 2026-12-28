#ifdef _WIN32
#include "ble_scanner.h"
#include "logger.h"
#include "winrt_iids.h"

#include <windows.h>
#include <unknwn.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>

namespace beacon {

// External-linkage WinRT COM ABI interfaces MUST NOT live in an anonymous namespace,
// otherwise GCC -O2 devirtualization assumes no concrete subclass exists and replaces
// virtual calls with __cxa_pure_virtual!
namespace winrt_abi {

using HSTRING = void*;
struct EventRegistrationToken { int64_t value; };
struct TimeSpan { int64_t duration; };
struct DateTime { int64_t universal_time; };

struct IInspectableAbi : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetIids(ULONG* iidCount, IID** iids) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetRuntimeClassName(HSTRING* className) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetTrustLevel(int* trustLevel) = 0;
};

struct IBluetoothLEManufacturerDataAbi : public IInspectableAbi {
    virtual HRESULT STDMETHODCALLTYPE get_CompanyId(UINT16* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_CompanyId(UINT16 value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Data(IUnknown** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Data(IUnknown* value) = 0;
};

struct IVectorManufacturerDataAbi : public IInspectableAbi {
    virtual HRESULT STDMETHODCALLTYPE GetAt(UINT32 index, IBluetoothLEManufacturerDataAbi** item) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Size(UINT32* size) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetView(IUnknown** view) = 0;
    virtual HRESULT STDMETHODCALLTYPE IndexOf(IBluetoothLEManufacturerDataAbi* value, UINT32* index, unsigned char* found) = 0;
    virtual HRESULT STDMETHODCALLTYPE SetAt(UINT32 index, IBluetoothLEManufacturerDataAbi* item) = 0;
    virtual HRESULT STDMETHODCALLTYPE InsertAt(UINT32 index, IBluetoothLEManufacturerDataAbi* item) = 0;
    virtual HRESULT STDMETHODCALLTYPE RemoveAt(UINT32 index) = 0;
    virtual HRESULT STDMETHODCALLTYPE Append(IBluetoothLEManufacturerDataAbi* item) = 0;
    virtual HRESULT STDMETHODCALLTYPE RemoveAtEnd() = 0;
    virtual HRESULT STDMETHODCALLTYPE Clear() = 0;
    virtual HRESULT STDMETHODCALLTYPE GetMany(UINT32 startIndex, UINT32 capacity, IBluetoothLEManufacturerDataAbi** value, UINT32* actual) = 0;
    virtual HRESULT STDMETHODCALLTYPE ReplaceAll(UINT32 count, IBluetoothLEManufacturerDataAbi** value) = 0;
};

struct IBluetoothLEAdvertisementAbi : public IInspectableAbi {
    virtual HRESULT STDMETHODCALLTYPE get_Flags(IUnknown** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_Flags(IUnknown* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_LocalName(HSTRING* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_LocalName(HSTRING value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_ServiceUuids(IUnknown** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_ManufacturerData(IVectorManufacturerDataAbi** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_DataSections(IUnknown** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetManufacturerDataByCompanyId(UINT16 companyId, IUnknown** dataList) = 0;
    virtual HRESULT STDMETHODCALLTYPE GetSectionsByType(BYTE type, IUnknown** sectionList) = 0;
};

struct IBluetoothLEAdvertisementReceivedEventArgsAbi : public IInspectableAbi {
    virtual HRESULT STDMETHODCALLTYPE get_RawSignalStrengthInDBm(INT16* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_BluetoothAddress(UINT64* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_AdvertisementType(int* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Timestamp(DateTime* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Advertisement(IBluetoothLEAdvertisementAbi** value) = 0;
};

struct IBluetoothLEAdvertisementWatcherStoppedEventArgsAbi : public IInspectableAbi {
    virtual HRESULT STDMETHODCALLTYPE get_Error(int* value) = 0;
};

struct IReceivedEventHandlerAbi : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Invoke(IUnknown* sender, IBluetoothLEAdvertisementReceivedEventArgsAbi* args) = 0;
};

struct IStoppedEventHandlerAbi : public IUnknown {
    virtual HRESULT STDMETHODCALLTYPE Invoke(IUnknown* sender, IBluetoothLEAdvertisementWatcherStoppedEventArgsAbi* args) = 0;
};

struct IBluetoothLEAdvertisementWatcherAbi : public IInspectableAbi {
    virtual HRESULT STDMETHODCALLTYPE get_MinSamplingInterval(TimeSpan* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_MaxSamplingInterval(TimeSpan* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_MinOutOfRangeTimeout(TimeSpan* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_MaxOutOfRangeTimeout(TimeSpan* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_Status(int* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_ScanningMode(int* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_ScanningMode(int value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_SignalStrengthFilter(IUnknown** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_SignalStrengthFilter(IUnknown* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE get_AdvertisementFilter(IUnknown** value) = 0;
    virtual HRESULT STDMETHODCALLTYPE put_AdvertisementFilter(IUnknown* value) = 0;
    virtual HRESULT STDMETHODCALLTYPE Start() = 0;
    virtual HRESULT STDMETHODCALLTYPE Stop() = 0;
    virtual HRESULT STDMETHODCALLTYPE add_Received(IReceivedEventHandlerAbi* handler, EventRegistrationToken* token) = 0;
    virtual HRESULT STDMETHODCALLTYPE remove_Received(EventRegistrationToken token) = 0;
    virtual HRESULT STDMETHODCALLTYPE add_Stopped(IStoppedEventHandlerAbi* handler, EventRegistrationToken* token) = 0;
    virtual HRESULT STDMETHODCALLTYPE remove_Stopped(EventRegistrationToken token) = 0;
};

} // namespace winrt_abi

namespace {

using namespace winrt_abi;

using PFN_RoInitialize = HRESULT(WINAPI*)(int initType);
using PFN_RoUninitialize = void(WINAPI*)();
using PFN_RoActivateInstance = HRESULT(WINAPI*)(HSTRING activatableClassId, IUnknown** instance);
using PFN_WindowsCreateString = HRESULT(WINAPI*)(LPCWSTR sourceString, UINT32 length, HSTRING* string);
using PFN_WindowsDeleteString = HRESULT(WINAPI*)(HSTRING string);
using PFN_WindowsGetStringRawBuffer = PCWSTR(WINAPI*)(HSTRING string, UINT32* length);

template <typename Fn>
inline Fn LoadProc(HMODULE mod, const char* name) {
    FARPROC p = GetProcAddress(mod, name);
    Fn fn = nullptr;
    std::memcpy(&fn, &p, sizeof(fn));
    return fn;
}

struct CombaseApi {
    HMODULE mod = nullptr;
    PFN_RoInitialize RoInitialize = nullptr;
    PFN_RoUninitialize RoUninitialize = nullptr;
    PFN_RoActivateInstance RoActivateInstance = nullptr;
    PFN_WindowsCreateString WindowsCreateString = nullptr;
    PFN_WindowsDeleteString WindowsDeleteString = nullptr;
    PFN_WindowsGetStringRawBuffer WindowsGetStringRawBuffer = nullptr;

    bool Load() {
        mod = LoadLibraryW(L"combase.dll");
        if (!mod) return false;
        RoInitialize = LoadProc<PFN_RoInitialize>(mod, "RoInitialize");
        RoUninitialize = LoadProc<PFN_RoUninitialize>(mod, "RoUninitialize");
        RoActivateInstance = LoadProc<PFN_RoActivateInstance>(mod, "RoActivateInstance");
        WindowsCreateString = LoadProc<PFN_WindowsCreateString>(mod, "WindowsCreateString");
        WindowsDeleteString = LoadProc<PFN_WindowsDeleteString>(mod, "WindowsDeleteString");
        WindowsGetStringRawBuffer = LoadProc<PFN_WindowsGetStringRawBuffer>(mod, "WindowsGetStringRawBuffer");
        return RoInitialize && RoUninitialize && RoActivateInstance &&
               WindowsCreateString && WindowsDeleteString && WindowsGetStringRawBuffer;
    }

    ~CombaseApi() {
        if (mod) FreeLibrary(mod);
    }
};

inline GUID ToWinGuid(const RawGuid& g) {
    GUID out{};
    out.Data1 = g.data1;
    out.Data2 = g.data2;
    out.Data3 = g.data3;
    std::memcpy(out.Data4, g.data4, 8);
    return out;
}

inline int64_t NowEpochMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

static std::string WideToUtf8(const wchar_t* ws, UINT32 len) {
    if (!ws || len == 0) return {};
    int needed = WideCharToMultiByte(CP_UTF8, 0, ws, static_cast<int>(len), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, ws, static_cast<int>(len), out.data(), needed, nullptr, nullptr);
    return out;
}

class ReceivedHandlerImpl final : public IReceivedEventHandlerAbi {
public:
    ReceivedHandlerImpl(DeviceStore* store,
                        PFN_WindowsGetStringRawBuffer fn_get_buf,
                        PFN_WindowsDeleteString fn_del_str)
        : store_(store), fn_get_buf_(fn_get_buf), fn_del_str_(fn_del_str) {}

    void Detach() { active_.store(false); }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        const GUID kHandler = ToWinGuid(kIidReceivedEventHandler);
        const GUID kAgile = ToWinGuid(kIidIAgileObject);
        if (IsEqualGUID(riid, IID_IUnknown) || IsEqualGUID(riid, kHandler) || IsEqualGUID(riid, kAgile)) {
            *ppv = static_cast<IReceivedEventHandlerAbi*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++ref_count_;
    }

    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = --ref_count_;
        if (r == 0) delete this;
        return r;
    }

    HRESULT STDMETHODCALLTYPE Invoke(IUnknown* /*sender*/, IBluetoothLEAdvertisementReceivedEventArgsAbi* args) override {
        if (!active_.load() || !args || !store_) return S_OK;

        UINT64 addr = 0;
        INT16 rssi = -127;
        if (FAILED(args->get_BluetoothAddress(&addr)) || addr == 0) {
            return S_OK;
        }
        args->get_RawSignalStrengthInDBm(&rssi);

        std::string local_name;
        bool has_company_id = false;
        UINT16 company_id = 0;

        IBluetoothLEAdvertisementAbi* adv = nullptr;
        if (SUCCEEDED(args->get_Advertisement(&adv)) && adv) {
            HSTRING h_name = nullptr;
            if (SUCCEEDED(adv->get_LocalName(&h_name)) && h_name) {
                UINT32 len = 0;
                PCWSTR raw = fn_get_buf_ ? fn_get_buf_(h_name, &len) : nullptr;
                if (raw && len > 0) {
                    local_name = WideToUtf8(raw, len);
                }
                if (fn_del_str_) fn_del_str_(h_name);
            }

            IVectorManufacturerDataAbi* mfg_vec = nullptr;
            if (SUCCEEDED(adv->get_ManufacturerData(&mfg_vec)) && mfg_vec) {
                UINT32 count = 0;
                if (SUCCEEDED(mfg_vec->get_Size(&count)) && count > 0) {
                    IBluetoothLEManufacturerDataAbi* item = nullptr;
                    if (SUCCEEDED(mfg_vec->GetAt(0, &item)) && item) {
                        if (SUCCEEDED(item->get_CompanyId(&company_id))) {
                            has_company_id = true;
                        }
                        item->Release();
                    }
                }
                mfg_vec->Release();
            }
            adv->Release();
        }

        if (!logged_first_.exchange(true)) {
            LogInfo("BLE: received first advertisement from " + FormatMacAddress(addr));
        }

        store_->UpsertBle(addr, local_name, rssi, has_company_id, company_id, NowEpochMs());
        return S_OK;
    }

private:
    std::atomic<ULONG> ref_count_{1};
    std::atomic<bool> active_{true};
    std::atomic<bool> logged_first_{false};
    DeviceStore* store_;
    PFN_WindowsGetStringRawBuffer fn_get_buf_;
    PFN_WindowsDeleteString fn_del_str_;
};

class StoppedHandlerImpl final : public IStoppedEventHandlerAbi {
public:
    using Callback = void(*)(void* ctx, int bt_error);
    StoppedHandlerImpl(void* ctx, Callback cb) : ctx_(ctx), cb_(cb) {}

    void Detach() { active_.store(false); }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        const GUID kHandler = ToWinGuid(kIidStoppedEventHandler);
        const GUID kAgile = ToWinGuid(kIidIAgileObject);
        if (IsEqualGUID(riid, IID_IUnknown) || IsEqualGUID(riid, kHandler) || IsEqualGUID(riid, kAgile)) {
            *ppv = static_cast<IStoppedEventHandlerAbi*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_count_; }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = --ref_count_;
        if (r == 0) delete this;
        return r;
    }

    HRESULT STDMETHODCALLTYPE Invoke(IUnknown* /*sender*/, IBluetoothLEAdvertisementWatcherStoppedEventArgsAbi* args) override {
        if (!active_.load()) return S_OK;
        int err = 0;
        if (args) {
            args->get_Error(&err);
        }
        if (cb_) cb_(ctx_, err);
        return S_OK;
    }

private:
    std::atomic<ULONG> ref_count_{1};
    std::atomic<bool> active_{true};
    void* ctx_;
    Callback cb_;
};

const char* BluetoothErrorToText(int err) {
    switch (err) {
        case 0: return "";
        case 1: return "Bluetooth radio is turned off or unavailable";
        case 2: return "Bluetooth resources busy";
        case 3: return "Bluetooth device not connected";
        case 4: return "Bluetooth adapter error";
        case 5: return "Bluetooth disabled by system policy";
        case 6: return "Bluetooth LE not supported on this adapter";
        case 7: return "Bluetooth disabled by user";
        case 8: return "Bluetooth consent required";
        case 9: return "Bluetooth transport not supported";
        default: return "Bluetooth LE scanner stopped";
    }
}

} // namespace

BleScanner::BleScanner(DeviceStore* store) : store_(store) {
    stop_event_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
}

BleScanner::~BleScanner() {
    Stop();
    if (stop_event_) {
        CloseHandle(static_cast<HANDLE>(stop_event_));
        stop_event_ = nullptr;
    }
}

bool BleScanner::Start() {
    if (running_.load()) return true;
    if (worker_.joinable()) {
        worker_.join();
    }
    stop_requested_.store(false);
    if (stop_event_) ResetEvent(static_cast<HANDLE>(stop_event_));
    SetStatus("Starting BLE scanner...");
    running_.store(true);
    worker_ = std::thread(&BleScanner::WorkerMain, this);
    return true;
}

void BleScanner::Stop() {
    stop_requested_.store(true);
    if (stop_event_) SetEvent(static_cast<HANDLE>(stop_event_));
    if (worker_.joinable()) {
        worker_.join();
    }
    running_.store(false);
}

std::string BleScanner::StatusMessage() const {
    std::lock_guard<std::mutex> lock(status_mutex_);
    return status_msg_;
}

void BleScanner::SetStatus(const std::string& msg) {
    std::lock_guard<std::mutex> lock(status_mutex_);
    status_msg_ = msg;
}

void BleScanner::WorkerMain() {
    CombaseApi api;
    if (!api.Load()) {
        SetStatus("Windows Runtime (combase.dll) unavailable");
        LogError("BLE: failed to load combase.dll");
        running_.store(false);
        return;
    }

    HRESULT hr_ro = api.RoInitialize(1); // RO_INIT_MULTITHREADED
    bool ro_inited = SUCCEEDED(hr_ro);
    if (FAILED(hr_ro) && hr_ro != RPC_E_CHANGED_MODE) {
        SetStatus("Failed to initialize Windows Runtime");
        LogError("BLE: RoInitialize failed");
        running_.store(false);
        return;
    }

    const wchar_t* kClassName = L"Windows.Devices.Bluetooth.Advertisement.BluetoothLEAdvertisementWatcher";
    HSTRING h_class = nullptr;
    HRESULT hr = api.WindowsCreateString(kClassName, static_cast<UINT32>(wcslen(kClassName)), &h_class);
    if (FAILED(hr) || !h_class) {
        SetStatus("Failed to create BLE class string");
        if (ro_inited) api.RoUninitialize();
        running_.store(false);
        return;
    }

    IUnknown* raw_inst = nullptr;
    hr = api.RoActivateInstance(h_class, &raw_inst);
    api.WindowsDeleteString(h_class);

    if (FAILED(hr) || !raw_inst) {
        SetStatus("BLE Advertisement Watcher unavailable on this Windows build");
        LogError("BLE: RoActivateInstance failed");
        if (ro_inited) api.RoUninitialize();
        running_.store(false);
        return;
    }

    IBluetoothLEAdvertisementWatcherAbi* watcher = nullptr;
    const GUID kIidWatcher = ToWinGuid(kIidBluetoothLEAdvertisementWatcher);
    hr = raw_inst->QueryInterface(kIidWatcher, reinterpret_cast<void**>(&watcher));
    raw_inst->Release();

    if (FAILED(hr) || !watcher) {
        SetStatus("Failed to query BLE watcher interface");
        LogError("BLE: QueryInterface(IBluetoothLEAdvertisementWatcher) failed");
        if (ro_inited) api.RoUninitialize();
        running_.store(false);
        return;
    }

    // Active scanning mode (1) requests Scan Response packets containing LocalName.
    watcher->put_ScanningMode(1);

    auto* recv_handler = new ReceivedHandlerImpl(store_, api.WindowsGetStringRawBuffer, api.WindowsDeleteString);
    auto* stop_handler = new StoppedHandlerImpl(this, [](void* ctx, int err) {
        auto* self = static_cast<BleScanner*>(ctx);
        if (err != 0) {
            self->SetStatus(BluetoothErrorToText(err));
            LogError(std::string("BLE watcher stopped: ") + BluetoothErrorToText(err));
        }
    });

    EventRegistrationToken recv_token{0};
    EventRegistrationToken stop_token{0};
    bool has_recv = SUCCEEDED(watcher->add_Received(recv_handler, &recv_token));
    bool has_stop = SUCCEEDED(watcher->add_Stopped(stop_handler, &stop_token));

    hr = watcher->Start();
    if (FAILED(hr)) {
        SetStatus("Bluetooth radio is off or BLE scanning failed to start");
        LogError("BLE: watcher->Start() failed");
    } else {
        SetStatus("BLE active");
        LogInfo("BLE: active advertisement watcher started");
        if (stop_event_) {
            WaitForSingleObject(static_cast<HANDLE>(stop_event_), INFINITE);
        }
        watcher->Stop();
        LogInfo("BLE: advertisement watcher stopped");
    }

    recv_handler->Detach();
    stop_handler->Detach();
    if (has_recv) watcher->remove_Received(recv_token);
    if (has_stop) watcher->remove_Stopped(stop_token);
    recv_handler->Release();
    stop_handler->Release();
    watcher->Release();

    if (ro_inited) {
        api.RoUninitialize();
    }
    running_.store(false);
}

} // namespace beacon
#endif
