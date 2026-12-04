#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/CdrSizeCalculator.h"
#include <cstdlib>
#include <stdexcept>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
struct Body{size_t count,width,calls=0;std::vector<uint8_t> data;};
static bool put(CdrBuffer& b,void* ctx){
    auto& s=*static_cast<Body*>(ctx);++s.calls;
    return ValueCodec::write_primitive_sequence(b,s.data.data(),s.count,s.width,s.count);
}
static void word(std::vector<uint8_t>& out,uint32_t value,bool le){
    for(unsigned i=0;i<4;++i)out.push_back(static_cast<uint8_t>(value>>(8u*(le?i:3u-i))));
}
int main(){
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(bool mu:{false,true})
    for(uint8_t lc:{uint8_t(5),uint8_t(6),uint8_t(7)})
    for(size_t n:{size_t(0),size_t(1),size_t(3),size_t(131073)}){
        const size_t w=lc==5?1u:lc==6?4u:8u;
        Body s{n,w,0,std::vector<uint8_t>(n*w,0x51)};
        CdrBuffer b(CdrVersion::XCDR2,e);
        const uint8_t prefix=9;
        check(b.write_bytes(&prefix,1));
        check(AggregateCodec::write_mutable_member_reused_length(b,7,mu,lc,put,&s)&&s.calls==1);
        std::vector<uint8_t> expected{prefix,0,0,0};
        word(expected,(mu?0x80000000u:0u)|(static_cast<uint32_t>(lc)<<28)|7u,e==Endianness::LITTLE);
        word(expected,static_cast<uint32_t>(n),e==Endianness::LITTLE);
        expected.insert(expected.end(),s.data.begin(),s.data.end());
        check(b.bytes()==expected);
        CdrSizeCalculator size(CdrVersion::XCDR2);
        check(size.bytes(1)&&size.emheader(lc)&&size.sequence(n,w)&&size.size()==expected.size());
        check(b.borrow_input(expected.data(),expected.size())&&b.seek(1));
        MemberHeader h;
        check(Xcdr2Codec::read_member_header(b,h)&&h.id==7&&h.must_understand==mu&&h.length_code==lc&&h.end==expected.size());
        std::vector<uint8_t> result;
        check(ValueCodec::read_primitive_sequence(b,result,w,n)&&result==s.data&&b.remaining()==0);
        check(b.reset_output()&&b.write_bytes(&prefix,1));
        const auto before=b.bytes();
        auto bad=[](CdrBuffer& buf,void*){const uint32_t count=UINT32_MAX;return buf.write_scalar(&count,4);};
        auto short_body=[](CdrBuffer& buf,void*){const uint8_t x=1;return buf.write_scalar(&x,1);};
        auto throws=[](CdrBuffer& buf,void* p)->bool{check(put(buf,p));throw std::runtime_error("rollback");};
        check(!AggregateCodec::write_mutable_member_reused_length(b,7,mu,lc,bad,nullptr)&&b.bytes()==before&&b.position()==1);
        check(!AggregateCodec::write_mutable_member_reused_length(b,7,mu,lc,short_body,nullptr)&&b.bytes()==before);
        bool caught=false;
        try{AggregateCodec::write_mutable_member_reused_length(b,7,mu,lc,throws,&s);}catch(const std::runtime_error&){caught=true;}
        check(caught&&b.bytes()==before&&b.position()==1&&b.idle());
        {CdrBuffer::WriteTransaction outer(b);check(AggregateCodec::write_mutable_member_reused_length(b,7,mu,lc,put,&s));}
        check(b.bytes()==before&&b.position()==1);
        CdrBuffer v1(CdrVersion::XCDR1,e);
        const auto calls=s.calls;
        check(!AggregateCodec::write_mutable_member_reused_length(v1,7,mu,lc,put,&s)&&s.calls==calls);
        check(!AggregateCodec::write_mutable_member_reused_length(b,7,mu,4,put,&s)&&s.calls==calls);
    }
}
