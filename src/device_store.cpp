#include "device_store.h"
#include "bt_vendors.h"

#include <algorithm>
#include <cctype>
#include <cstdio>

namespace beacon {

std::string FormatMacAddress(uint64_t address) {
    char buf[18];
    std::snprintf(
        buf, sizeof(buf),
        "%02X:%02X:%02X:%02X:%02X:%02X",
        static_cast<unsigned>((address >> 40) & 0xFFu),
        static_cast<unsigned>((address >> 32) & 0xFFu),
        static_cast<unsigned>((address >> 24) & 0xFFu),
        static_cast<unsigned>((address >> 16) & 0xFFu),
        static_cast<unsigned>((address >> 8) & 0xFFu),
        static_cast<unsigned>(address & 0xFFu));
    return std::string(buf);
}

std::string NormalizeMacForSearch(const std::string& input) {
    std::string out;
    out.reserve(input.size());
    for (unsigned char ch : input) {
        if (ch == ':' || ch == '-' || ch == ' ') {
            continue;
        }
        out.push_back(static_cast<char>(std::toupper(ch)));
    }
    return out;
}

bool ContainsIgnoreCase(const std::string& haystack, const std::string& needle) {
    if (needle.empty()) {
        return true;
    }
    if (haystack.size() < needle.size()) {
        return false;
    }
    auto it = std::search(
        haystack.begin(), haystack.end(),
        needle.begin(), needle.end(),
        [](unsigned char a, unsigned char b) {
            return std::tolower(a) == std::tolower(b);
        });
    return it != haystack.end();
}

int RssiToSignalBars(int16_t rssi, bool has_rssi) {
    if (!has_rssi) {
        return 0;
    }
    if (rssi >= -55) return 4;
    if (rssi >= -70) return 3;
    if (rssi >= -85) return 2;
    if (rssi > -100) return 1;
    return 0;
}

std::string FormatLastSeen(int64_t delta_ms) {
    if (delta_ms < 0) delta_ms = 0;
    if (delta_ms < 2000) return "Just now";
    int64_t secs = delta_ms / 1000;
    if (secs < 60) {
        return std::to_string(secs) + "s ago";
    }
    int64_t mins = secs / 60;
    if (mins < 60) {
        return std::to_string(mins) + "m ago";
    }
    int64_t hours = mins / 60;
    return std::to_string(hours) + "h ago";
}

static std::string TrimWhitespace(const std::string& s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return s.substr(start, end - start);
}

void DeviceStore::UpsertBle(uint64_t address,
                            const std::string& local_name,
                            int16_t rssi,
                            bool has_company_id,
                            uint16_t company_id,
                            int64_t now_ms) {
    const uint64_t masked = address & 0x0000FFFFFFFFFFFFULL;
    if (masked == 0) {
        return;
    }
    const std::string clean_name = TrimWhitespace(local_name);

    std::lock_guard<std::mutex> lock(mutex_);
    auto it = devices_.find(masked);
    if (it == devices_.end()) {
        BluetoothDevice dev;
        dev.address = masked;
        dev.mac_str = FormatMacAddress(masked);
        dev.name = clean_name;
        dev.type = DeviceType::kBle;
        dev.rssi = rssi;
        dev.has_rssi = true;
        if (has_company_id) {
            dev.has_company_id = true;
            dev.company_id = company_id;
            dev.vendor = LookupVendorByCompanyId(company_id);
        }
        dev.first_seen_ms = now_ms;
        dev.last_seen_ms = now_ms;
        dev.seen_count = 1;
        devices_.emplace(masked, std::move(dev));
    } else {
        BluetoothDevice& dev = it->second;
        if (dev.type == DeviceType::kClassic) {
            dev.type = DeviceType::kDual;
        }
        // Preserve previously discovered name if this packet has no LocalName.
        if (!clean_name.empty()) {
            dev.name = clean_name;
        }
        dev.rssi = rssi;
        dev.has_rssi = true;
        if (has_company_id) {
            dev.has_company_id = true;
            dev.company_id = company_id;
            std::string looked_up = LookupVendorByCompanyId(company_id);
            if (!looked_up.empty()) {
                dev.vendor = std::move(looked_up);
            }
        }
        dev.last_seen_ms = now_ms;
        dev.seen_count += 1;
    }
    ++revision_;
}

void DeviceStore::UpsertClassic(uint64_t address,
                                const std::string& name,
                                bool paired,
                                bool connected,
                                int64_t now_ms) {
    const uint64_t masked = address & 0x0000FFFFFFFFFFFFULL;
    if (masked == 0) {
        return;
    }
    const std::string clean_name = TrimWhitespace(name);

    std::lock_guard<std::mutex> lock(mutex_);
    auto it = devices_.find(masked);
    if (it == devices_.end()) {
        BluetoothDevice dev;
        dev.address = masked;
        dev.mac_str = FormatMacAddress(masked);
        dev.name = clean_name;
        dev.type = DeviceType::kClassic;
        dev.has_rssi = false;
        dev.rssi = -127;
        dev.paired = paired;
        dev.connected = connected;
        dev.first_seen_ms = now_ms;
        dev.last_seen_ms = now_ms;
        dev.seen_count = 1;
        devices_.emplace(masked, std::move(dev));
    } else {
        BluetoothDevice& dev = it->second;
        if (dev.type == DeviceType::kBle) {
            dev.type = DeviceType::kDual;
        }
        if (!clean_name.empty()) {
            dev.name = clean_name;
        }
        dev.paired = dev.paired || paired;
        dev.connected = connected;
        dev.last_seen_ms = now_ms;
        dev.seen_count += 1;
    }
    ++revision_;
}

void DeviceStore::Clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    devices_.clear();
    ++revision_;
}

std::vector<BluetoothDevice> DeviceStore::Query(const std::string& search_query,
                                                bool hide_unnamed,
                                                SortMode sort_mode) const {
    const std::string query = TrimWhitespace(search_query);
    const std::string norm_query = NormalizeMacForSearch(query);

    std::vector<BluetoothDevice> result;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        result.reserve(devices_.size());
        for (const auto& kv : devices_) {
            const BluetoothDevice& dev = kv.second;
            if (hide_unnamed && dev.name.empty()) {
                continue;
            }
            if (!query.empty()) {
                bool match = ContainsIgnoreCase(dev.name, query) ||
                             ContainsIgnoreCase(dev.vendor, query) ||
                             ContainsIgnoreCase(dev.mac_str, query);
                if (!match && !norm_query.empty()) {
                    const std::string norm_mac = NormalizeMacForSearch(dev.mac_str);
                    match = (norm_mac.find(norm_query) != std::string::npos);
                }
                if (!match) {
                    continue;
                }
            }
            result.push_back(dev);
        }
    }

    auto cmp_name_ci = [](const std::string& a, const std::string& b) {
        const size_t n = std::min(a.size(), b.size());
        for (size_t i = 0; i < n; ++i) {
            int ca = std::tolower(static_cast<unsigned char>(a[i]));
            int cb = std::tolower(static_cast<unsigned char>(b[i]));
            if (ca != cb) return ca < cb;
        }
        return a.size() < b.size();
    };

    switch (sort_mode) {
        case SortMode::kSignal:
            std::sort(result.begin(), result.end(), [&](const BluetoothDevice& a, const BluetoothDevice& b) {
                if (a.has_rssi != b.has_rssi) return a.has_rssi > b.has_rssi;
                if (a.has_rssi && a.rssi != b.rssi) return a.rssi > b.rssi;
                if (a.last_seen_ms != b.last_seen_ms) return a.last_seen_ms > b.last_seen_ms;
                return a.address < b.address;
            });
            break;
        case SortMode::kRecent:
            std::sort(result.begin(), result.end(), [&](const BluetoothDevice& a, const BluetoothDevice& b) {
                if (a.last_seen_ms != b.last_seen_ms) return a.last_seen_ms > b.last_seen_ms;
                if (a.has_rssi != b.has_rssi) return a.has_rssi > b.has_rssi;
                if (a.has_rssi && a.rssi != b.rssi) return a.rssi > b.rssi;
                return a.address < b.address;
            });
            break;
        case SortMode::kName:
            std::sort(result.begin(), result.end(), [&](const BluetoothDevice& a, const BluetoothDevice& b) {
                const bool a_named = !a.name.empty();
                const bool b_named = !b.name.empty();
                if (a_named != b_named) return a_named > b_named;
                if (a_named && a.name != b.name) return cmp_name_ci(a.name, b.name);
                return a.mac_str < b.mac_str;
            });
            break;
    }

    return result;
}

DeviceStats DeviceStore::Stats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    DeviceStats st;
    st.total = devices_.size();
    for (const auto& kv : devices_) {
        switch (kv.second.type) {
            case DeviceType::kBle: ++st.ble_count; break;
            case DeviceType::kClassic: ++st.classic_count; break;
            case DeviceType::kDual: ++st.dual_count; break;
        }
    }
    return st;
}

uint64_t DeviceStore::Revision() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return revision_;
}

} // namespace beacon
