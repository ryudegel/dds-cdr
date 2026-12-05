#include "dds/cdr/CdrBuffer.h"
#include <algorithm>
#include <cstring>
#include <limits>
#include <functional>
#ifdef _MSC_VER
#include <intrin.h>
#endif
namespace dds::cdr {
CdrBuffer::CdrBuffer(CdrVersion v, Endianness e, size_t limit):budget_(limit),version_(v),endian_(e),limit_(limit){}
bool CdrBuffer::set_string_validation(StringValidation policy) noexcept {
    if(!idle()||(policy!=StringValidation::Basic&&policy!=StringValidation::Strict))return false;
    string_validation_=policy;return true;
}
bool CdrBuffer::padding(size_t w,size_t& p) const noexcept {
    if(pos_<origin_)return false;
    if(w!=1 && w!=2 && w!=4 && w!=8 && w!=16) return false;
    const size_t a=std::min(w,version_==CdrVersion::XCDR2?size_t(4):size_t(8));
    p=(size_t(0)-(pos_-origin_))&(a-1);
    return true;
}
bool CdrBuffer::swap_needed() const noexcept {
    const uint16_t one=1;
    return (*reinterpret_cast<const uint8_t*>(&one)==1)!=(endian_==Endianness::LITTLE);
}
namespace {
inline uint16_t reverse_bits_by_byte(uint16_t v) noexcept {
#if defined(_MSC_VER)
    return _byteswap_ushort(v);
#else
    return static_cast<uint16_t>((v>>8)|(v<<8));
#endif
}
inline uint32_t reverse_bits_by_byte(uint32_t v) noexcept {
#if defined(_MSC_VER)
    return _byteswap_ulong(v);
#elif defined(__GNUC__) || defined(__clang__)
    return __builtin_bswap32(v);
#else
    return (v>>24)|((v>>8)&0x0000ff00u)|((v<<8)&0x00ff0000u)|(v<<24);
#endif
}
inline uint64_t reverse_bits_by_byte(uint64_t v) noexcept {
#if defined(_MSC_VER)
    return _byteswap_uint64(v);
#elif defined(__GNUC__) || defined(__clang__)
    return __builtin_bswap64(v);
#else
    return (uint64_t{reverse_bits_by_byte(static_cast<uint32_t>(v))}<<32)
         | reverse_bits_by_byte(static_cast<uint32_t>(v>>32));
#endif
}
template<class UInt>
void copy_swapped(uint8_t* dst,const uint8_t* src,size_t n) noexcept {
    for(size_t i=0;i<n;++i){
        UInt x;
        std::memcpy(&x,src+i*sizeof(UInt),sizeof(UInt));
        x=reverse_bits_by_byte(x);
        std::memcpy(dst+i*sizeof(UInt),&x,sizeof(UInt));
    }
}
// memcpy loads/stores accept unaligned caller and wire addresses. Aliasing,
// bounds and the remaining cursor contract are enforced at each caller.
void copy_endian_array(uint8_t* dst,const uint8_t* src,size_t n,size_t width) noexcept {
    switch(width){
    case 2: copy_swapped<uint16_t>(dst,src,n);break;
    case 4: {
        // Reverse each 4-byte unit without reversing the order of adjacent units.
        const size_t pairs=n/2;
        for(size_t i=0;i<pairs;++i){
            uint64_t x;
            std::memcpy(&x,src+8*i,8);
            x=reverse_bits_by_byte(x);
            x=(x>>32)|(x<<32);
            std::memcpy(dst+8*i,&x,8);
        }
        if(n%2)copy_swapped<uint32_t>(dst+8*pairs,src+8*pairs,1);
        break;
    }
    case 8: copy_swapped<uint64_t>(dst,src,n);break;
    case 16:
        for(size_t i=0;i<n;++i){
            uint64_t lo,hi;
            std::memcpy(&lo,src+16*i,8);
            std::memcpy(&hi,src+16*i+8,8);
            lo=reverse_bits_by_byte(lo);
            hi=reverse_bits_by_byte(hi);
            std::memcpy(dst+16*i,&hi,8);
            std::memcpy(dst+16*i+8,&lo,8);
        }
        break;
    }
}
// Keep the large scratch frame out of the hot small-array writer. This is a
// compiler hint only; semantics and portability do not depend on inlining.
#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
__attribute__((noinline))
#endif
void append_large_array(std::vector<uint8_t>& data,const uint8_t* src,size_t n,size_t w,size_t p,bool native,size_t limit){
    const size_t pos=data.size(),end=pos+p+n*w;
    if(end>data.capacity()){
        const size_t cap=std::min(limit,data.max_size());
        const size_t growth=pos>cap-pos?cap:pos*2;
        data.reserve(std::max(end,growth));
    }
    data.resize(pos+p,0);
    if(native){data.insert(data.end(),src,src+n*w);return;}
    constexpr size_t chunk_bytes=4096;
    std::array<uint8_t,chunk_bytes> chunk;
    const size_t per_chunk=chunk_bytes/w;
    for(size_t done=0;done<n;){
        const size_t count=std::min(per_chunk,n-done);
        copy_endian_array(chunk.data(),src+done*w,count,w);
        data.insert(data.end(),chunk.data(),chunk.data()+count*w);
        done+=count;
    }
}
}
bool CdrBuffer::reserve_counted_growth(const void* source,size_t bytes,size_t width){
    // Caller holds a valid append transaction. Only coalesce the two
    // allocations when the aligned four-byte count would itself grow.
    size_t p=0;
    const size_t cap=std::min(limit_,data_.max_size());
    if(!padding(4,p)||pos_>cap||p>cap-pos_||4>cap-pos_-p)return false;
    const size_t header=pos_+p+4;
    if(header<=data_.capacity()||!bytes)return true;
    const size_t a=std::min(width,version_==CdrVersion::XCDR2?size_t(4):size_t(8));
    const size_t gap=(size_t(0)-(header-origin_))&(a-1);
    if(gap>cap-header||bytes>cap-header-gap||!source||aliases(source,bytes))return false;
    const size_t end=header+gap+bytes;
    const size_t growth=pos_>cap-pos_?cap:pos_*2;
    data_.reserve(std::max(end,growth));
    return true;
}
bool CdrBuffer::write_array(const void* v,size_t n,size_t w){
    return write_array_ordered(v,n,w,swap_needed());
}
bool CdrBuffer::write_array_ordered(const void* v,size_t n,size_t w,bool reverse){
    size_t p=0;
    if(borrowed_||!padding(w,p)||(!v&&n)||(read_depth_||payload_end_!=SIZE_MAX||!limits_.empty())||pos_!=data_.size()||pos_>limit_)return false;
    if(!n)return true;
    if(p>limit_-pos_||n>(limit_-pos_-p)/w)return false;
    const size_t len=n*w;
    const auto* src=static_cast<const uint8_t*>(v);
    if(aliases(v,len))return false;
    const bool native=!reverse||w==1;
    // No alignment gap: append directly instead of zero-initializing the
    // entire payload and immediately overwriting it. insert on byte storage
    // preserves the old sample on allocation failure; aliasing checked above.
    if(native&&p==0){
        data_.insert(data_.end(),src,src+len);
        pos_+=len;return true;
    }
    // Keep native reserved padding optimization separate from the swapped
    // path. Both small paths use a single resize; large growth delegates to
    // the existing chunk helper. This is a branch-layout experiment only.
    if(native){
        if(p+len<=data_.capacity()-pos_){
            data_.resize(pos_+p,0);
            data_.insert(data_.end(),src,src+len);
        }else if(len>=16384){
            if(pos_+p+len>data_.max_size())return false;
            append_large_array(data_,src,n,w,p,true,limit_);
        }else{
            data_.resize(pos_+p+len,0);
            std::memcpy(data_.data()+pos_+p,src,len);
        }
    }else{
        if(len>=16384){
            if(pos_+p+len>data_.max_size())return false;
            append_large_array(data_,src,n,w,p,false,limit_);
        }else{
            data_.resize(pos_+p+len,0);
            copy_endian_array(data_.data()+pos_+p,src,n,w);
        }
    }
    pos_+=p+len;return true;
}
bool CdrBuffer::read_array(void* v,size_t n,size_t w){
    return read_array_ordered(v,n,w,swap_needed());
}
bool CdrBuffer::read_array_ordered(void* v,size_t n,size_t w,bool reverse){
    size_t p=0;
    if(!depth_valid()||!padding(w,p)||(!v&&n))return false;
    if(!n)return true;
    if(p>remaining()||n>(remaining()-p)/w)return false;
    if(aliases(v,n*w))return false;
    copy_validated_array(v,n,w,p,reverse);return true;
}
void CdrBuffer::copy_validated_array(void* v,size_t n,size_t w,size_t p,bool reverse) noexcept {
    const size_t len=n*w;
    const auto* src=input_data()+pos_+p;
    auto* dst=static_cast<uint8_t*>(v);
    if(!reverse||w==1)std::memcpy(dst,src,len);
    else copy_endian_array(dst,src,n,w);
    pos_+=p+len;
}
void CdrBuffer::publish_validated_sequence(std::vector<uint8_t>& out,size_t n,size_t w,size_t p){
    const size_t len=n*w;
    assert(n&&len<=out.capacity());
    const bool native=w==1||!swap_needed();
    if(len<=out.size()){
        out.resize(len);
        copy_validated_array(out.data(),n,w,p,!native);
    }else if(native){
        const auto* first=input_data()+pos_+p;
        // C++17 insert constructs live uint8_t elements; capacity suffices.
        out.clear();
        out.insert(out.end(),first,first+len);
        pos_+=p+len;
    }else if(len>=16384){
        out.clear();
        append_large_array(out,input_data()+pos_+p,n,w,0,false,len);
        pos_+=p+len;
    }else{
        out.resize(len);
        copy_validated_array(out.data(),n,w,p,true);
    }
}
void CdrBuffer::copy_validated_swapped_sequence(std::vector<uint8_t>& out,size_t n,size_t w,size_t p){
    assert(out.empty());
    const size_t len=n*w;
    if(len>=16384){
        // Same bounded chunk conversion as the large writer, but no padding
        // in the host-order result. All size and alias checks precede this.
        append_large_array(out,input_data()+pos_+p,n,w,0,false,len);
        pos_+=p+len;
    }else{
        out.resize(len);
        copy_validated_array(out.data(),n,w,p,true);
    }
}
bool CdrBuffer::write_scalar(const void* v,size_t w){
    size_t p;
    if(borrowed_ || !v || !padding(w,p) || (read_depth_||payload_end_!=SIZE_MAX||!limits_.empty()) || pos_!=data_.size() || pos_>limit_ || p>limit_-pos_ || w>limit_-pos_-p) return false;
    if(aliases(v,w))return false;
    data_.resize(pos_+p+w,0);
    auto* dst=data_.data()+pos_+p;
    if(w==1||!swap_needed())std::memcpy(dst,v,w);
    else copy_endian_array(dst,static_cast<const uint8_t*>(v),1,w);
    pos_+=p+w;return true;
}
bool CdrBuffer::read_scalar(void* v,size_t w){
    size_t p;
    if(!depth_valid() || !v || aliases(v,w) || !padding(w,p) || p>remaining() || w>remaining()-p) return false;
    const auto* src=input_data()+pos_+p;
    if(w==1||!swap_needed())std::memcpy(v,src,w);
    else copy_endian_array(static_cast<uint8_t*>(v),src,1,w);
    pos_+=p+w;return true;
}
bool CdrBuffer::write_bytes(const uint8_t* v,size_t n){
    if(borrowed_||(read_depth_||payload_end_!=SIZE_MAX||!limits_.empty()) || pos_!=data_.size() || pos_>limit_ || n>limit_-pos_ || (!v && n)) return false;
    if(n){
        if(aliases(v,n)){
            const auto q=reinterpret_cast<uintptr_t>(v),base=reinterpret_cast<uintptr_t>(data_.data());
            if(q<base||q-base>data_.size()||n>data_.size()-(q-base))return false;
            const size_t offset=q-base;
            // Resize constructs live byte objects and may relocate storage.
            // Recover the source from its offset, not the invalidated pointer.
            // The appended destination is disjoint from the old live range.
            data_.resize(pos_+n);
            std::memcpy(data_.data()+pos_,data_.data()+offset,n);
        }else data_.insert(data_.end(),v,v+n);
    }
    pos_+=n; return true;
}
bool CdrBuffer::read_bytes(uint8_t* v,size_t n){
    if(!depth_valid() || n>remaining() || (!v && n) || aliases(v,n)) return false;
    if(n) std::memmove(v,input_data()+pos_,n);
    pos_+=n; return true;
}
void CdrBuffer::reset_origin() noexcept {(void)try_reset_origin();}
bool CdrBuffer::try_reset_origin() noexcept {if(!idle())return false;origin_=pos_;return true;}
const std::vector<uint8_t>& CdrBuffer::bytes() const noexcept {return data_;}
size_t CdrBuffer::position() const noexcept {return pos_;}
size_t CdrBuffer::remaining() const noexcept {
    const size_t end=limits_.empty()?std::min(input_size(),payload_end_):limits_.back().end;
    return pos_<=end?end-pos_:0;
}
bool CdrBuffer::seek(size_t p) noexcept {
    const size_t end=limits_.empty()?std::min(input_size(),payload_end_):limits_.back().end;
    if(p<origin_ || p>end || (write_depth_&&p!=data_.size()) || (!limits_.empty()&&p<limits_.back().start)) return false;
    pos_=p; return true;
}
bool CdrBuffer::push_read_limit(size_t end){
    if(!depth_valid()||limits_.size()>=max_depth_||end<pos_ || end-pos_>remaining()) return false;
    limits_.push_back({pos_,end}); return true;
}
void CdrBuffer::pop_read_limit() noexcept {if(limits_.size()>limit_floor_) limits_.pop_back();}
bool CdrBuffer::patch_u32(size_t p,uint32_t v){
    if(borrowed_||read_depth_||payload_end_!=SIZE_MAX||p<patch_floor_||!limits_.empty() || p>data_.size() || data_.size()-p<4) return false;
    if(swap_needed())v=reverse_bits_by_byte(v);
    std::memcpy(data_.data()+p,&v,4); return true;
}
namespace {
bool ranges_overlap(const void* p,size_t n,const void* storage,size_t size) noexcept {
    if(!n||!p||!size||!storage)return false;
    const auto q=reinterpret_cast<uintptr_t>(p);
    const auto base=reinterpret_cast<uintptr_t>(storage);
    return q>=base ? q-base<size : base-q<n;
}
}
bool CdrBuffer::aliases_owned(const void* p,size_t n) const noexcept {
    return ranges_overlap(p,n,data_.data(),data_.capacity());
}
bool CdrBuffer::aliases(const void* p,size_t n) const noexcept {
    return aliases_owned(p,n)||(borrowed_&&ranges_overlap(p,n,borrowed_data_,borrowed_size_));
}
bool CdrBuffer::set_payload_end(size_t end) noexcept {
    if(read_depth_||write_depth_||origin_depth_||!limits_.empty()||end<pos_||end>std::min(input_size(),payload_end_))return false;
    payload_end_=end;return true;
}
bool CdrBuffer::configure_decode_limits(size_t elements,size_t depth) noexcept {
    if(!idle()||!depth||depth>128)return false;
    budget_.configure_shared(elements,limit_);max_depth_=depth;return true;
}
bool CdrBuffer::configure_decode_budgets(size_t elements,size_t bytes,size_t depth) noexcept {
    if(!idle()||!depth||depth>128)return false;
    budget_.configure_split(elements,bytes);max_depth_=depth;return true;
}
bool CdrBuffer::consume_elements(size_t n) noexcept {
    return depth_valid()&&budget_.consume_elements(n);
}
bool CdrBuffer::consume_bulk_sequence(size_t count,size_t bytes) noexcept {
    return depth_valid()&&budget_.consume_bulk(count,bytes);
}
bool CdrBuffer::consume_string_bytes(size_t bytes) noexcept {
    return depth_valid()&&budget_.consume_bytes(bytes);
}
CdrBuffer::ReadTransaction::ReadTransaction(CdrBuffer& b) noexcept:b_(b),pos_(b.pos_),origin_(b.origin_),payload_end_(b.payload_end_),floor_(b.limit_floor_),depth_(b.limits_.size()),origin_depth_(b.origin_depth_),read_depth_(b.read_depth_),budget_(b.budget_.snapshot()){
    ++b_.read_depth_;b_.limit_floor_=depth_;
}
CdrBuffer::ReadTransaction::~ReadTransaction(){
    if(active_){b_.pos_=pos_;b_.origin_=origin_;b_.payload_end_=payload_end_;b_.limits_.resize(depth_);b_.budget_.restore(budget_);}
    b_.limit_floor_=floor_;--b_.read_depth_;
}
bool CdrBuffer::ReadTransaction::commit(bool success) noexcept{
    if(success&&active_&&b_.depth_valid()&&b_.limits_.size()==depth_&&b_.origin_depth_==origin_depth_&&b_.read_depth_==read_depth_+1){active_=false;return true;}return false;
}
CdrBuffer::ScopedOrigin::ScopedOrigin(CdrBuffer& b) noexcept:b_(b),origin_(b.origin_){++b_.origin_depth_;b_.origin_=b_.pos_;}
CdrBuffer::ScopedOrigin::~ScopedOrigin(){b_.origin_=origin_;--b_.origin_depth_;}
CdrBuffer::WriteTransaction::WriteTransaction(CdrBuffer& b) noexcept:b_(b),pos_(b.pos_),origin_(b.origin_),floor_(b.patch_floor_),origin_depth_(b.origin_depth_),write_depth_(b.write_depth_),active_(!b.borrowed_&&!b.read_depth_&&b.payload_end_==SIZE_MAX&&b.limits_.empty()&&b.pos_==b.data_.size()&&b.write_depth_<b.max_depth_),valid_(active_){
    if(valid_){++b_.write_depth_;b_.patch_floor_=pos_;}
}
CdrBuffer::WriteTransaction::~WriteTransaction(){
    if(valid_){if(active_){b_.data_.resize(pos_);b_.pos_=pos_;b_.origin_=origin_;}b_.patch_floor_=floor_;--b_.write_depth_;}
}
bool CdrBuffer::WriteTransaction::valid() const noexcept{return valid_;}
bool CdrBuffer::WriteTransaction::commit(bool success) noexcept{
    if(success&&valid_&&active_&&b_.pos_==b_.data_.size()&&b_.origin_depth_==origin_depth_&&b_.write_depth_==write_depth_+1){active_=false;return true;}return false;
}
CdrBuffer::ScopedReadLimit::ScopedReadLimit(CdrBuffer& b,size_t end):b_(b),active_(b.push_read_limit(end)),depth_(b.limits_.size()),floor_(b.limit_floor_){if(active_)b_.limit_floor_=depth_;}
CdrBuffer::ScopedReadLimit::~ScopedReadLimit(){if(active_){b_.limits_.resize(depth_-1);b_.limit_floor_=floor_;}}
bool CdrBuffer::ScopedReadLimit::valid() const noexcept{return active_;}
}
