// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/CollectionCodec.h"
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include <cstdlib>
#include <iostream>
#include <string>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
struct Sample {uint32_t id=7;std::string name="A";};
static bool put_id(CdrBuffer& b,void* p){return b.write_scalar(&static_cast<Sample*>(p)->id,4);}
static bool get_id(CdrBuffer& b,void* p){return b.read_scalar(&static_cast<Sample*>(p)->id,4);}
static bool put_name(CdrBuffer& b,void* p){return ValueCodec::write_string(b,static_cast<Sample*>(p)->name,32);}
static bool get_name(CdrBuffer& b,void* p){return ValueCodec::read_string(b,static_cast<Sample*>(p)->name,32);}
static bool put_plain(CdrBuffer& b,void* p){return put_id(b,p)&&put_name(b,p);}
static bool get_plain(CdrBuffer& b,void* p){return get_id(b,p)&&get_name(b,p);}
static bool put_mutable(CdrBuffer& b,void* p){
    return AggregateCodec::write_mutable_member_compact(b,1,true,4,put_id,p)&&
        AggregateCodec::write_mutable_member_sized(b,2,false,put_name,p)&&
        (b.version()==CdrVersion::XCDR2||Xcdr1Codec::write_sentinel(b));
}
static MemberResult get_member(CdrBuffer& b,uint32_t id,void* p){
    if(id==1)return get_id(b,p)?MemberResult::HANDLED:MemberResult::ERROR;
    if(id==2)return get_name(b,p)?MemberResult::HANDLED:MemberResult::ERROR;
    return MemberResult::UNKNOWN;
}
static bool select_write(void* p,uint32_t& id,BodyCodec& fn){id=5;fn=static_cast<Sample*>(p)->id==7?put_name:nullptr;return true;}
static bool select_read(void* p,uint32_t& id,BodyCodec& fn){id=5;fn=static_cast<Sample*>(p)->id==7?get_name:nullptr;return true;}
static bool put_pair(CdrBuffer& b,size_t,void* p){return put_name(b,p)&&put_id(b,p);}
static bool get_pair(CdrBuffer& b,size_t,void* p){return get_name(b,p)&&get_id(b,p);}
int main(){
    size_t cases=0;
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        const uint32_t required[]={1,2}; Sample input;CdrBuffer b(v,e);
        check(b.set_string_validation(StringValidation::Strict));
        for(auto ext:{Extensibility::FINAL,Extensibility::APPENDABLE,Extensibility::MUTABLE}){
            check(b.reset_output()&&AggregateCodec::write(b,ext,ext==Extensibility::MUTABLE?put_mutable:put_plain,&input));
            const auto raw=b.bytes();
            Sample output{99,"old"};
            auto decode=[&](CdrBuffer& x,Sample& stage){return (ext==Extensibility::MUTABLE?AggregateCodec::read_mutable(x,get_member,&stage,required,2):AggregateCodec::read(x,ext,get_plain,&stage))&&x.remaining()==0;};
            check(b.borrow_input(raw.data(),raw.size()-1)&&!b.decode_atomic(output,decode));
            check(output.id==99&&output.name=="old"&&b.position()==0);
            check(b.borrow_input(raw.data(),raw.size())&&b.decode_atomic(output,decode)&&output.id==7&&output.name=="A");
            check(b.reset_output());++cases;
        }
        for(bool present:{false,true}){
            check(b.reset_output());
            check(v==CdrVersion::XCDR1?AggregateCodec::write_optional_xcdr1(b,3,present,4,put_id,&input):AggregateCodec::write_optional(b,present,put_id,&input));
            check(b.seek(0)); Sample output{99,"old"};bool got=!present;
            check(v==CdrVersion::XCDR1?AggregateCodec::read_optional_xcdr1(b,3,got,get_id,&output):AggregateCodec::read_optional(b,got,get_id,&output));
            check(got==present&&output.id==(present?7u:99u)&&b.remaining()==0);++cases;
        }
        check(b.reset_output()&&AggregateCodec::write_mutable_union_sized(b,put_id,4,select_write,&input,true));
        check(b.seek(0));Sample output{99,"old"};
        check(b.decode_atomic(output,[&](CdrBuffer& x,Sample& stage){
            // 존재 여부도 지역 결과로 두어 전체 객체 commit 전 외부에 반영하지 않는다.
            bool branch=false;
            return AggregateCodec::read_mutable_union(x,get_id,select_read,&stage,{},branch)&&branch&&x.remaining()==0;
        }));
        check(output.id==7&&output.name=="A");++cases;
        for(auto profile:{Xcdr2MapProfile::XTYPES_1_3_PRINTED,Xcdr2MapProfile::COUNTED}){
            check(b.reset_output()&&CollectionCodec::write(b,CollectionKind::MAP,false,1,2,put_pair,&input,profile));
            check(b.seek(0));output={0,""};
            check(b.decode_atomic(output,[&](CdrBuffer& x,Sample& stage){
                size_t count=99;
                return CollectionCodec::read(x,CollectionKind::MAP,false,0,2,get_pair,&stage,count,profile,9)&&count==1&&x.remaining()==0;
            }));
            check(output.id==7&&output.name=="A");++cases;
        }
    }
    std::cout<<"aggregates PASS cases="<<cases<<'\n';
}
