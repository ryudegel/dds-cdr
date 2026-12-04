#include "dds/cdr/CdrBuffer.h"
#include <algorithm>
#include <cstring>
#include <limits>
namespace dds::cdr {
CdrBuffer::CdrBuffer(CdrVersion v, Endianness e, size_t limit):version_(v),endian_(e),limit_(limit){}
bool CdrBuffer::padding(size_t w,size_t& p) const noexcept {
    if(w!=1 && w!=2 && w!=4 && w!=8 && w!=16) return false;
    const size_t a=std::min(w,version_==CdrVersion::XCDR2?size_t(4):size_t(8));
    p=(a-(pos_-origin_)%a)%a;
    return true;
}
bool CdrBuffer::swap_needed() const noexcept {
    const uint16_t one=1;
    return (*reinterpret_cast<const uint8_t*>(&one)==1)!=(endian_==Endianness::LITTLE);
}
bool CdrBuffer::write_array(const void* v,size_t n,size_t w){
    size_t p=0;
    if(!padding(w,p)||(!v&&n)||!limits_.empty()||pos_!=data_.size()||pos_>limit_)return false;
    if(!n)return true;
    if(p>limit_-pos_||n>(limit_-pos_-p)/w)return false;
    const size_t len=n*w;
    const auto* src=static_cast<const uint8_t*>(v);
    data_.resize(pos_+p+len,0);
    auto* dst=data_.data()+pos_+p;
    if(!swap_needed()||w==1)std::memcpy(dst,src,len);
    else for(size_t i=0;i<n;++i)for(size_t j=0;j<w;++j)dst[i*w+j]=src[i*w+w-1-j];
    pos_+=p+len;return true;
}
bool CdrBuffer::read_array(void* v,size_t n,size_t w){
    size_t p=0;
    if(!padding(w,p)||(!v&&n))return false;
    if(!n)return true;
    if(p>remaining()||n>(remaining()-p)/w)return false;
    const size_t len=n*w;
    const auto* src=data_.data()+pos_+p;
    auto* dst=static_cast<uint8_t*>(v);
    if(!swap_needed()||w==1)std::memcpy(dst,src,len);
    else for(size_t i=0;i<n;++i)for(size_t j=0;j<w;++j)dst[i*w+j]=src[i*w+w-1-j];
    pos_+=p+len;return true;
}
bool CdrBuffer::write_scalar(const void* v,size_t w){
    size_t p;
    if(!v || !padding(w,p) || !limits_.empty() || pos_!=data_.size() || pos_>limit_ || p>limit_-pos_ || w>limit_-pos_-p) return false;
    uint8_t raw[16]; std::memcpy(raw,v,w);
    if(swap_needed()) {
        switch(w) {
        case 2: std::swap(raw[0],raw[1]); break;
        case 4: std::reverse(raw,raw+4); break;
        case 8: std::reverse(raw,raw+8); break;
        case 16: std::reverse(raw,raw+16); break;
        default: break;
        }
    }
    data_.resize(pos_+p+w,0);
    std::memcpy(data_.data()+pos_+p,raw,w); pos_+=p+w; return true;
}
bool CdrBuffer::read_scalar(void* v,size_t w){
    size_t p;
    if(!v || !padding(w,p) || p>remaining() || w>remaining()-p) return false;
    uint8_t raw[16]; std::memcpy(raw,data_.data()+pos_+p,w);
    if(swap_needed()) {
        switch(w) {
        case 2: std::swap(raw[0],raw[1]); break;
        case 4: std::reverse(raw,raw+4); break;
        case 8: std::reverse(raw,raw+8); break;
        case 16: std::reverse(raw,raw+16); break;
        default: break;
        }
    }
    std::memcpy(v,raw,w); pos_+=p+w; return true;
}
bool CdrBuffer::write_bytes(const uint8_t* v,size_t n){
    if(!limits_.empty() || pos_!=data_.size() || pos_>limit_ || n>limit_-pos_ || (!v && n)) return false;
    if(n){ std::vector<uint8_t> tmp(v,v+n); data_.insert(data_.end(),tmp.begin(),tmp.end()); }
    pos_+=n; return true;
}
bool CdrBuffer::read_bytes(uint8_t* v,size_t n){
    if(n>remaining() || (!v && n)) return false;
    if(n) std::memmove(v,data_.data()+pos_,n);
    pos_+=n; return true;
}
bool CdrBuffer::load(const uint8_t* v,size_t n){
    if(!limits_.empty() || n>limit_ || (!v && n)) return false;
    std::vector<uint8_t> tmp; if(n) tmp.assign(v,v+n);
    data_.swap(tmp); limits_.clear(); pos_=origin_=0; return true;
}
void CdrBuffer::reset_origin() noexcept {origin_=pos_;}
const std::vector<uint8_t>& CdrBuffer::bytes() const noexcept {return data_;}
size_t CdrBuffer::position() const noexcept {return pos_;}
size_t CdrBuffer::remaining() const noexcept {
    const size_t end=limits_.empty()?data_.size():limits_.back();
    return pos_<=end?end-pos_:0;
}
bool CdrBuffer::seek(size_t p) noexcept {
    const size_t end=limits_.empty()?data_.size():limits_.back();
    if(p<origin_ || p>end) return false;
    pos_=p; return true;
}
bool CdrBuffer::push_read_limit(size_t end){
    if(end<pos_ || end-pos_>remaining()) return false;
    limits_.push_back(end); return true;
}
void CdrBuffer::pop_read_limit() noexcept {if(!limits_.empty()) limits_.pop_back();}
bool CdrBuffer::patch_u32(size_t p,uint32_t v){
    if(!limits_.empty() || p>data_.size() || data_.size()-p<4) return false;
    uint8_t raw[4]; std::memcpy(raw,&v,4);
    if(swap_needed()) std::reverse(raw,raw+4);
    std::memcpy(data_.data()+p,raw,4); return true;
}
CdrBuffer::ReadTransaction::ReadTransaction(CdrBuffer& b) noexcept:b_(b),pos_(b.pos_),origin_(b.origin_){}
CdrBuffer::ReadTransaction::~ReadTransaction(){if(active_){b_.pos_=pos_;b_.origin_=origin_;}}
bool CdrBuffer::ReadTransaction::commit(bool success) noexcept{if(success)active_=false;return success;}
CdrBuffer::ScopedOrigin::ScopedOrigin(CdrBuffer& b) noexcept:b_(b),origin_(b.origin_){b.reset_origin();}
CdrBuffer::ScopedOrigin::~ScopedOrigin(){b_.origin_=origin_;}
CdrBuffer::WriteTransaction::WriteTransaction(CdrBuffer& b) noexcept:b_(b),pos_(b.pos_),origin_(b.origin_),active_(b.limits_.empty()&&b.pos_==b.data_.size()),valid_(active_){}
CdrBuffer::WriteTransaction::~WriteTransaction(){if(active_){b_.data_.resize(pos_);b_.pos_=pos_;b_.origin_=origin_;}}
bool CdrBuffer::WriteTransaction::valid() const noexcept{return valid_;}
bool CdrBuffer::WriteTransaction::commit(bool success) noexcept{if(success&&valid_){active_=false;return true;}return false;}
CdrBuffer::ScopedReadLimit::ScopedReadLimit(CdrBuffer& b,size_t end):b_(b),active_(b.push_read_limit(end)){}
CdrBuffer::ScopedReadLimit::~ScopedReadLimit(){if(active_) b_.pop_read_limit();}
bool CdrBuffer::ScopedReadLimit::valid() const noexcept{return active_;}
}
