// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include <dds/serialization/SerializationPlan.h>

namespace dds::serialization {
// Experimental FINAL access plan. Layout is in consumer slot order; member
// IDs are resolved once at construction, never looked up on the wire hot path.
// Does not define a new dynamic data model or any DSS-specific annotation.
struct SlotDescriptor {
    uint32_t id;
    Kind kind;
};
class SlotSerializationPlan {
public:
    SlotSerializationPlan(SerializationSchema schema, std::vector<SlotDescriptor> layout);
    // Views must describe the bound layout, remain live during this call and
    // not be concurrently mutated. Type tags/nulls are checked at execution;
    // same-kind semantic identity and pointer ownership are consumer contracts.
    bool serialize(const ReadField* slots, size_t count, const Options& options, Octets& out) const;
    bool serialize(const ReadField* slots, size_t count, SerializationWorkspace& workspace, Octets& out) const;
    bool serialized_size(const ReadField* slots, size_t count, const Options& options, size_t& out) const;
    // Slots must refer to independent staging objects, not the published sample
    // or borrowed input. A failed decode may change the stage.
    bool decode_stage(const WriteField* slots, size_t count, const Options& options,
                      Trust trust, const uint8_t* input, size_t size) const;
    template<class T, class Factory, class Bind>
    bool deserialize(T& destination, const Options& options, Trust trust,
                     const uint8_t* input, size_t size, Factory make_stage, Bind bind_stage) const {
        static_assert(std::is_nothrow_swappable_v<T>, "publication must not throw");
        T stage = make_stage();
        const auto slots = bind_stage(stage);
        if (!decode_stage(slots.data(), slots.size(), options, trust, input, size)) return false;
        using std::swap;
        swap(destination, stage);
        return true;
    }
private:
    SerializationPlan plan_;
    size_t slot_count_;
    std::vector<size_t> wire_to_slot_;
};
}
