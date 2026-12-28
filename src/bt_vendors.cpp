#include "bt_vendors.h"

#include <unordered_map>

namespace beacon {

std::string LookupVendorByCompanyId(uint16_t company_id) {
    // Official Bluetooth SIG Assigned Numbers — Company Identifiers
    // Curated for common consumer & Home Assistant / smart-home BLE devices.
    static const std::unordered_map<uint16_t, const char*> kVendors = {
        {0x0002, "Intel"},
        {0x0006, "Microsoft"},
        {0x000A, "Qualcomm"},
        {0x000D, "Texas Instruments"},
        {0x000F, "Broadcom"},
        {0x001D, "Qualcomm"},
        {0x0025, "NXP"},
        {0x0030, "STMicroelectronics"},
        {0x0046, "MediaTek"},
        {0x004C, "Apple"},
        {0x0057, "Harman / JBL"},
        {0x0059, "Nordic"},
        {0x005D, "Realtek"},
        {0x0075, "Samsung"},
        {0x0087, "Garmin"},
        {0x009E, "Bose"},
        {0x00C4, "LG"},
        {0x00D2, "Dialog"},
        {0x00DA, "Logitech"},
        {0x00E0, "Google"},
        {0x010F, "B&O"},
        {0x012D, "Sony"},
        {0x0131, "Cypress"},
        {0x013A, "HP"},
        {0x0157, "Anhui Huami"},
        {0x0171, "Amazon"},
        {0x018E, "Google LLC"},
        {0x01A9, "Canon"},
        {0x01AB, "Meta"},
        {0x01DA, "Logitech"},
        {0x022B, "Tesla"},
        {0x02E5, "Espressif"},
        {0x02FF, "Silicon Labs"},
        {0x0310, "SGL"},
        {0x038F, "Xiaomi"},
        {0x0397, "Lego"},
        {0x0499, "Ruuvi"},
        {0x04C6, "Nintendo"},
        {0x0528, "Lunera"},
        {0x058E, "Meta"},
        {0x0590, "Pur3"},
        {0x05A7, "Sonos"},
        {0x05B9, "iRobot"},
        {0x05C8, "August"},
        {0x060F, "Signify / Hue"},
        {0x0642, "Sennheiser"},
        {0x067C, "Tile"},
        {0x068E, "Razer"},
        {0x06D5, "Sensirion"},
        {0x072F, "OnePlus"},
        {0x079A, "GuangDong Oppo"},
        {0x07D0, "Tuya"},
        {0x0822, "Shenzhen Goodix"},
        {0x08AA, "Nothing"},
        {0x0969, "SwitchBot"},
        {0x0A90, "Shelly"},
        {0x0B05, "ASUS"},
        {0x0BA9, "Shelly"},
        {0x0C3E, "Govee"},
        {0x0D00, "Inkbird"},
        {0x1000, "ThermoPro"},
        {0x117C, "IKEA"},
        {0x2702, "Govee"},
        {0x8801, "Govee"},
        {0xEC88, "Govee"},
        {0x00DC, "Procter & Gamble"},
        {0x015D, "Estimote"},
        {0x019A, "Fitbit"},
        {0x0211, "Telink"},
        {0x026B, "Dyson"},
        {0x027D, "Huawei"},
        {0x0307, "Anker"},
        {0x0477, "Corsair"},
        {0x055D, "Valve"},
        {0x0767, "Qingping"},
        {0x08A4, "Aqara"},
        {0x0958, "Yale"},
    };

    auto it = kVendors.find(company_id);
    if (it != kVendors.end()) {
        return it->second;
    }
    return {};
}

} // namespace beacon
