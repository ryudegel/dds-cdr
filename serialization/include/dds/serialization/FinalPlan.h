#pragma once
#include <dds/cdr/CdrSizeCalculator.h>
#include <dds/cdr/Encapsulation.h>
#include <dds/cdr/ValueCodec.h>
#include <vector>
#include <utility>
#include <type_traits>

namespace dds::serialization {
// Initial FINAL-only plan. Accessors are trusted, typed by the consumer.
enum class Kind { U32, U64, String, Octets };
struct Member {
    uint32_t id;
    Kind kind;
    size_t bound; // String bytes (excluding NUL), Octets elements.
};
struct Access {
    const void* (*get)(const void*, uint32_t);
    void* (*edit)(void*, uint32_t);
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
class FinalPlan {
public:
    explicit FinalPlan(std::vector<Member> members);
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
    std::vector<Member> members_;
};
}
