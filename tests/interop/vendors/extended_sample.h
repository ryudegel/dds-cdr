// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include "sample.h"
#include "dds/cdr/Xcdr1Codec.h"
namespace interop {
inline bool put_tag(dc::CdrBuffer& b,void* p){return b.write_scalar(&static_cast<Sample*>(p)->tag,4);}
inline bool get_tag(dc::CdrBuffer& b,void* p){return b.read_scalar(&static_cast<Sample*>(p)->tag,4);}
inline bool put_stamp(dc::CdrBuffer& b,void* p){return b.write_scalar(&static_cast<Sample*>(p)->stamp,8);}
inline bool get_stamp(dc::CdrBuffer& b,void* p){return b.read_scalar(&static_cast<Sample*>(p)->stamp,8);}
inline bool put_text(dc::CdrBuffer& b,void* p){return dc::ValueCodec::write_string(b,static_cast<Sample*>(p)->text,262144);}
inline bool get_text(dc::CdrBuffer& b,void* p){return dc::ValueCodec::read_string(b,static_cast<Sample*>(p)->text,262144);}
inline bool put_members(dc::CdrBuffer& b,void* p){
    auto& s=*static_cast<Sample*>(p);
    return dc::AggregateCodec::write_mutable_member_compact(b,0,false,4,put_tag,p)
        &&dc::AggregateCodec::write_mutable_member_compact(b,1,false,8,put_stamp,p)
        &&dc::AggregateCodec::write_mutable_member(b,2,false,static_cast<uint32_t>(s.text.size()+5),put_text,p)
        &&(b.version()==dc::CdrVersion::XCDR2||dc::Xcdr1Codec::write_sentinel(b));
}
inline dc::MemberResult get_member(dc::CdrBuffer& b,uint32_t id,void* p){
    bool ok=false;
    switch(id){case 0:ok=get_tag(b,p);break;case 1:ok=get_stamp(b,p);break;case 2:ok=get_text(b,p);break;default:return dc::MemberResult::UNKNOWN;}
    return ok?dc::MemberResult::HANDLED:dc::MemberResult::ERROR;
}
inline std::vector<uint8_t> extended_encode(dc::CdrVersion v,dc::Endianness e,dc::Extensibility ext,Sample s){
    if(ext!=dc::Extensibility::MUTABLE)return encode(v,e,ext,s,false);
    dc::CdrBuffer b(v,e);
    check(dc::AggregateCodec::write(b,ext,put_members,&s),"mutable encode");
    return b.bytes();
}
inline void extended_decode(dc::CdrVersion v,dc::Endianness e,dc::Extensibility ext,const std::vector<uint8_t>& wire,const Sample& s,dc::Xcdr1MutableProfile profile=dc::Xcdr1MutableProfile::STRICT){
    if(ext!=dc::Extensibility::MUTABLE){decode(v,e,ext,wire,s,false);return;}
    dc::CdrBuffer b(v,e);Sample out{};out.tag=0;out.stamp=0;
    const uint32_t required[]={0,1,2};
    check(b.borrow_input(wire.data(),wire.size())&&dc::AggregateCodec::read_mutable(b,get_member,&out,required,3,profile)&&equal(out,s)&&b.remaining()==0,"mutable decode exact");
}
struct Choice {int32_t disc=0;uint32_t number=0xabcdef01u;std::string text;};
inline bool choice_put(dc::CdrBuffer& b,void* p){
    auto& s=*static_cast<Choice*>(p);
    return b.write_scalar(&s.disc,4)&&(s.disc==0?b.write_scalar(&s.number,4):dc::ValueCodec::write_string(b,s.text,262144));
}
inline bool choice_get(dc::CdrBuffer& b,void* p){
    auto& s=*static_cast<Choice*>(p);
    return b.read_scalar(&s.disc,4)&&(s.disc==0?b.read_scalar(&s.number,4):dc::ValueCodec::read_string(b,s.text,262144));
}
inline std::vector<uint8_t> choice_encode(dc::CdrVersion v,dc::Endianness e,Choice s,bool header=false){
    dc::CdrBuffer b(v,e);
    check(!header||dc::write_encapsulation(b,dc::Encoding::PLAIN,dc::WireContext::RTPS),"union header");
    check(dc::AggregateCodec::write(b,dc::Extensibility::FINAL,choice_put,&s),"union encode");
    return b.bytes();
}
inline void choice_decode(dc::CdrVersion v,dc::Endianness e,const std::vector<uint8_t>& wire,const Choice& s,bool header=false){
    dc::CdrBuffer b(v,e);Choice out;
    check(b.borrow_input(wire.data(),wire.size()),"union bind");
    dc::Encapsulation h;
    check(!header||(dc::read_encapsulation(b,dc::WireContext::RTPS,h,dc::RtpsOptionsPolicy::IGNORE_UNASSIGNED)&&h.version==v&&h.endian==e&&h.encoding==dc::Encoding::PLAIN),"union encapsulation");
    check(dc::AggregateCodec::read(b,dc::Extensibility::FINAL,choice_get,&out)&&b.remaining()==0&&out.disc==s.disc&&(s.disc==0?out.number==s.number:out.text==s.text),"union decode exact");
}
struct OptionalSample {uint32_t tag=0x12345678u;bool present=false;uint32_t opt=0xabcdef01u;std::string text;};
inline bool opt_put(dc::CdrBuffer& b,void* p){return b.write_scalar(&static_cast<OptionalSample*>(p)->opt,4);}
inline bool opt_get(dc::CdrBuffer& b,void* p){return b.read_scalar(&static_cast<OptionalSample*>(p)->opt,4);}
inline bool optional_put(dc::CdrBuffer& b,void* p){
    auto& s=*static_cast<OptionalSample*>(p);
    return b.write_scalar(&s.tag,4)&&(b.version()==dc::CdrVersion::XCDR2?dc::AggregateCodec::write_optional(b,s.present,opt_put,p):dc::AggregateCodec::write_optional_xcdr1(b,1,s.present,4,opt_put,p))&&dc::ValueCodec::write_string(b,s.text,262144);
}
inline bool optional_get(dc::CdrBuffer& b,void* p){
    auto& s=*static_cast<OptionalSample*>(p);
    return b.read_scalar(&s.tag,4)&&(b.version()==dc::CdrVersion::XCDR2?dc::AggregateCodec::read_optional(b,s.present,opt_get,p):dc::AggregateCodec::read_optional_xcdr1(b,1,s.present,opt_get,p))&&dc::ValueCodec::read_string(b,s.text,262144);
}
inline std::vector<uint8_t> optional_encode(dc::CdrVersion v,dc::Endianness e,OptionalSample s){
    dc::CdrBuffer b(v,e);check(dc::AggregateCodec::write(b,dc::Extensibility::FINAL,optional_put,&s),"optional encode");return b.bytes();
}
inline void optional_decode(dc::CdrVersion v,dc::Endianness e,const std::vector<uint8_t>& wire,const OptionalSample& s){
    dc::CdrBuffer b(v,e);OptionalSample out;
    check(b.borrow_input(wire.data(),wire.size())&&dc::AggregateCodec::read(b,dc::Extensibility::FINAL,optional_get,&out)&&b.remaining()==0&&out.tag==s.tag&&out.present==s.present&&(!s.present||out.opt==s.opt)&&out.text==s.text,"optional decode exact");
}
}
