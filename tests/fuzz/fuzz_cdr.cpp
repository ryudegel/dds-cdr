#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/CollectionCodec.h"
#include "dds/cdr/Encapsulation.h"
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <cstdlib>
using namespace dds::cdr;
namespace {
void check(bool ok){if(!ok)std::abort();}
bool body(CdrBuffer& b,void*){uint32_t x=0;return b.read_scalar(&x,4);}
MemberResult member(CdrBuffer& b,uint32_t id,void*){return id==1?(body(b,nullptr)?MemberResult::HANDLED:MemberResult::ERROR):MemberResult::UNKNOWN;}
bool select(void*,uint32_t& id,BodyCodec& codec){id=1;codec=body;return true;}
bool element(CdrBuffer& b,size_t,void*){return body(b,nullptr);}
bool pair(CdrBuffer& b,size_t,void*){std::string x;return body(b,nullptr)&&ValueCodec::read_string(b,x,128);}
struct Result {bool ok;size_t position,remaining;};
Result run(const uint8_t* data,size_t size,unsigned op,uint8_t flags,bool borrowed,StringValidation policy){
    const auto v=(flags&1)?CdrVersion::XCDR2:CdrVersion::XCDR1;
    const auto e=(flags&2)?Endianness::BIG:Endianness::LITTLE;
    const Xcdr1CompatOptions compat{(flags&4)?Xcdr1ParameterProfile::OPENDDS_LEGACY_USER_TYPE:Xcdr1ParameterProfile::STRICT,bool(flags&8)};
    const auto profile=(flags&16)?Xcdr2MapProfile::COUNTED:Xcdr2MapProfile::XTYPES_1_3_PRINTED;
    CdrBuffer b(v,e,4096);check(b.set_string_validation(policy));check(b.configure_decode_budgets(128,4096,16));
    check(borrowed?b.borrow_input(data,size):b.load(data,size));
    bool ok=false;
    switch(op){
    case 0:{std::string s="old";ok=ValueCodec::read_string(b,s,128);if(!ok)check(s=="old");break;}
    case 1:{std::u16string s=u"old";ok=ValueCodec::read_wstring(b,s,128);if(!ok)check(s==u"old");break;}
    case 2:{std::vector<uint8_t> s{42};ok=ValueCodec::read_primitive_sequence(b,s,size_t(1)<<((flags>>5)%5),128);if(!ok)check(s==std::vector<uint8_t>{42});break;}
    case 3:{bool x=false;ok=ValueCodec::read_bool(b,x);break;}
    case 4:{MemberHeader h;ok=Xcdr2Codec::read_member_header(b,h);if(ok)check(h.id!=0x0fffffffu&&h.end<=size);break;}
    case 5:{ParameterHeader h;ok=Xcdr1Codec::read_parameter_header(b,h,compat.header);if(ok)check(h.id!=0x0fffffffu&&h.end<=size);break;}
    case 6:{size_t end=0;ok=Xcdr2Codec::read_delimited(b,end);if(ok)check(end<=size);break;}
    case 7:ok=AggregateCodec::read_mutable_with_options(b,member,nullptr,nullptr,0,v==CdrVersion::XCDR1?compat:Xcdr1CompatOptions{});break;
    case 8:{bool present=false;ok=AggregateCodec::read_mutable_union(b,body,select,nullptr,{},present,v==CdrVersion::XCDR1?compat:Xcdr1CompatOptions{});if(!ok)check(!present);break;}
    case 9:{size_t n=999;ok=CollectionCodec::read(b,CollectionKind::SEQUENCE,false,0,128,element,nullptr,n,profile,4);check(ok?n<=128:n==999);break;}
    case 10:{bool p=false;ok=v==CdrVersion::XCDR1?AggregateCodec::read_optional_xcdr1(b,1,p,body,nullptr,Xcdr1MemberTail::EXACT,compat):AggregateCodec::read_optional(b,p,body,nullptr);if(!ok)check(!p);break;}
    case 11:{Encapsulation h;ok=read_encapsulation(b,(flags&32)?WireContext::XTYPES:WireContext::RTPS,h,(flags&64)?RtpsOptionsPolicy::IGNORE_UNASSIGNED:RtpsOptionsPolicy::STRICT);break;}
    case 12:{size_t n=999;ok=CollectionCodec::read(b,CollectionKind::MAP,false,0,128,pair,nullptr,n,profile,9);check(ok?n<=128:n==999);break;}
    case 13:{int32_t x=99;ok=ValueCodec::read_enum(b,x,(flags>>3)%32+1);if(!ok)check(x==99);break;}
    case 14:{uint64_t x=99;ok=ValueCodec::read_bitmask(b,x,(flags>>2)%64+1);if(!ok)check(x==99);break;}
    default:{std::vector<uint8_t> dst{42},work(64,0);ok=b.decode_atomic_with_staging(dst,work,[](CdrBuffer& in,std::vector<uint8_t>& s){return ValueCodec::read_primitive_sequence(in,s,1,128)&&in.remaining()==0;});if(!ok)check(dst==std::vector<uint8_t>{42});break;}
    }
    check(b.idle()&&b.position()<=size&&b.remaining()<=size-b.position());
    if(!ok){check(b.position()==0&&b.remaining()==size&&b.consume_elements(128));}
    return {ok,b.position(),b.remaining()};
}
}
extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data,size_t size){
    if(size<2||size>4098)return 0;
    for(auto policy:{StringValidation::Basic,StringValidation::Strict}){
        const auto a=run(data+2,size-2,data[0]%16,data[1],false,policy);
        const auto b=run(data+2,size-2,data[0]%16,data[1],true,policy);
        check(a.ok==b.ok&&a.position==b.position&&a.remaining==b.remaining);
    }
    return 0;
}
