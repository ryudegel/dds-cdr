#pragma once
#include <cstddef>
namespace dds::cdr::detail {
// Policy only: no wire format, allocation, cursor, or product dependencies.
// A snapshot is valid until the next configuration change. CdrBuffer prohibits
// configuration changes during a transaction.
class DecodeBudget {
public:
    struct Snapshot {std::size_t elements,bytes;};
    explicit DecodeBudget(std::size_t byte_limit) noexcept
        :max_bytes_(byte_limit),bytes_(byte_limit){}
    void configure_shared(std::size_t elements,std::size_t bytes) noexcept {
        shared_=true;max_elements_=elements;max_bytes_=bytes;reset();
    }
    void configure_split(std::size_t elements,std::size_t bytes) noexcept {
        shared_=false;max_elements_=elements;max_bytes_=bytes;reset();
    }
    void reset() noexcept {elements_=max_elements_;bytes_=max_bytes_;}
    Snapshot snapshot() const noexcept {return {elements_,bytes_};}
    void restore(Snapshot s) noexcept {elements_=s.elements;bytes_=s.bytes;}
    bool consume_elements(std::size_t n) noexcept {
        if(n>elements_)return false;
        elements_-=n;return true;
    }
    bool consume_bulk(std::size_t count,std::size_t bytes) noexcept {
        if(shared_)return consume_elements(count);
        return consume_bytes(bytes);
    }
    // Strings charge encoded bytes even in legacy shared-element mode.
    bool consume_bytes(std::size_t bytes) noexcept {
        if(bytes>bytes_)return false;
        bytes_-=bytes;return true;
    }
private:
    std::size_t max_elements_=1000000;
    std::size_t max_bytes_;
    std::size_t elements_=1000000;
    std::size_t bytes_;
    bool shared_=false;
};
}
