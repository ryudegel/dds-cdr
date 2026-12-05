#include "dds/cdr/CdrSizeCalculator.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <algorithm>
#include <limits>
namespace dds::cdr {
CdrSizeCalculator::CdrSizeCalculator(CdrVersion v,size_t limit):version_(v),limit_(limit){}
bool CdrSizeCalculator::bytes(size_t n){if(n>limit_-size_)return false;size_+=n;return true;}
bool CdrSizeCalculator::array(size_t n,size_t w){
    if(w!=1&&w!=2&&w!=4&&w!=8&&w!=16)return false;
    if(!n)return true;
    const size_t a=std::min(w,version_==CdrVersion::XCDR2?size_t(4):size_t(8));
    const size_t p=(a-(size_-origin_)%a)%a;
    if(p>limit_-size_||n>(limit_-size_-p)/w)return false;
    size_+=p+n*w;return true;
}
bool CdrSizeCalculator::scalar(size_t w){return array(1,w);}
bool CdrSizeCalculator::string(size_t n){
    if(n>=std::numeric_limits<uint32_t>::max())return false;
    auto tmp=*this;if(!tmp.scalar(4)||!tmp.bytes(n+1))return false;*this=tmp;return true;
}
bool CdrSizeCalculator::wstring(size_t n){
    if(n>std::numeric_limits<uint32_t>::max()/2u)return false;
    auto tmp=*this;if(!tmp.scalar(4)||!tmp.array(n,2))return false;*this=tmp;return true;
}
bool CdrSizeCalculator::sequence(size_t n,size_t w){
    if(n>std::numeric_limits<uint32_t>::max())return false;
    auto tmp=*this;if(!tmp.scalar(4)||!tmp.array(n,w))return false;*this=tmp;return true;
}
bool CdrSizeCalculator::encapsulation(){if(size_||!bytes(4))return false;origin_=size_;encapsulated_=true;return true;}
bool CdrSizeCalculator::finish_rtps_encapsulation(){
    if(!encapsulated_)return false;
    const size_t pad=(size_t(0)-size_)&size_t(3);
    if(!bytes(pad))return false;
    // A nonzero padding count is now recorded in the real RTPS header.
    // Its finalizer rejects another call, even if the cursor advances.
    if(pad)encapsulated_=false;
    return true;
}
bool CdrSizeCalculator::sentinel(){return version_==CdrVersion::XCDR1&&scalar(4);}
bool CdrSizeCalculator::enum_value(unsigned bits){return bits&&bits<=32&&scalar(bits<=8?1u:bits<=16?2u:4u);}
bool CdrSizeCalculator::bitmask_value(unsigned bits){return bits&&bits<=64&&scalar(bits<=8?1u:bits<=16?2u:bits<=32?4u:8u);}
bool CdrSizeCalculator::optional_xcdr2(){return version_==CdrVersion::XCDR2&&scalar(1);}
bool CdrSizeCalculator::dheader(){return version_==CdrVersion::XCDR2&&scalar(4);}
bool CdrSizeCalculator::emheader(uint8_t lc){return version_==CdrVersion::XCDR2&&lc<=7&&array(lc==4?2:1,4);}
bool CdrSizeCalculator::compact_emheader(uint32_t length){return emheader(Xcdr2Codec::compact_length_code(length));}
bool CdrSizeCalculator::parameter_header(uint32_t id,uint32_t length){return version_==CdrVersion::XCDR1&&id<0x0fffffffu&&array(id<=0x3f00u&&length<=0xffffu?1:3,4);}
bool CdrSizeCalculator::sized_member_header(uint32_t id){
    if(id>=0x0fffffffu)return false;
    return version_==CdrVersion::XCDR1?array(3,4):emheader(4);
}
size_t CdrSizeCalculator::size() const noexcept{return size_;}
}
