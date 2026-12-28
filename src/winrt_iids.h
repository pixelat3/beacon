#pragma once

#include <cstdint>

namespace beacon {

struct RawGuid {
    uint32_t data1;
    uint16_t data2;
    uint16_t data3;
    uint8_t  data4[8];
};

// IAgileObject: {94EA2B94-E9CC-49E0-C0FF-EE64CA8F5B90}
inline constexpr RawGuid kIidIAgileObject = {
    0x94EA2B94u, 0xE9CCu, 0x49E0u, {0xC0, 0xFF, 0xEE, 0x64, 0xCA, 0x8F, 0x5B, 0x90}
};

// IBluetoothLEAdvertisementWatcher: {A6AC336F-F3D3-4297-8D6C-C81EA6623F40}
inline constexpr RawGuid kIidBluetoothLEAdvertisementWatcher = {
    0xA6AC336Fu, 0xF3D3u, 0x4297u, {0x8D, 0x6C, 0xC8, 0x1E, 0xA6, 0x62, 0x3F, 0x40}
};

// IBluetoothLEAdvertisementReceivedEventArgs: {27987DDF-E596-41BE-8D43-9E6731D4A913}
inline constexpr RawGuid kIidBluetoothLEAdvertisementReceivedEventArgs = {
    0x27987DDFu, 0xE596u, 0x41BEu, {0x8D, 0x43, 0x9E, 0x67, 0x31, 0xD4, 0xA9, 0x13}
};

// IBluetoothLEAdvertisement: {066FB2B7-33D1-4E7D-8367-CF81D0F79653}
inline constexpr RawGuid kIidBluetoothLEAdvertisement = {
    0x066FB2B7u, 0x33D1u, 0x4E7Du, {0x83, 0x67, 0xCF, 0x81, 0xD0, 0xF7, 0x96, 0x53}
};

// IBluetoothLEManufacturerData: {912DBA18-6963-4533-B061-4694DAFB34E5}
inline constexpr RawGuid kIidBluetoothLEManufacturerData = {
    0x912DBA18u, 0x6963u, 0x4533u, {0xB0, 0x61, 0x46, 0x94, 0xDA, 0xFB, 0x34, 0xE5}
};

// IBluetoothLEAdvertisementWatcherStoppedEventArgs: {DD40F84D-E7B9-43E3-9C04-0685D085FD8C}
inline constexpr RawGuid kIidBluetoothLEAdvertisementWatcherStoppedEventArgs = {
    0xDD40F84Du, 0xE7B9u, 0x43E3u, {0x9C, 0x04, 0x06, 0x85, 0xD0, 0x85, 0xFD, 0x8C}
};

// Parameterized WinRT IIDs verified via RFC 4122 v5 SHA-1 over WinRT pinterface namespace {11f47ad5-7b73-42c0-abae-878b1e16adee}:
// ITypedEventHandler<BluetoothLEAdvertisementWatcher*, BluetoothLEAdvertisementReceivedEventArgs*>
// => {90EB4ECA-D465-5EA0-A61C-033C8C5ECEF2}
inline constexpr RawGuid kIidReceivedEventHandler = {
    0x90EB4ECAu, 0xD465u, 0x5EA0u, {0xA6, 0x1C, 0x03, 0x3C, 0x8C, 0x5E, 0xCE, 0xF2}
};

// ITypedEventHandler<BluetoothLEAdvertisementWatcher*, BluetoothLEAdvertisementWatcherStoppedEventArgs*>
// => {9936A4DB-DC99-55C3-9E9B-BF4854BD9EAB}
inline constexpr RawGuid kIidStoppedEventHandler = {
    0x9936A4DBu, 0xDC99u, 0x55C3u, {0x9E, 0x9B, 0xBF, 0x48, 0x54, 0xBD, 0x9E, 0xAB}
};

// IVector<BluetoothLEManufacturerData*>
// => {52D75B45-1D24-5EEB-BABB-65EFFAE45E46}
inline constexpr RawGuid kIidVectorManufacturerData = {
    0x52D75B45u, 0x1D24u, 0x5EEBu, {0xBA, 0xBB, 0x65, 0xEF, 0xFA, 0xE4, 0x5E, 0x46}
};

} // namespace beacon
