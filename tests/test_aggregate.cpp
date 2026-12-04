#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <cstdlib>
using namespace dds::cdr;
static void check(bool v){if(!v)std::abort();}
static bool put(CdrBuffer& b,void*){uint32_t x=7;return b.write_scalar(&x,4);}
static bool get(CdrBuffer& b,void*){uint32_t x=0;return b.read_scalar(&x,4)&&x==7;}
static bool put_mut(CdrBuffer& b,void*){return Xcdr2Codec::write_member_header(b,1,false,2)&&put(b,nullptr);}
static bool get_mut(CdrBuffer& b,void*){MemberHeader h;return Xcdr2Codec::read_member_header(b,h)&&h.id==1&&get(b,nullptr)&&b.position()==h.end;}
int main(){
    for(auto e:{Extensibility::FINAL,Extensibility::APPENDABLE,Extensibility::MUTABLE}){
        CdrBuffer b(CdrVersion::XCDR2,Endianness::LITTLE);
        check(AggregateCodec::write(b,e,e==Extensibility::MUTABLE?put_mut:put,nullptr));
        std::vector<uint8_t> g;
        if(e==Extensibility::APPENDABLE)g={4,0,0,0};
        if(e==Extensibility::MUTABLE)g={8,0,0,0,1,0,0,0x20};
        g.insert(g.end(),{7,0,0,0});
        check(b.bytes()==g);check(b.load(g.data(),g.size()));
        check(AggregateCodec::read(b,e,e==Extensibility::MUTABLE?get_mut:get,nullptr)&&b.remaining()==0);
    }
    CdrBuffer b(CdrVersion::XCDR2,Endianness::LITTLE);
    check(AggregateCodec::write_optional(b,true,put,nullptr));
    check(AggregateCodec::write_optional(b,false,nullptr,nullptr));
    const std::vector<uint8_t> g={1,0,0,0,7,0,0,0,0};
    check(b.bytes()==g);check(b.load(g.data(),g.size()));
    bool p=false;check(AggregateCodec::read_optional(b,p,get,nullptr)&&p);
    check(AggregateCodec::read_optional(b,p,nullptr,nullptr)&&!p);
    CdrBuffer u(CdrVersion::XCDR1,Endianness::LITTLE);
    check(AggregateCodec::union_body(u,put,put,nullptr));
    check(u.bytes()==std::vector<uint8_t>({7,0,0,0,7,0,0,0}));
    check(u.load(u.bytes().data(),u.bytes().size()));check(AggregateCodec::union_body(u,get,get,nullptr));
}
