// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include <dds/serialization/SlotSerializationPlan.h>
#include <dds/serialization/PrimitiveCollection.h>
#include <dds/cdr/CdrSizeCalculator.h>
#include <dds/cdr/Encapsulation.h>
#include <dds/cdr/ValueCodec.h>
#include <unordered_map>
#include <stdexcept>
#include <unordered_set>
#include <limits>

namespace dds::serialization {
using namespace cdr;
namespace {
bool valid(const Options& o) {
    return (o.version == CdrVersion::XCDR1 || o.version == CdrVersion::XCDR2) &&
           (o.endian == Endianness::LITTLE || o.endian == Endianness::BIG) &&
           o.depth > 0 && o.depth <= 128;
}
// Only native fixed-width scalars use the generic raw scalar codec.
static_assert(sizeof(float) == 4 && std::numeric_limits<float>::is_iec559 &&
              sizeof(double) == 8 && std::numeric_limits<double>::is_iec559,
              "binary32/binary64 representation required");
static_assert(sizeof(char16_t) == 2, "16-bit code unit required");
size_t scalar_width(Kind k) noexcept {
    switch (k) {
    case Kind::I8: case Kind::U8: case Kind::Char8: return 1;
    case Kind::I16: case Kind::U16: case Kind::Char16: return 2;
    case Kind::I32: case Kind::U32: case Kind::F32: return 4;
    case Kind::I64: case Kind::U64: case Kind::F64: return 8;
    default: return 0;
    }
}
bool collection_kind(Kind k) noexcept { return k == Kind::PrimitiveArray || k == Kind::PrimitiveSequence; }
bool legacy_kind(Kind k) noexcept {
    return k == Kind::U32 || k == Kind::U64 || k == Kind::String || k == Kind::Octets;
}
bool enum_fits(int32_t v, unsigned bits) noexcept {
    return bits <= 8 ? (v >= -128 && v <= 127) :
           bits <= 16 ? (v >= -32768 && v <= 32767) : true;
}
bool field_write(CdrBuffer& b, const Member& m, const void* p) {
    if (m.kind == Kind::U32) return b.write_scalar(p, 4 );
    if (m.kind == Kind::U64) return b.write_scalar(p, 8 );
    switch (m.kind) {
    case Kind::U32: case Kind::I32: case Kind::F32: return b.write_scalar(p, 4);
    case Kind::U64: case Kind::I64: case Kind::F64: return b.write_scalar(p, 8);
    case Kind::I8: case Kind::U8: case Kind::Char8: return b.write_scalar(p, 1);
    case Kind::I16: case Kind::U16: case Kind::Char16: return b.write_scalar(p, 2);
    case Kind::Bool: return ValueCodec::write_bool(b, *static_cast<const bool*>(p));
    case Kind::F128: return ValueCodec::write_float128(b, *static_cast<const Float128*>(p));
    case Kind::Enum: return ValueCodec::write_enum(b, *static_cast<const int32_t*>(p), m.bit_bound);
    case Kind::Bitmask: return ValueCodec::write_bitmask(b, *static_cast<const uint64_t*>(p), m.bit_bound);
    case Kind::WString: return ValueCodec::write_wstring(b, *static_cast<const std::u16string*>(p), m.bound);
    case Kind::String: return ValueCodec::write_string(b, *static_cast<const std::string*>(p), m.bound);
    case Kind::Octets: {
        const auto& v = *static_cast<const Octets*>(p);
        return ValueCodec::write_primitive_sequence(b, v.data(), v.size(), 1, m.bound);
    }
    case Kind::PrimitiveArray: case Kind::PrimitiveSequence: {
        const auto& v = *static_cast<const PrimitiveReadView*>(p);
        const bool seq = m.kind == Kind::PrimitiveSequence;
        if(v.element()!=m.element || v.is_sequence()!=seq || (!seq && v.count()!=m.bound)) return false;
        const auto w=scalar_width(m.element);
        return seq ? ValueCodec::write_primitive_sequence(b,v.data(),v.count(),w,m.bound) :
                     ValueCodec::write_primitive_array(b,v.data(),v.count(),w);
    }
    default: return false;
    }
}
bool field_read(CdrBuffer& b, const Member& m, void* p) {
    if (m.kind == Kind::U32) return b.read_scalar(p, 4 );
    if (m.kind == Kind::U64) return b.read_scalar(p, 8 );
    switch (m.kind) {
    case Kind::U32: case Kind::I32: case Kind::F32: return b.read_scalar(p, 4);
    case Kind::U64: case Kind::I64: case Kind::F64: return b.read_scalar(p, 8);
    case Kind::I8: case Kind::U8: case Kind::Char8: return b.read_scalar(p, 1);
    case Kind::I16: case Kind::U16: case Kind::Char16: return b.read_scalar(p, 2);
    case Kind::Bool: return ValueCodec::read_bool(b, *static_cast<bool*>(p));
    case Kind::F128: return ValueCodec::read_float128(b, *static_cast<Float128*>(p));
    case Kind::Enum: return ValueCodec::read_enum(b, *static_cast<int32_t*>(p), m.bit_bound);
    case Kind::Bitmask: return ValueCodec::read_bitmask(b, *static_cast<uint64_t*>(p), m.bit_bound);
    case Kind::WString: return ValueCodec::read_wstring(b, *static_cast<std::u16string*>(p), m.bound);
    case Kind::String: return ValueCodec::read_string(b, *static_cast<std::string*>(p), m.bound);
    case Kind::Octets: return ValueCodec::read_primitive_sequence(b, *static_cast<Octets*>(p), 1, m.bound);
    case Kind::PrimitiveArray: case Kind::PrimitiveSequence: {
        const auto& v = *static_cast<const PrimitiveWriteView*>(p);
        const bool seq = m.kind == Kind::PrimitiveSequence;
        if(v.element()!=m.element || v.is_sequence()!=seq || (!seq && v.count()!=m.bound)) return false;
        const auto w=scalar_width(m.element);
        if(!seq) return ValueCodec::read_primitive_array(b,v.array_data(),v.count(),w);
        // The core validates the entire range, budget and aliasing before
        // publishing directly to the uint8_t vector. Avoid a second payload copy.
        if(auto* octets = v.octet_sequence())
            return ValueCodec::read_primitive_sequence(b,*octets,w,m.bound);
        if(v.aliases_input(b)) return false;
        Octets bytes;
        return ValueCodec::read_primitive_sequence(b,bytes,w,m.bound) && v.publish_bytes(bytes);
    }
    default: return false;
    }
}
bool field_size(CdrSizeCalculator& s, const Member& m, const void* p) {
    if (m.kind == Kind::U32) return s.scalar(4);
    if (m.kind == Kind::U64) return s.scalar(8);
    switch (m.kind) {
    case Kind::U32: case Kind::I32: case Kind::F32: return s.scalar(4);
    case Kind::U64: case Kind::I64: case Kind::F64: return s.scalar(8);
    case Kind::I8: case Kind::U8: case Kind::Char8: return s.scalar(1);
    case Kind::I16: case Kind::U16: case Kind::Char16: return s.scalar(2);
    case Kind::Bool: return s.scalar(1);
    case Kind::F128: return s.scalar(16);
    case Kind::Enum: return enum_fits(*static_cast<const int32_t*>(p), m.bit_bound) && s.enum_value(m.bit_bound);
    case Kind::Bitmask: return (m.bit_bound == 64 || !(*static_cast<const uint64_t*>(p) >> m.bit_bound)) && s.bitmask_value(m.bit_bound);
    case Kind::WString: {
        const auto& v = *static_cast<const std::u16string*>(p);
        // Structural checks match the core Basic string contract; full Unicode
        // validation is not part of the size calculation.
        return v.size() <= m.bound && v.size() <= UINT32_MAX / 2u &&
               (v.empty() || (v.front() != 0xfeff && v.front() != 0xfffe && v.back() != 0)) && s.wstring(v.size());
    }
    case Kind::String: {
        const auto& v = *static_cast<const std::string*>(p);
        return v.size() <= m.bound && v.size() < UINT32_MAX &&
               v.find('\0') == std::string::npos && s.string(v.size());
    }
    case Kind::Octets: {
        const auto& v = *static_cast<const Octets*>(p);
        return v.size() <= m.bound && v.size() <= UINT32_MAX && s.sequence(v.size(), 1);
    }
    case Kind::PrimitiveArray: case Kind::PrimitiveSequence: {
        const auto& v = *static_cast<const PrimitiveReadView*>(p);
        const bool seq = m.kind == Kind::PrimitiveSequence;
        if(v.element()!=m.element || v.is_sequence()!=seq || (!seq && v.count()!=m.bound)) return false;
        const auto w=scalar_width(m.element);
        return seq ? (v.count()<=m.bound && v.count()<=UINT32_MAX && s.sequence(v.count(),w)) : s.array(v.count(),w);
    }
    default: return false;
    }
}
}
SerializationWorkspace::SerializationWorkspace(const Options& options)
    : options_(options), buffer_(options.version, options.endian, options.sample_limit) {
    if (!valid(options)) throw std::invalid_argument("invalid serialization workspace options");
}
SerializationSchema::SerializationSchema(std::vector<Member> members, Representations allowed)
    : members_(std::move(members)), allowed_(allowed) {
    if (!allowed_.xcdr1 && !allowed_.xcdr2) throw std::invalid_argument("no representation");
    std::unordered_set<uint32_t> ids;
    for (const auto& m : members_) {
        if (m.id > 0x0fffffffu) throw std::invalid_argument("member id outside 28-bit range");
        if (!ids.insert(m.id).second) throw std::invalid_argument("duplicate member id");
        if (collection_kind(m.kind)) {
            if(m.bit_bound || !scalar_width(m.element) ||
               (m.kind==Kind::PrimitiveArray && (!m.bound || m.bound>std::numeric_limits<size_t>::max()/scalar_width(m.element))))
                throw std::invalid_argument("invalid primitive collection");
            continue;
        }
        if(m.element!=Kind::Octets) throw std::invalid_argument("unexpected collection element");
        if (m.kind == Kind::Enum || m.kind == Kind::Bitmask) {
            if (m.bound || !m.bit_bound || m.bit_bound > (m.kind == Kind::Enum ? 32u : 64u))
                throw std::invalid_argument("invalid enum/bitmask bound");
        } else {
            if (m.bit_bound) throw std::invalid_argument("unexpected bit bound");
            if (scalar_width(m.kind) || m.kind == Kind::Bool || m.kind == Kind::F128) {
                if (m.bound) throw std::invalid_argument("primitive bound");
            } else if (m.kind != Kind::String && m.kind != Kind::Octets && m.kind != Kind::WString) {
                throw std::invalid_argument("unsupported kind");
            }
        }
    }
}
SerializationPlan::SerializationPlan(std::vector<Member> members) : schema_(std::move(members)) {}
SerializationPlan::SerializationPlan(SerializationSchema schema) : schema_(std::move(schema)) {}
namespace {
template<class P, class V> P field_pointer(const V& v) noexcept {
    const auto* ptr = std::get_if<P>(&v);
    return ptr ? *ptr : nullptr;
}
}
const void* SerializationPlan::checked(const ReadField& v, Kind k) noexcept {
    if (k == Kind::U32) return field_pointer<const uint32_t*>(v);
    if (k == Kind::U64) return field_pointer<const uint64_t*>(v);
    switch (k) {
    case Kind::U32: return field_pointer<const uint32_t*>(v);
    case Kind::U64: return field_pointer<const uint64_t*>(v);
    case Kind::String: return field_pointer<const std::string*>(v);
    case Kind::Octets: return field_pointer<const Octets*>(v);
    case Kind::Bool: return field_pointer<const bool*>(v);
    case Kind::I8: return field_pointer<const int8_t*>(v);
    case Kind::U8: return field_pointer<const uint8_t*>(v);
    case Kind::Char8: return field_pointer<const uint8_t*>(v);
    case Kind::I16: return field_pointer<const int16_t*>(v);
    case Kind::U16: return field_pointer<const uint16_t*>(v);
    case Kind::I32: return field_pointer<const int32_t*>(v);
    case Kind::Enum: return field_pointer<const int32_t*>(v);
    case Kind::I64: return field_pointer<const int64_t*>(v);
    case Kind::F32: return field_pointer<const float*>(v);
    case Kind::F64: return field_pointer<const double*>(v);
    case Kind::F128: return field_pointer<const Float128*>(v);
    case Kind::Char16: return field_pointer<const char16_t*>(v);
    case Kind::Bitmask: return field_pointer<const uint64_t*>(v);
    case Kind::WString: return field_pointer<const std::u16string*>(v);
    case Kind::PrimitiveArray: case Kind::PrimitiveSequence: return field_pointer<const PrimitiveReadView*>(v);
    }
    return nullptr;
}
void* SerializationPlan::checked(const WriteField& v, Kind k) noexcept {
    if (k == Kind::U32) return field_pointer<uint32_t*>(v);
    if (k == Kind::U64) return field_pointer<uint64_t*>(v);
    switch (k) {
    case Kind::U32: return field_pointer<uint32_t*>(v);
    case Kind::U64: return field_pointer<uint64_t*>(v);
    case Kind::String: return field_pointer<std::string*>(v);
    case Kind::Octets: return field_pointer<Octets*>(v);
    case Kind::Bool: return field_pointer<bool*>(v);
    case Kind::I8: return field_pointer<int8_t*>(v);
    case Kind::U8: return field_pointer<uint8_t*>(v);
    case Kind::Char8: return field_pointer<uint8_t*>(v);
    case Kind::I16: return field_pointer<int16_t*>(v);
    case Kind::U16: return field_pointer<uint16_t*>(v);
    case Kind::I32: return field_pointer<int32_t*>(v);
    case Kind::Enum: return field_pointer<int32_t*>(v);
    case Kind::I64: return field_pointer<int64_t*>(v);
    case Kind::F32: return field_pointer<float*>(v);
    case Kind::F64: return field_pointer<double*>(v);
    case Kind::F128: return field_pointer<Float128*>(v);
    case Kind::Char16: return field_pointer<char16_t*>(v);
    case Kind::Bitmask: return field_pointer<uint64_t*>(v);
    case Kind::WString: return field_pointer<std::u16string*>(v);
    case Kind::PrimitiveArray: case Kind::PrimitiveSequence: return field_pointer<PrimitiveWriteView*>(v);
    }
    return nullptr;
}
namespace {
struct RawRead { const void* sample; Access access; };
struct RawWrite { void* sample; Access access; };
const void* raw_get(const void* p, const Member& m) {
    const auto& ctx = *static_cast<const RawRead*>(p);
    return legacy_kind(m.kind) ? ctx.access.get(ctx.sample, m.id) : nullptr;
}
void* raw_edit(void* p, const Member& m) {
    auto& ctx = *static_cast<RawWrite*>(p);
    return legacy_kind(m.kind) ? ctx.access.edit(ctx.sample, m.id) : nullptr;
}
}
bool SerializationPlan::serialize(const void* sample, Access a, const Options& o, Octets& out) const {
    if (!sample || !a.get) return false;
    const RawRead ctx{sample, a};
    return serialize_impl({&ctx, &raw_get}, o, out);
}
bool SerializationPlan::serialized_size(const void* sample, Access a, const Options& o, size_t& out) const {
    if (!sample || !a.get) return false;
    const RawRead ctx{sample, a};
    return size_impl({&ctx, &raw_get}, o, out);
}
bool SerializationPlan::decode_stage(void* stage, Access a, const Options& o, Trust trust,
                             const uint8_t* input, size_t size) const {
    if (!stage || !a.edit) return false;
    RawWrite ctx{stage, a};
    return decode_impl({&ctx, &raw_edit}, o, trust, input, size);
}
template<class Get>
bool SerializationPlan::serialize_fields(Get get, const Options& o, Octets& out) const {
    if (!valid(o) || !schema_.allows(o.version)) return false;
    CdrBuffer b(o.version, o.endian, o.sample_limit);
    return write_fields(get, b, out);
}
template<class Get>
bool SerializationPlan::serialize_fields(Get get, SerializationWorkspace& workspace, Octets& out) const {
    const auto& o = workspace.options_;
    if (!schema_.allows(o.version) || !workspace.buffer_.reset_output()) return false;
    return write_fields(get, workspace.buffer_, out);
}
template<class Get>
bool SerializationPlan::write_fields(Get get, CdrBuffer& b, Octets& out) const {
    if (!write_encapsulation(b, Encoding::PLAIN, WireContext::RTPS)) return false;
    size_t i = 0;
    for (const auto& m : schema_.members()) {
        const auto* p = get(i++, m);
        if (!p || !field_write(b, m, p)) return false;
    }
    return finish_rtps_encapsulation(b) && b.exchange_output(out);
}
template<class Get>
bool SerializationPlan::size_fields(Get get, const Options& o, size_t& out) const {
    if (!valid(o) || !schema_.allows(o.version)) return false;
    CdrSizeCalculator s(o.version, o.sample_limit);
    if (!s.encapsulation()) return false;
    size_t i = 0;
    for (const auto& m : schema_.members()) {
        const auto* p = get(i++, m);
        if (!p || !field_size(s, m, p)) return false;
    }
    if (!s.finish_rtps_encapsulation()) return false;
    out = s.size();
    return true;
}
template<class Edit>
bool SerializationPlan::decode_fields(Edit edit, const Options& o, Trust trust,
                             const uint8_t* input, size_t size) const {
    if (!valid(o) || size > o.sample_limit ||
        (trust != Trust::Local && trust != Trust::Untrusted)) return false;
    Encapsulation e;
    if (!inspect_encapsulation(input, size, WireContext::RTPS, e) ||
        e.encoding != Encoding::PLAIN || !schema_.allows(e.version)) return false;
    CdrBuffer b(e.version, e.endian, o.sample_limit);
    if (!b.configure_decode_budgets(o.work_budget, o.byte_budget, o.depth) ||
        !b.set_string_validation(trust == Trust::Untrusted ? StringValidation::Strict : StringValidation::Basic) ||
        !b.borrow_input(input, size) || !read_encapsulation(b, WireContext::RTPS, e)) return false;
    CdrBuffer::ReadTransaction tx(b);
    size_t i = 0;
    for (const auto& m : schema_.members()) {
        if (!b.consume_elements(1)) return false;
        auto* p = edit(i++, m);
        if (!p || !field_read(b, m, p)) return false;
    }
    return tx.commit(b.remaining() == 0);
}
bool SerializationPlan::serialize_impl(ReadAccess a, const Options& o, Octets& out) const {
    return serialize_fields([&](size_t, const Member& m) { return a.get(a.context, m); }, o, out);
}
bool SerializationPlan::serialize_impl(ReadAccess a, SerializationWorkspace& workspace, Octets& out) const {
    return serialize_fields([&](size_t, const Member& m) { return a.get(a.context, m); }, workspace, out);
}
bool SerializationPlan::size_impl(ReadAccess a, const Options& o, size_t& out) const {
    return size_fields([&](size_t, const Member& m) { return a.get(a.context, m); }, o, out);
}
bool SerializationPlan::decode_impl(WriteAccess a, const Options& o, Trust trust,
                            const uint8_t* input, size_t size) const {
    return decode_fields([&](size_t, const Member& m) { return a.edit(a.context, m); }, o, trust, input, size);
}
SlotSerializationPlan::SlotSerializationPlan(SerializationSchema schema, std::vector<SlotDescriptor> layout)
    : plan_(std::move(schema)), slot_count_(layout.size()) {
    const auto& members = plan_.schema_.members();
    if (members.size() != slot_count_) throw std::invalid_argument("slot count mismatch");
    std::unordered_map<uint32_t, size_t> by_id;
    for (size_t i = 0; i < layout.size(); ++i) {
        if (!by_id.emplace(layout[i].id, i).second) throw std::invalid_argument("duplicate slot id");
    }
    wire_to_slot_.reserve(members.size());
    for (const auto& m : members) {
        const auto it = by_id.find(m.id);
        if (it == by_id.end() || layout[it->second].kind != m.kind)
            throw std::invalid_argument("slot schema mismatch");
        wire_to_slot_.push_back(it->second);
    }
}
bool SlotSerializationPlan::serialize(const ReadField* slots, size_t count, const Options& o, Octets& out) const {
    if (count != slot_count_ || (count && !slots)) return false;
    return plan_.serialize_fields([&](size_t i, const Member& m) {
        return SerializationPlan::checked(slots[wire_to_slot_[i]], m.kind);
    }, o, out);
}
bool SlotSerializationPlan::serialize(const ReadField* slots, size_t count, SerializationWorkspace& workspace, Octets& out) const {
    if (count != slot_count_ || (count && !slots)) return false;
    return plan_.serialize_fields([&](size_t i, const Member& m) {
        return SerializationPlan::checked(slots[wire_to_slot_[i]], m.kind);
    }, workspace, out);
}
bool SlotSerializationPlan::serialized_size(const ReadField* slots, size_t count, const Options& o, size_t& out) const {
    if (count != slot_count_ || (count && !slots)) return false;
    return plan_.size_fields([&](size_t i, const Member& m) {
        return SerializationPlan::checked(slots[wire_to_slot_[i]], m.kind);
    }, o, out);
}
bool SlotSerializationPlan::decode_stage(const WriteField* slots, size_t count, const Options& o, Trust trust,
                                 const uint8_t* input, size_t size) const {
    if (count != slot_count_ || (count && !slots)) return false;
    return plan_.decode_fields([&](size_t i, const Member& m) {
        return SerializationPlan::checked(slots[wire_to_slot_[i]], m.kind);
    }, o, trust, input, size);
}
}
