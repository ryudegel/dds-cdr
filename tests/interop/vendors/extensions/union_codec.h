// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include "../extended_sample.h"
namespace interop {
inline bool put_disc(dc::CdrBuffer& b,void* p){return b.write_scalar(&static_cast<Choice*>(p)->disc,4);}
inline bool get_disc(dc::CdrBuffer& b,void* p){return b.read_scalar(&static_cast<Choice*>(p)->disc,4);}
inline bool put_number(dc::CdrBuffer& b,void* p){return b.write_scalar(&static_cast<Choice*>(p)->number,4);}
inline bool get_number(dc::CdrBuffer& b,void* p){return b.read_scalar(&static_cast<Choice*>(p)->number,4);}
inline bool put_choice_text(dc::CdrBuffer& b,void* p){return dc::ValueCodec::write_string(b,static_cast<Choice*>(p)->text,262144);}
inline bool get_choice_text(dc::CdrBuffer& b,void* p){return dc::ValueCodec::read_string(b,static_cast<Choice*>(p)->text,262144);}
inline bool select_union_put(void* p,uint32_t& id,dc::BodyCodec& fn){
    const auto d=static_cast<Choice*>(p)->disc;
    if(d==0){id=5;fn=put_number;return true;}
    if(d==1){id=6;fn=put_choice_text;return true;}
    return false;
}
inline bool select_union_get(void* p,uint32_t& id,dc::BodyCodec& fn){
    const auto d=static_cast<Choice*>(p)->disc;
    if(d==0){id=5;fn=get_number;return true;}
    if(d==1){id=6;fn=get_choice_text;return true;}
    return false;
}
inline std::vector<uint8_t> ext_union_encode(dc::CdrVersion v,dc::Endianness e,dc::Extensibility ext,Choice s){
    dc::CdrBuffer b(v,e);
    check(ext==dc::Extensibility::MUTABLE?dc::AggregateCodec::write_mutable_union_sized(b,put_disc,4,select_union_put,&s):dc::AggregateCodec::write(b,ext,choice_put,&s),"extended union encode");
    return b.bytes();
}
inline void ext_union_decode(dc::CdrVersion v,dc::Endianness e,dc::Extensibility ext,const std::vector<uint8_t>& wire,const Choice& s){
    dc::CdrBuffer b(v,e);Choice out;
    check(b.borrow_input(wire.data(),wire.size()),"union borrow");
    const bool ok=ext==dc::Extensibility::MUTABLE?dc::AggregateCodec::read_mutable_union(b,get_disc,select_union_get,&out):dc::AggregateCodec::read(b,ext,choice_get,&out);
    check(ok&&b.remaining()==0&&out.disc==s.disc&&(s.disc==0?out.number==s.number:out.text==s.text),"extended union decode");
}
}
