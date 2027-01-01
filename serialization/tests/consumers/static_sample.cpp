// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include <dds/serialization/SlotSerializationPlan.h>
#include <array>

bool serialization_check() {
    using namespace dds::serialization;
    struct Sample { uint32_t value = 0; };
    const SlotSerializationPlan plan{SerializationSchema({{7,Kind::U32,0}}),{{7,Kind::U32}}};
    const Sample src{0x01020304u};
    const std::array<ReadField,1> slots{&src.value};
    Octets wire;
    Options options;
    size_t size = 0;
    Sample dst;
    return plan.serialize(slots.data(), slots.size(), options, wire) &&
           wire == Octets{0,1,0,0,4,3,2,1} &&
           plan.serialized_size(slots.data(), slots.size(), options, size) && size == wire.size() &&
           plan.deserialize(dst, options, Trust::Untrusted, wire.data(), wire.size(),
                            [] { return Sample{}; }, [](Sample& s) { return std::array<WriteField,1>{&s.value}; }) &&
           dst.value == src.value;
}
#ifndef DDS_CONSUMER_NO_MAIN
int main() { return serialization_check() ? 0 : 1; }
#endif
