// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrBuffer.h"
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Encapsulation.h"
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/CollectionCodec.h"
#include <cstdlib>
#include <random>
#include <stdexcept>
#include <iostream>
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
// Valid seeds exercise new header writers and atomic publication.
struct NewBody {
 uint8_t lc;
 std::vector<uint8_t> data;
 bool fail=false,throws=false;
};
static bool write_new_body(CdrBuffer& b,void* ctx){
 auto& s=*static_cast<NewBody*>(ctx);
 const size_t w=s.lc==6?4u:s.lc==7?8u:1u;
 if(!ValueCodec::write_primitive_sequence(b,s.data.data(),s.data.size()/w,w,128))return false;
 if(s.throws)throw std::runtime_error("fuzz rollback");
 return !s.fail;
}
static bool decode_new_member(CdrBuffer& b,uint8_t lc,std::vector<uint8_t>& output){
 const size_t width=lc==6?4u:lc==7?8u:1u;
 return b.decode_atomic(output,[&](CdrBuffer& in,std::vector<uint8_t>& staging){
   size_t end=0;
   if(in.version()==CdrVersion::XCDR1){
     ParameterHeader h;
     if(!Xcdr1Codec::read_parameter_header(in,h)||h.sentinel||h.id!=7)return false;
     end=h.end;
   }else{
     MemberHeader h;
     if(!Xcdr2Codec::read_member_header(in,h)||h.id!=7||h.length_code!=lc)return false;
     end=h.end;
   }
   CdrBuffer::ScopedReadLimit limit(in,end);
   if(!limit.valid())return false;
   if(in.version()==CdrVersion::XCDR1){
     CdrBuffer::ScopedOrigin origin(in);
     return ValueCodec::read_primitive_sequence(in,staging,width,128)&&in.remaining()==0;
   }
   return ValueCodec::read_primitive_sequence(in,staging,width,128)&&in.remaining()==0;
 });
}
static void fuzz_new_members(std::mt19937& rng){
 size_t cases=0;
 for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
 for(auto e:{Endianness::LITTLE,Endianness::BIG})
 for(uint8_t lc:{uint8_t(4),uint8_t(5),uint8_t(6),uint8_t(7)}){
   if(v==CdrVersion::XCDR1&&lc!=4)continue;
   CdrBuffer b(v,e,4096);
   const size_t width=lc==6?4u:lc==7?8u:1u;
   for(unsigned i=0;i<10000;++i){
     NewBody state{lc,std::vector<uint8_t>((rng()%65)*width),false,false};
     for(auto& x:state.data)x=static_cast<uint8_t>(rng());
     if(!b.reset_output())std::abort();
     const uint8_t prefix=0xa5;
     if(!b.write_bytes(&prefix,1))std::abort();
     auto encode=[&](){return lc==4?AggregateCodec::write_mutable_member_sized(b,7,true,write_new_body,&state):
       AggregateCodec::write_mutable_member_reused_length(b,7,true,lc,write_new_body,&state);};
     if(i%5==0){
       state.fail=true;
       if(encode()||b.position()!=1||b.bytes()!=std::vector<uint8_t>{prefix}||!b.idle())std::abort();
       state.fail=false;state.throws=true;
       bool caught=false;
       try{encode();}catch(const std::runtime_error&){caught=true;}
       if(!caught||b.position()!=1||b.bytes()!=std::vector<uint8_t>{prefix}||!b.idle())std::abort();
       state.throws=false;
     }
     if(!encode())std::abort();
     auto raw=b.bytes();
     const bool clean=i%4==0;
     if(i%4==1)raw[rng()%raw.size()]^=static_cast<uint8_t>(1u<<(rng()%8));
     if(i%4==2)raw.resize(rng()%(raw.size()+1));
     if(i%4==3)raw.push_back(static_cast<uint8_t>(rng()));
     if(!(i%2?b.borrow_input(raw.data(),raw.size()):b.load(raw.data(),raw.size())))std::abort();
     if(!raw.empty()){
       if(!b.seek(1))std::abort();
       std::vector<uint8_t> out{0x99,0x88};
       const bool ok=decode_new_member(b,lc,out);
       if(!b.idle()||b.position()>raw.size()||(!ok&&(b.position()!=1||out!=std::vector<uint8_t>{0x99,0x88})))std::abort();
       if(clean&&(!ok||out!=state.data||b.remaining()!=0))std::abort();
       ++cases;
     }
     if(!b.reset_output())std::abort();
   }
 }
 std::cout<<"New member mutation cases: "<<cases<<'\n';
}
int main(){
 std::mt19937 rng(20261204);
 fuzz_new_members(rng);
 rng.seed(20261204);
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
