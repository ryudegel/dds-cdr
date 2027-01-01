// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include <dds/cdr/CdrBuffer.h> // Public representation enums.
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include <utility>
#include <type_traits>
#include <variant>
#include <stdexcept>

namespace dds::serialization {
// Implementation-specific wire execution schema, not OMG TypeDescriptor.
// Currently supports only FINAL aggregates; APPENDABLE/MUTABLE are not implemented.
enum class Kind { U32, U64, String, Octets, Bool, I8, U8, I16, U16, I32, I64,
                  F32, F64, F128, Char8, Char16, Enum, Bitmask, WString, PrimitiveArray, PrimitiveSequence };
struct Member {
    uint32_t id;
    Kind kind;
    size_t bound; // String bytes, WString UTF-16 units, Octets elements; 0 for scalars.
    unsigned bit_bound = 0; // Enum 1..32, Bitmask 1..64; otherwise 0.
    Kind element = Kind::Octets; // Bulk collection element; otherwise sentinel.
};
struct Representations {
    bool xcdr1 = true;
    bool xcdr2 = true;
    bool allows(cdr::CdrVersion version) const noexcept {
        switch (version) {
        case cdr::CdrVersion::XCDR1: return xcdr1;
        case cdr::CdrVersion::XCDR2: return xcdr2;
        }
        return false;
    }
};
class SerializationSchema {
public:
    explicit SerializationSchema(std::vector<Member> members, Representations allowed = {});
    const std::vector<Member>& members() const noexcept { return members_; }
    bool allows(cdr::CdrVersion version) const noexcept { return allowed_.allows(version); }
private:
    std::vector<Member> members_;
    Representations allowed_;
};
// Legacy trusted access (original four kinds only). Prefer TypedSerializationPlan.
struct Access {
    const void* (*get)(const void*, uint32_t);
    void* (*edit)(void*, uint32_t);
};
using Octets = std::vector<uint8_t>;
// Canonical MSB-first binary128 bits, not the platform long double ABI.
using Float128 = std::array<uint8_t, 16>;
// Enum uses int32_t, Bitmask uint64_t, Char8 uint8_t, Char16 char16_t.
// Semantic identity and valid declared enumerators remain schema-binding contracts.
class PrimitiveReadView;
class PrimitiveWriteView;
using ReadField = std::variant<std::monostate, const uint32_t*, const uint64_t*,
    const std::string*, const Octets*, const bool*, const int8_t*, const uint8_t*,
    const int16_t*, const uint16_t*, const int32_t*, const int64_t*, const float*,
    const double*, const Float128*, const char16_t*, const std::u16string*, const PrimitiveReadView*>;
using WriteField = std::variant<std::monostate, uint32_t*, uint64_t*,
    std::string*, Octets*, bool*, int8_t*, uint8_t*, int16_t*, uint16_t*, int32_t*,
    int64_t*, float*, double*, Float128*, char16_t*, std::u16string*, PrimitiveWriteView*>;
template<class T> struct TypedAccess {
    ReadField (*get)(const T&, uint32_t);
    WriteField (*edit)(T&, uint32_t);
};
struct Options {
    cdr::CdrVersion version = cdr::CdrVersion::XCDR1;
    cdr::Endianness endian = cdr::Endianness::LITTLE;
    size_t sample_limit = 64u * 1024u * 1024u;
    size_t work_budget = 1000000;
    size_t byte_budget = 64u * 1024u * 1024u;
    size_t depth = 128;
};
enum class Trust { Local, Untrusted };
// Optional caller-owned encoder workspace. Fixed options, no shared/global
// state, no per-member allocation or dispatch. One synchronous caller at a
// time; output is published only on success. The previous output allocation
// becomes reusable storage. Never retain pointers into an output across a
// successful serialize that replaces it. A failed attempt may change only the
// private scratch buffer; the next attempt resets it before writing.
class SerializationWorkspace {
public:
    explicit SerializationWorkspace(const Options& options);
    SerializationWorkspace(const SerializationWorkspace&) = delete;
    SerializationWorkspace& operator=(const SerializationWorkspace&) = delete;
    const Options& options() const noexcept { return options_; }
private:
    friend class SerializationPlan;
    friend class SlotSerializationPlan;
    const Options options_;
    cdr::CdrBuffer buffer_;
};
template<class T> class TypedSerializationPlan;
class SlotSerializationPlan;
class SerializationPlan {
public:
    explicit SerializationPlan(std::vector<Member> members);
    explicit SerializationPlan(SerializationSchema schema);
    bool serialize(const void* sample, Access access, const Options& options,
                   std::vector<uint8_t>& output) const;
    // Exact structural size for valid data; not a Unicode validation API.
    bool serialized_size(const void* sample, Access access, const Options& options,
                         size_t& output) const;
    // stage must be independent, initialized, and not alias input/destination.
    // On failure its fields may change. Never publish it without success.
    bool decode_stage(void* stage, Access access, const Options& options, Trust trust,
                      const uint8_t* input, size_t size) const;
    template<class T, class Factory>
    bool deserialize(T& destination, Access access, const Options& options, Trust trust,
                     const uint8_t* input, size_t size, Factory make_stage) const {
        static_assert(std::is_nothrow_swappable_v<T>, "publication must not throw");
        T stage = make_stage();
        if (!decode_stage(&stage, access, options, trust, input, size)) return false;
        using std::swap;
        swap(destination, stage);
        return true;
    }
private:
    template<class> friend class TypedSerializationPlan;
    friend class SlotSerializationPlan;
    template<class Get> bool serialize_fields(Get, const Options&, Octets&) const;
    template<class Get> bool serialize_fields(Get, SerializationWorkspace&, Octets&) const;
    template<class Get> bool write_fields(Get, cdr::CdrBuffer&, Octets&) const;
    template<class Get> bool size_fields(Get, const Options&, size_t&) const;
    template<class Edit> bool decode_fields(Edit, const Options&, Trust, const uint8_t*, size_t) const;
    struct ReadAccess {
        const void* context;
        const void* (*get)(const void*, const Member&);
    };
    struct WriteAccess {
        void* context;
        void* (*edit)(void*, const Member&);
    };
    bool serialize_impl(ReadAccess, const Options&, Octets&) const;
    bool serialize_impl(ReadAccess, SerializationWorkspace&, Octets&) const;
    bool size_impl(ReadAccess, const Options&, size_t&) const;
    bool decode_impl(WriteAccess, const Options&, Trust, const uint8_t*, size_t) const;
    static const void* checked(const ReadField&, Kind) noexcept;
    static void* checked(const WriteField&, Kind) noexcept;
    SerializationSchema schema_;
};
// A schema/access binding for one consumer C++ type. No per-sample DynamicData
// conversion. Callbacks must return live, correctly owned fields for the ID;
// the framework rejects missing or wrong-kind views before dereferencing them.
template<class T> class TypedSerializationPlan {
public:
    TypedSerializationPlan(SerializationSchema schema, TypedAccess<T> access)
        : plan_(std::move(schema)), access_(access) {
        if (!access_.get || !access_.edit) throw std::invalid_argument("missing accessor");
    }
    bool serialize(const T& sample, const Options& o, Octets& out) const {
        const ReadContext ctx{sample, access_};
        return plan_.serialize_impl({&ctx, &get}, o, out);
    }
    bool serialize(const T& sample, SerializationWorkspace& workspace, Octets& out) const {
        const ReadContext ctx{sample, access_};
        return plan_.serialize_impl({&ctx, &get}, workspace, out);
    }
    bool serialized_size(const T& sample, const Options& o, size_t& out) const {
        const ReadContext ctx{sample, access_};
        return plan_.size_impl({&ctx, &get}, o, out);
    }
    template<class Factory>
    bool deserialize(T& destination, const Options& o, Trust trust,
                     const uint8_t* input, size_t size, Factory make_stage) const {
        static_assert(std::is_nothrow_swappable_v<T>, "publication must not throw");
        T stage = make_stage(); // Consumer guarantees independent storage.
        WriteContext ctx{stage, access_};
        if (!plan_.decode_impl({&ctx, &edit}, o, trust, input, size)) return false;
        using std::swap;
        swap(destination, stage);
        return true;
    }
private:
    struct ReadContext { const T& sample; TypedAccess<T> access; };
    struct WriteContext { T& sample; TypedAccess<T> access; };
    static const void* get(const void* p, const Member& m) {
        const auto& ctx = *static_cast<const ReadContext*>(p);
        return SerializationPlan::checked(ctx.access.get(ctx.sample, m.id), m.kind);
    }
    static void* edit(void* p, const Member& m) {
        auto& ctx = *static_cast<WriteContext*>(p);
        return SerializationPlan::checked(ctx.access.edit(ctx.sample, m.id), m.kind);
    }
    SerializationPlan plan_;
    TypedAccess<T> access_;
};
}
