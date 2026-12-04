#include "dds/cdr/CdrBuffer.h"
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Encapsulation.h"
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/CollectionCodec.h"
#include <cstdlib>
#include <random>
using namespace dds::cdr;
static bool body(CdrBuffer& b,void*){uint32_t x=0;return b.read_scalar(&x,4);}
static MemberResult member(CdrBuffer& b,uint32_t id,void*){return id==1?(body(b,nullptr)?MemberResult::HANDLED:MemberResult::ERROR):MemberResult::UNKNOWN;}
static bool branch(void*,uint32_t& id,BodyCodec& fn){id=1;fn=body;return true;}
static bool element(CdrBuffer& b,size_t,void*){return body(b,nullptr);}
static bool put(CdrBuffer& b,size_t i,void*){uint32_t x=static_cast<uint32_t>(i+5);return b.write_scalar(&x,4);}
static bool put_body(CdrBuffer& b,void*){return put(b,0,nullptr);}
static bool put_branch(void*,uint32_t& id,BodyCodec& fn){id=1;fn=put_body;return true;}
static bool put_pair(CdrBuffer& b,size_t i,void*){return put(b,i,nullptr)&&ValueCodec::write_string(b,"value",64);}
static bool get_pair(CdrBuffer& b,size_t,void*){std::string s;return body(b,nullptr)&&ValueCodec::read_string(b,s,64);}
static bool put_struct(CdrBuffer& b,void*){
 return AggregateCodec::write_mutable_member(b,1,false,4,put_body,nullptr)&&
 (b.version()==CdrVersion::XCDR2||Xcdr1Codec::write_sentinel(b));
}
static std::vector<uint8_t> corpus(CdrVersion v,Endianness e,unsigned kind){
 CdrBuffer b(v,e,4096);bool ok=false;
 switch(kind){
 case 0:ok=ValueCodec::write_string(b,"sample",64);break;
 case 1:ok=ValueCodec::write_wstring(b,u"sample",64);break;
 case 2:{uint32_t a[]={5,9,17};ok=ValueCodec::write_primitive_sequence(b,a,3,4,64);break;}
 case 3:ok=ValueCodec::write_bool(b,true);break;
 case 4:ok=CollectionCodec::write(b,CollectionKind::ARRAY,false,3,64,put,nullptr);break;
 case 5:ok=CollectionCodec::write(b,CollectionKind::MAP,false,3,64,put_pair,nullptr);break;
 case 6:ok=ValueCodec::write_enum(b,5,8);break;
 case 7:ok=ValueCodec::write_bitmask(b,5,8);break;
 case 8:ok=AggregateCodec::write_mutable_union(b,put_body,4,put_branch,4,nullptr);break;
 default:ok=AggregateCodec::write(b,Extensibility::MUTABLE,put_struct,nullptr);break;
 }
 if(!ok)std::abort();
 return b.bytes();
}
int main(){
 std::mt19937 rng(20261204);
 for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto e:{Endianness::LITTLE,Endianness::BIG}){
 CdrBuffer b(v,e,4096);
 for(unsigned i=0;i<500000;++i){
 std::vector<uint8_t> raw(rng()%65);
 for(auto& x:raw)x=static_cast<uint8_t>(rng());
 if(!b.load(raw.data(),raw.size()))std::abort();
 bool ok=false;
 switch(i%12){
 case 0:{std::string s;ok=ValueCodec::read_string(b,s,64);break;}
 case 1:{std::u16string s;ok=ValueCodec::read_wstring(b,s,64);break;}
 case 2:{std::vector<uint8_t> s;ok=ValueCodec::read_primitive_sequence(b,s,4,64);break;}
 case 3:{bool x=false;ok=ValueCodec::read_bool(b,x);break;}
 case 4:{MemberHeader h;ok=Xcdr2Codec::read_member_header(b,h);break;}
 case 5:{ParameterHeader h;ok=Xcdr1Codec::read_parameter_header(b,h);break;}
 case 6:{size_t end=0;ok=Xcdr2Codec::read_delimited(b,end);break;}
 case 7:ok=AggregateCodec::read_mutable(b,member,nullptr);break;
 case 8:ok=AggregateCodec::read_mutable_union(b,body,branch,nullptr);break;
 case 9:{size_t n=0;ok=CollectionCodec::read(b,CollectionKind::SEQUENCE,false,0,64,element,nullptr,n);break;}
 case 10:{bool p=false;ok=v==CdrVersion::XCDR1?AggregateCodec::read_optional_xcdr1(b,1,p,body,nullptr):AggregateCodec::read_optional(b,p,body,nullptr);break;}
 default:{Encapsulation h;ok=read_encapsulation(b,WireContext::RTPS,h);break;}
 }
 if(b.position()>raw.size()||(!ok&&b.position()!=0))std::abort();
 }
 for(unsigned kind=0;kind<10;++kind){
 const auto seed=corpus(v,e,kind);
 for(unsigned i=0;i<25000;++i){
 auto raw=seed;
 if(i%4==1&&!raw.empty())raw[rng()%raw.size()]^=static_cast<uint8_t>(1u<<(rng()%8));
 if(i%4==2)raw.resize(rng()%(raw.size()+1));
 if(i%4==3)raw.push_back(static_cast<uint8_t>(rng()));
 if(!b.load(raw.data(),raw.size()))std::abort();
 bool ok=false;
 switch(kind){
 case 0:{std::string x;ok=ValueCodec::read_string(b,x,64);break;}
 case 1:{std::u16string x;ok=ValueCodec::read_wstring(b,x,64);break;}
 case 2:{std::vector<uint8_t> x;ok=ValueCodec::read_primitive_sequence(b,x,4,64);break;}
 case 3:{bool x=false;ok=ValueCodec::read_bool(b,x);break;}
 case 4:case 5:{size_t n=0;ok=CollectionCodec::read(b,kind==4?CollectionKind::ARRAY:CollectionKind::MAP,false,3,64,kind==4?element:get_pair,nullptr,n);break;}
 case 6:{int32_t x=0;ok=ValueCodec::read_enum(b,x,8);break;}
 case 7:{uint64_t x=0;ok=ValueCodec::read_bitmask(b,x,8);break;}
 case 8:ok=AggregateCodec::read_mutable_union(b,body,branch,nullptr);break;
 default:ok=AggregateCodec::read_mutable(b,member,nullptr);break;
 }
 if(b.position()>raw.size()||(!ok&&b.position()!=0)||(i%4==0&&(!ok||b.remaining()!=0)))std::abort();
 }
 }
 }
}
