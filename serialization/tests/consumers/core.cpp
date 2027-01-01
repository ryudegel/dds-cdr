// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include <dds/cdr/CdrBuffer.h>
#include <dds/cdr/Encapsulation.h>
#include <cstdint>
#include <vector>

bool core_check() {
    using namespace dds::cdr;
    CdrBuffer b(CdrVersion::XCDR1, Endianness::LITTLE);
    const uint32_t value = 0x01020304u;
    return write_encapsulation(b, Encoding::PLAIN, WireContext::RTPS) &&
           b.write_scalar(&value, sizeof(value)) && finish_rtps_encapsulation(b) &&
           b.bytes() == std::vector<uint8_t>{0,1,0,0,4,3,2,1};
}
#ifndef DDS_CONSUMER_NO_MAIN
int main() { return core_check() ? 0 : 1; }
#endif
