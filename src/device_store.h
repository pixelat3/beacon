#pragma once

#include <cstdint>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace beacon {

enum class DeviceType {
    kBle = 0,
    kClassic = 1,
    kDual = 2,
};

enum class SortMode {
    kSignal = 0,
    kRecent = 1,
    kName = 2,
};

struct BluetoothDevice {
    uint64_t address = 0;
    std::string mac_str;        // "AA:BB:CC:DD:EE:FF"
    std::string name;           // Empty if unnamed
    std::string vendor;         // Decoded Bluetooth SIG vendor, or empty
    uint16_t company_id = 0;
    bool has_company_id = false;
    DeviceType type = DeviceType::kBle;
    int16_t rssi = -127;
    bool has_rssi = false;
    bool paired = false;
    bool connected = false;
    int64_t first_seen_ms = 0;
    int64_t last_seen_ms = 0;
    uint32_t seen_count = 0;
};

struct DeviceStats {
    size_t total = 0;
    size_t ble_count = 0;
    size_t classic_count = 0;
    size_t dual_count = 0;
};

// Format 48-bit Bluetooth address into uppercase "AA:BB:CC:DD:EE:FF" (Home Assistant format).
std::string FormatMacAddress(uint64_t address);

// Normalize a MAC string or query by stripping ':', '-', ' ' and uppercasing.
std::string NormalizeMacForSearch(const std::string& input);

// Case-insensitive ASCII substring match.
bool ContainsIgnoreCase(const std::string& haystack, const std::string& needle);

// Map RSSI (dBm) to 0..4 signal bars.
// >= -55 => 4 (strong), >= -70 => 3 (good), >= -85 => 2 (fair), > -100 => 1 (weak), else 0.
int RssiToSignalBars(int16_t rssi, bool has_rssi);

// Format relative "last seen" text given delta in milliseconds.
std::string FormatLastSeen(int64_t delta_ms);

class DeviceStore {
public:
    void UpsertBle(uint64_t address,
                   const std::string& local_name,
                   int16_t rssi,
                   bool has_company_id,
                   uint16_t company_id,
                   int64_t now_ms);

    void UpsertClassic(uint64_t address,
                       const std::string& name,
                       bool paired,
                       bool connected,
                       int64_t now_ms);

    void Clear();

    std::vector<BluetoothDevice> Query(const std::string& search_query,
                                       bool hide_unnamed,
                                       SortMode sort_mode) const;

    DeviceStats Stats() const;

    uint64_t Revision() const;

private:
    mutable std::mutex mutex_;
    std::unordered_map<uint64_t, BluetoothDevice> devices_;
    uint64_t revision_ = 0;
};

} // namespace beacon
