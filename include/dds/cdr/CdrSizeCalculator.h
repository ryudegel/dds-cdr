#pragma once
#include "CdrBuffer.h"
namespace dds::cdr {
class CdrSizeCalculator {
public:
    explicit CdrSizeCalculator(CdrVersion version,size_t limit=64u*1024u*1024u);
    bool scalar(size_t width);
    bool array(size_t count,size_t width);
    bool bytes(size_t count);
    bool string(size_t length);
    bool wstring(size_t length);
    bool sequence(size_t count,size_t width);
    // Four-octet sample framing, matching write_encapsulation in either
    // engine context; not a standalone two-octet ENC_HEADER size.
    bool encapsulation();
    // Requires prior encapsulation(). Match the writer: a successful
    // nonzero RTPS padding finalization cannot be repeated; zero padding
    // may be finalized again. Failure leaves size/state unchanged.
    bool finish_rtps_encapsulation();
    bool sentinel();
    bool enum_value(unsigned bit_bound);
    bool bitmask_value(unsigned bit_bound);
    bool optional_xcdr2();
    bool dheader();
    bool emheader(uint8_t lc);
    bool compact_emheader(uint32_t fixed_length);
    bool parameter_header(uint32_t id,uint32_t length);
    // Header only, matching AggregateCodec::write_mutable_member_sized.
    // For XCDR1, scope the subsequent body with ScopedOrigin.
    bool sized_member_header(uint32_t id);
    class ScopedOrigin {
    public:
        explicit ScopedOrigin(CdrSizeCalculator& s) noexcept:s_(s),old_(s.origin_){s.origin_=s.size_;}
        ~ScopedOrigin(){s_.origin_=old_;}
        ScopedOrigin(const ScopedOrigin&)=delete;
        ScopedOrigin& operator=(const ScopedOrigin&)=delete;
    private:
        CdrSizeCalculator& s_;size_t old_;
    };
    size_t size() const noexcept;
private:
    CdrVersion version_;
    size_t limit_,size_=0,origin_=0;
    bool encapsulated_=false;
};
}
