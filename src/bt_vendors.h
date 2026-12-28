#pragma once

#include <cstdint>
#include <string>

namespace beacon {

// Returns a human-readable vendor name for a Bluetooth SIG Company Identifier,
// or empty string if unknown.
std::string LookupVendorByCompanyId(uint16_t company_id);

} // namespace beacon
