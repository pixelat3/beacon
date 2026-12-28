#include "bt_vendors.h"
#include "device_store.h"
#include "settings.h"
#include "version.h"
#include "winrt_iids.h"

#include <cstdio>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

using namespace beacon;

namespace {

int g_passed = 0;
int g_failed = 0;

void Check(bool cond, const char* name) {
    if (cond) {
        ++g_passed;
    } else {
        ++g_failed;
        std::cerr << "[FAIL] " << name << "\n";
    }
}

void TestMacFormatting() {
    Check(FormatMacAddress(0xAABBCCDDEEFFULL) == "AA:BB:CC:DD:EE:FF", "MAC full uppercase");
    Check(FormatMacAddress(0x001122334455ULL) == "00:11:22:33:44:55", "MAC leading zero");
    Check(FormatMacAddress(0x000000000001ULL) == "00:00:00:00:00:01", "MAC mostly zeros");
    Check(FormatMacAddress(0xFFFF010203040506ULL) == "01:02:03:04:05:06", "MAC masks upper 16 bits");
    Check(NormalizeMacForSearch("aa:bb-cc dd:EE:ff") == "AABBCCDDEEFF", "Normalize MAC strips separators & uppercases");
    Check(NormalizeMacForSearch("aabbcc") == "AABBCC", "Normalize MAC bare hex");
    Check(ContainsIgnoreCase("SwitchBot Meter", "switchbot"), "ContainsIgnoreCase match");
    Check(ContainsIgnoreCase("ESP32_Beacon", "BEACON"), "ContainsIgnoreCase uppercase needle");
    Check(!ContainsIgnoreCase("Govee H5075", "Xiaomi"), "ContainsIgnoreCase non-match");
    Check(ContainsIgnoreCase("Anything", ""), "ContainsIgnoreCase empty needle");
}

void TestSignalBarsAndLastSeen() {
    Check(RssiToSignalBars(-40, true) == 4, "RSSI -40 => 4 bars");
    Check(RssiToSignalBars(-55, true) == 4, "RSSI -55 => 4 bars");
    Check(RssiToSignalBars(-56, true) == 3, "RSSI -56 => 3 bars");
    Check(RssiToSignalBars(-70, true) == 3, "RSSI -70 => 3 bars");
    Check(RssiToSignalBars(-71, true) == 2, "RSSI -71 => 2 bars");
    Check(RssiToSignalBars(-85, true) == 2, "RSSI -85 => 2 bars");
    Check(RssiToSignalBars(-86, true) == 1, "RSSI -86 => 1 bar");
    Check(RssiToSignalBars(-99, true) == 1, "RSSI -99 => 1 bar");
    Check(RssiToSignalBars(-100, true) == 0, "RSSI -100 => 0 bars");
    Check(RssiToSignalBars(-45, false) == 0, "No RSSI => 0 bars");

    Check(FormatLastSeen(-50) == "Just now", "LastSeen negative");
    Check(FormatLastSeen(0) == "Just now", "LastSeen 0ms");
    Check(FormatLastSeen(1999) == "Just now", "LastSeen 1.9s");
    Check(FormatLastSeen(5000) == "5s ago", "LastSeen 5s");
    Check(FormatLastSeen(125000) == "2m ago", "LastSeen 2m");
    Check(FormatLastSeen(7200000) == "2h ago", "LastSeen 2h");
}

void TestVendorLookup() {
    Check(LookupVendorByCompanyId(0x004C) == "Apple", "Vendor Apple");
    Check(LookupVendorByCompanyId(0x0006) == "Microsoft", "Vendor Microsoft");
    Check(LookupVendorByCompanyId(0x00E0) == "Google", "Vendor Google");
    Check(LookupVendorByCompanyId(0x0075) == "Samsung", "Vendor Samsung");
    Check(LookupVendorByCompanyId(0x02E5) == "Espressif", "Vendor Espressif");
    Check(LookupVendorByCompanyId(0x0969) == "SwitchBot", "Vendor SwitchBot");
    Check(LookupVendorByCompanyId(0xEC88) == "Govee", "Vendor Govee");
    Check(LookupVendorByCompanyId(0x038F) == "Xiaomi", "Vendor Xiaomi");
    Check(LookupVendorByCompanyId(0x0499) == "Ruuvi", "Vendor Ruuvi");
    Check(LookupVendorByCompanyId(0x0BA9) == "Shelly", "Vendor Shelly");
    Check(LookupVendorByCompanyId(0x0059) == "Nordic", "Vendor Nordic");
    Check(LookupVendorByCompanyId(0x067C) == "Tile", "Vendor Tile");
    Check(LookupVendorByCompanyId(0xFFFF).empty(), "Vendor unknown returns empty");
}

void TestDeviceStoreUpsertAndMerge() {
    DeviceStore store;
    Check(store.Revision() == 0, "Initial revision 0");

    store.UpsertBle(0, "Ignored", -50, false, 0, 1000);
    Check(store.Stats().total == 0, "Zero BLE MAC ignored");
    store.UpsertClassic(0, "Ignored", true, false, 1000);
    Check(store.Stats().total == 0, "Zero Classic MAC ignored");

    store.UpsertBle(0xA4C138112233ULL, "  Govee_H5075  ", -62, true, 0xEC88, 1000);
    Check(store.Stats().total == 1, "1 BLE device added");
    Check(store.Stats().ble_count == 1, "ble_count == 1");

    store.UpsertBle(0xA4C138112233ULL, "", -58, true, 0xEC88, 2500);
    auto list = store.Query("", false, SortMode::kSignal);
    Check(list.size() == 1, "Deduplicated by MAC");
    Check(list[0].name == "Govee_H5075", "Preserved name across empty-name packet");
    Check(list[0].mac_str == "A4:C1:38:11:22:33", "Formatted MAC stored");
    Check(list[0].vendor == "Govee", "Vendor decoded");
    Check(list[0].rssi == -58, "RSSI updated to latest");
    Check(list[0].seen_count == 2, "seen_count incremented");
    Check(list[0].first_seen_ms == 1000 && list[0].last_seen_ms == 2500, "Timestamps updated");

    store.UpsertClassic(0xA4C138112233ULL, "", true, true, 3000);
    list = store.Query("", false, SortMode::kSignal);
    Check(list[0].type == DeviceType::kDual, "BLE + Classic merged to Dual");
    Check(list[0].paired && list[0].connected, "Classic paired & connected flags merged");
    Check(store.Stats().dual_count == 1 && store.Stats().ble_count == 0, "Stats reflect Dual");

    store.UpsertClassic(0x112233445566ULL, "Sony WH-1000XM5", true, false, 3100);
    Check(store.Stats().classic_count == 1, "Classic device counted");
    store.UpsertBle(0x112233445566ULL, "", -49, true, 0x012D, 3200);
    auto q2 = store.Query("112233445566", false, SortMode::kSignal);
    Check(q2.size() == 1 && q2[0].type == DeviceType::kDual, "Classic + BLE merged to Dual");
    Check(q2[0].name == "Sony WH-1000XM5", "Classic name preserved after BLE merge");
    Check(q2[0].vendor == "Sony", "BLE vendor added to Dual device");

    uint64_t rev_before = store.Revision();
    store.Clear();
    Check(store.Stats().total == 0, "Clear removes all devices");
    Check(store.Revision() > rev_before, "Clear bumps revision");
}

void TestFilteringAndSorting() {
    DeviceStore store;
    store.UpsertBle(0x000000000001ULL, "", -45, true, 0x004C, 1000);
    store.UpsertBle(0x000000000002ULL, "SwitchBot Bot", -68, true, 0x0969, 3000);
    store.UpsertBle(0x000000000003ULL, "aqara sensor", -82, true, 0x08A4, 2000);
    store.UpsertClassic(0xAABBCC000004ULL, "Keychron K2", true, false, 2500);

    auto named_only = store.Query("", true, SortMode::kSignal);
    Check(named_only.size() == 3, "hide_unnamed filters out unnamed device");

    auto by_sig = store.Query("", false, SortMode::kSignal);
    Check(by_sig.size() == 4, "All 4 returned");
    Check(by_sig[0].address == 1, "Signal sort #1: -45");
    Check(by_sig[1].address == 2, "Signal sort #2: -68");
    Check(by_sig[2].address == 3, "Signal sort #3: -82");
    Check(by_sig[3].address == 0xAABBCC000004ULL, "Signal sort #4: Classic without RSSI");

    auto by_rec = store.Query("", false, SortMode::kRecent);
    Check(by_rec[0].address == 2, "Recent sort #1: 3000ms");
    Check(by_rec[1].address == 0xAABBCC000004ULL, "Recent sort #2: 2500ms");
    Check(by_rec[2].address == 3, "Recent sort #3: 2000ms");
    Check(by_rec[3].address == 1, "Recent sort #4: 1000ms");

    auto by_name = store.Query("", false, SortMode::kName);
    Check(by_name[0].name == "aqara sensor", "Name sort #1: aqara sensor");
    Check(by_name[1].name == "Keychron K2", "Name sort #2: Keychron K2");
    Check(by_name[2].name == "SwitchBot Bot", "Name sort #3: SwitchBot Bot");
    Check(by_name[3].name.empty(), "Name sort #4: unnamed last");

    auto by_vendor = store.Query("apple", false, SortMode::kSignal);
    Check(by_vendor.size() == 1 && by_vendor[0].address == 1, "Search by vendor (case-insensitive)");

    auto by_mac = store.Query("aa-bb-cc", false, SortMode::kSignal);
    Check(by_mac.size() == 1 && by_mac[0].name == "Keychron K2", "Search by hyphenated MAC prefix");

    auto by_colon = store.Query("AA:BB:CC:00", false, SortMode::kSignal);
    Check(by_colon.size() == 1 && by_colon[0].name == "Keychron K2", "Search by colon MAC prefix");
}

void TestSettingsRoundTrip() {
    AppSettings def;
    Check(def.dark_theme == true, "Default dark_theme is true");
    Check(def.hide_unnamed == false, "Default hide_unnamed is false");
    Check(def.sort_mode == SortMode::kSignal, "Default sort_mode is Signal");

    AppSettings custom;
    custom.dark_theme = false;
    custom.hide_unnamed = true;
    custom.sort_mode = SortMode::kName;

    std::string serialized = SerializeSettings(custom);
    AppSettings parsed = ParseSettings(serialized);
    Check(parsed.dark_theme == false, "Round-trip dark_theme=false");
    Check(parsed.hide_unnamed == true, "Round-trip hide_unnamed=true");
    Check(parsed.sort_mode == SortMode::kName, "Round-trip sort_mode=name");

    AppSettings partial = ParseSettings("# comment\n[Beacon]\nsort_mode = recent\ndark_theme = invalid\n");
    Check(partial.dark_theme == true, "Invalid bool falls back to default");
    Check(partial.sort_mode == SortMode::kRecent, "Whitespace-trimmed sort_mode=recent");
}

void TestWinRtIids() {
    Check(kIidReceivedEventHandler.data1 == 0x90EB4ECAu, "ReceivedHandler Data1");
    Check(kIidReceivedEventHandler.data2 == 0xD465u, "ReceivedHandler Data2");
    Check(kIidReceivedEventHandler.data3 == 0x5EA0u, "ReceivedHandler Data3");
    const uint8_t expected_d4[8] = {0xA6, 0x1C, 0x03, 0x3C, 0x8C, 0x5E, 0xCE, 0xF2};
    Check(std::memcmp(kIidReceivedEventHandler.data4, expected_d4, 8) == 0, "ReceivedHandler Data4");

    Check(kIidStoppedEventHandler.data1 == 0x9936A4DBu, "StoppedHandler Data1");
    Check(kIidStoppedEventHandler.data2 == 0xDC99u, "StoppedHandler Data2");
    Check(kIidStoppedEventHandler.data3 == 0x55C3u, "StoppedHandler Data3");

    Check(kIidVectorManufacturerData.data1 == 0x52D75B45u, "VectorManufacturerData Data1");
    Check(kIidVectorManufacturerData.data2 == 0x1D24u, "VectorManufacturerData Data2");
    Check(kIidVectorManufacturerData.data3 == 0x5EEBu, "VectorManufacturerData Data3");

    Check(kIidBluetoothLEAdvertisementWatcher.data1 == 0xA6AC336Fu, "Watcher IID Data1");
    Check(kIidIAgileObject.data1 == 0x94EA2B94u, "IAgileObject IID Data1");

    Check(std::string(kAppVersion) == "0.1.0", "App version is 0.1.0");
    Check(std::string(kAppVersionTag) == "v0.1.0", "App version tag is v0.1.0");
}

} // namespace

int main() {
    TestMacFormatting();
    TestSignalBarsAndLastSeen();
    TestVendorLookup();
    TestDeviceStoreUpsertAndMerge();
    TestFilteringAndSorting();
    TestSettingsRoundTrip();
    TestWinRtIids();

    std::cout << "Beacon unit tests: " << g_passed << " passed, " << g_failed << " failed.\n";
    return g_failed == 0 ? 0 : 1;
}
