#include <dds/serialization/SlotFinalPlan.h>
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
bool field_write(CdrBuffer& b, const Member& m, const void* p) {
    switch (m.kind) {
    case Kind::U32: return b.write_scalar(p, 4);
    case Kind::U64: return b.write_scalar(p, 8);
    case Kind::String: return ValueCodec::write_string(b, *static_cast<const std::string*>(p), m.bound);
    case Kind::Octets: {
        const auto& v = *static_cast<const Octets*>(p);
        return ValueCodec::write_primitive_sequence(b, v.data(), v.size(), 1, m.bound);
    }
    }
    return false;
}
bool field_read(CdrBuffer& b, const Member& m, void* p) {
    switch (m.kind) {
    case Kind::U32: return b.read_scalar(p, 4);
    case Kind::U64: return b.read_scalar(p, 8);
    case Kind::String: return ValueCodec::read_string(b, *static_cast<std::string*>(p), m.bound);
    case Kind::Octets: return ValueCodec::read_primitive_sequence(b, *static_cast<Octets*>(p), 1, m.bound);
    }
    return false;
}
bool field_size(CdrSizeCalculator& s, const Member& m, const void* p) {
    switch (m.kind) {
    case Kind::U32: return s.scalar(4);
    case Kind::U64: return s.scalar(8);
    case Kind::String: {
        const auto& v = *static_cast<const std::string*>(p);
        return v.size() <= m.bound && v.size() < UINT32_MAX &&
               v.find('\0') == std::string::npos && s.string(v.size());
    }
    case Kind::Octets: {
        const auto& v = *static_cast<const Octets*>(p);
        return v.size() <= m.bound && v.size() <= UINT32_MAX && s.sequence(v.size(), 1);
    }
    }
    return false;
}
}
FinalSchema::FinalSchema(std::vector<Member> members, Representations allowed)
    : members_(std::move(members)), allowed_(allowed) {
    if (!allowed_.xcdr1 && !allowed_.xcdr2) throw std::invalid_argument("no representation");
    std::unordered_set<uint32_t> ids;
    for (const auto& m : members_) {
        if (m.id > 0x0fffffffu) throw std::invalid_argument("member id outside 28-bit range");
        if (!ids.insert(m.id).second) throw std::invalid_argument("duplicate member id");
        switch (m.kind) {
        case Kind::U32: case Kind::U64:
            if (m.bound != 0) throw std::invalid_argument("primitive bound");
            break;
        case Kind::String: case Kind::Octets: break;
        default: throw std::invalid_argument("unsupported kind");
        }
    }
}
FinalPlan::FinalPlan(std::vector<Member> members) : schema_(std::move(members)) {}
FinalPlan::FinalPlan(FinalSchema schema) : schema_(std::move(schema)) {}
namespace {
template<class P, class V> P field_pointer(const V& v) noexcept {
    const auto* ptr = std::get_if<P>(&v);
    return ptr ? *ptr : nullptr;
}
}
const void* FinalPlan::checked(const ReadField& v, Kind k) noexcept {
    switch (k) {
    case Kind::U32: return field_pointer<const uint32_t*>(v);
    case Kind::U64: return field_pointer<const uint64_t*>(v);
    case Kind::String: return field_pointer<const std::string*>(v);
    case Kind::Octets: return field_pointer<const Octets*>(v);
    }
    return nullptr;
}
void* FinalPlan::checked(const WriteField& v, Kind k) noexcept {
    switch (k) {
    case Kind::U32: return field_pointer<uint32_t*>(v);
    case Kind::U64: return field_pointer<uint64_t*>(v);
    case Kind::String: return field_pointer<std::string*>(v);
    case Kind::Octets: return field_pointer<Octets*>(v);
    }
    return nullptr;
}
namespace {
struct RawRead { const void* sample; Access access; };
struct RawWrite { void* sample; Access access; };
const void* raw_get(const void* p, const Member& m) {
    const auto& ctx = *static_cast<const RawRead*>(p);
    return ctx.access.get(ctx.sample, m.id);
}
void* raw_edit(void* p, const Member& m) {
    auto& ctx = *static_cast<RawWrite*>(p);
    return ctx.access.edit(ctx.sample, m.id);
}
}
bool FinalPlan::serialize(const void* sample, Access a, const Options& o, Octets& out) const {
    if (!sample || !a.get) return false;
    const RawRead ctx{sample, a};
    return serialize_impl({&ctx, &raw_get}, o, out);
}
bool FinalPlan::serialized_size(const void* sample, Access a, const Options& o, size_t& out) const {
    if (!sample || !a.get) return false;
    const RawRead ctx{sample, a};
    return size_impl({&ctx, &raw_get}, o, out);
}
bool FinalPlan::decode_stage(void* stage, Access a, const Options& o, Trust trust,
                             const uint8_t* input, size_t size) const {
    if (!stage || !a.edit) return false;
    RawWrite ctx{stage, a};
    return decode_impl({&ctx, &raw_edit}, o, trust, input, size);
}
template<class Get>
bool FinalPlan::serialize_fields(Get get, const Options& o, Octets& out) const {
    if (!valid(o) || !schema_.allows(o.version)) return false;
    CdrBuffer b(o.version, o.endian, o.sample_limit);
    if (!write_encapsulation(b, Encoding::PLAIN, WireContext::RTPS)) return false;
    size_t i = 0;
    for (const auto& m : schema_.members()) {
        const auto* p = get(i++, m);
        if (!p || !field_write(b, m, p)) return false;
    }
    return finish_rtps_encapsulation(b) && b.exchange_output(out);
}
template<class Get>
bool FinalPlan::size_fields(Get get, const Options& o, size_t& out) const {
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
bool FinalPlan::decode_fields(Edit edit, const Options& o, Trust trust,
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
bool FinalPlan::serialize_impl(ReadAccess a, const Options& o, Octets& out) const {
    return serialize_fields([&](size_t, const Member& m) { return a.get(a.context, m); }, o, out);
}
bool FinalPlan::size_impl(ReadAccess a, const Options& o, size_t& out) const {
    return size_fields([&](size_t, const Member& m) { return a.get(a.context, m); }, o, out);
}
bool FinalPlan::decode_impl(WriteAccess a, const Options& o, Trust trust,
                            const uint8_t* input, size_t size) const {
    return decode_fields([&](size_t, const Member& m) { return a.edit(a.context, m); }, o, trust, input, size);
}
SlotFinalPlan::SlotFinalPlan(FinalSchema schema, std::vector<SlotDescriptor> layout)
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
bool SlotFinalPlan::serialize(const ReadField* slots, size_t count, const Options& o, Octets& out) const {
    if (count != slot_count_ || (count && !slots)) return false;
    return plan_.serialize_fields([&](size_t i, const Member& m) {
        return FinalPlan::checked(slots[wire_to_slot_[i]], m.kind);
    }, o, out);
}
bool SlotFinalPlan::serialized_size(const ReadField* slots, size_t count, const Options& o, size_t& out) const {
    if (count != slot_count_ || (count && !slots)) return false;
    return plan_.size_fields([&](size_t i, const Member& m) {
        return FinalPlan::checked(slots[wire_to_slot_[i]], m.kind);
    }, o, out);
}
bool SlotFinalPlan::decode_stage(const WriteField* slots, size_t count, const Options& o, Trust trust,
                                 const uint8_t* input, size_t size) const {
    if (count != slot_count_ || (count && !slots)) return false;
    return plan_.decode_fields([&](size_t i, const Member& m) {
        return FinalPlan::checked(slots[wire_to_slot_[i]], m.kind);
    }, o, trust, input, size);
}
}
