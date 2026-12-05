#pragma once
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace dds::cdr::dss_adapter {
struct PrimitiveLayout {
    size_t width=0;
    size_t fixed_count=0;
    size_t sequence_bound=0;
    bool sequence=false;
};
// Phase 1: primitive fixed arrays or sequences, not sequences of arrays.
// A negative sequence bound is valid only for the unbounded (-1) convention.
inline bool make_layout(size_t width,const std::vector<uint32_t>& dimensions,
                        int32_t sequence_bound,size_t byte_limit,PrimitiveLayout& out) noexcept {
    if((width!=1&&width!=2&&width!=4&&width!=8)||sequence_bound < -1 ||
       (sequence_bound!=0&&!dimensions.empty()))return false;
    PrimitiveLayout p; p.width=width;
    const size_t cap=byte_limit/width;
    if(sequence_bound!=0){
        p.sequence=true;
        const size_t wire_cap=static_cast<size_t>(std::numeric_limits<uint32_t>::max());
        p.sequence_bound=cap<wire_cap?cap:wire_cap;
        if(sequence_bound>0&&static_cast<size_t>(sequence_bound)<p.sequence_bound)
            p.sequence_bound=static_cast<size_t>(sequence_bound);
    }else{
        if(dimensions.empty()||cap==0)return false;
        size_t count=1;
        for(uint32_t d:dimensions){if(!d||count>cap/d)return false;count*=d;}
        p.fixed_count=count;
    }
    out=p;return true;
}
inline bool collection_count(const PrimitiveLayout& p,size_t bytes,size_t& count) noexcept {
    if((p.width!=1&&p.width!=2&&p.width!=4&&p.width!=8)||bytes%p.width)return false;
    const size_t n=bytes/p.width;
    if(p.sequence?n>p.sequence_bound:n!=p.fixed_count)return false;
    count=n;return true;
}
}
