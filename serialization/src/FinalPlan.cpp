#include <dds/serialization/FinalPlan.h>
#include <stdexcept>
#include <unordered_set>
#include <limits>

namespace dds::serialization {
using namespace cdr;
namespace {
using Octets = std::vector<uint8_t>;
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
FinalPlan::FinalPlan(std::vector<Member> members) : members_(std::move(members)) {
    std::unordered_set<uint32_t> ids;
    for (const auto& m : members_) {
        if (!ids.insert(m.id).second) throw std::invalid_argument("duplicate member id");
        switch (m.kind) {
        case Kind::U32: case Kind::U64: case Kind::String: case Kind::Octets: break;
        default: throw std::invalid_argument("unsupported kind");
        }
    }
}
bool FinalPlan::serialize(const void* sample, Access a, const Options& o, std::vector<uint8_t>& out) const {
    if (!sample || !a.get || !valid(o)) return false;
    CdrBuffer b(o.version, o.endian, o.sample_limit);
    if (!write_encapsulation(b, Encoding::PLAIN, WireContext::RTPS)) return false;
    for (const auto& m : members_) {
        const auto* p = a.get(sample, m.id);
        if (!p || !field_write(b, m, p)) return false;
    }
    return finish_rtps_encapsulation(b) && b.exchange_output(out);
}
bool FinalPlan::serialized_size(const void* sample, Access a, const Options& o, size_t& out) const {
    if (!sample || !a.get || !valid(o)) return false;
    CdrSizeCalculator s(o.version, o.sample_limit);
    if (!s.encapsulation()) return false;
    for (const auto& m : members_) {
        const auto* p = a.get(sample, m.id);
        if (!p || !field_size(s, m, p)) return false;
    }
    if (!s.finish_rtps_encapsulation()) return false;
    out = s.size();
    return true;
}
bool FinalPlan::decode_stage(void* stage, Access a, const Options& o, Trust trust,
                             const uint8_t* input, size_t size) const {
    if (!stage || !a.edit || !valid(o) || size > o.sample_limit ||
        (trust != Trust::Local && trust != Trust::Untrusted)) return false;
    Encapsulation e;
    if (!inspect_encapsulation(input, size, WireContext::RTPS, e) || e.encoding != Encoding::PLAIN) return false;
    CdrBuffer b(e.version, e.endian, o.sample_limit);
    if (!b.configure_decode_budgets(o.work_budget, o.byte_budget, o.depth) ||
        !b.set_string_validation(trust == Trust::Untrusted ? StringValidation::Strict : StringValidation::Basic) ||
        !b.borrow_input(input, size) || !read_encapsulation(b, WireContext::RTPS, e)) return false;
    CdrBuffer::ReadTransaction tx(b);
    for (const auto& m : members_) {
        if (!b.consume_elements(1)) return false;
        auto* p = a.edit(stage, m.id);
        if (!p || !field_read(b, m, p)) return false;
    }
    return tx.commit(b.remaining() == 0);
}
}
