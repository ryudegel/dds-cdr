// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Encapsulation.h"
#include "dds/cdr/ValueCodec.h"
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
namespace interop {
namespace dc=dds::cdr;
inline void check(bool ok,const char* message){if(!ok){std::cerr<<message<<std::endl;std::abort();}}
struct Sample{uint32_t tag=0x12345678u;uint64_t stamp=0x0123456789abcdefULL;std::string text;};
inline Sample sample(size_t n){Sample s;s.text.resize(n);for(size_t i=0;i<n;++i)s.text[i]=static_cast<char>('A'+i%26);return s;}
inline bool put(dc::CdrBuffer& b,void* p){auto& s=*static_cast<Sample*>(p);return b.write_scalar(&s.tag,4)&&b.write_scalar(&s.stamp,8)&&dc::ValueCodec::write_string(b,s.text,262144);}
inline bool get(dc::CdrBuffer& b,void* p){auto& s=*static_cast<Sample*>(p);return b.read_scalar(&s.tag,4)&&b.read_scalar(&s.stamp,8)&&dc::ValueCodec::read_string(b,s.text,262144);}
inline bool equal(const Sample& a,const Sample& b){return a.tag==b.tag&&a.stamp==b.stamp&&a.text==b.text;}
inline dc::Encoding encoding(dc::CdrVersion v,dc::Extensibility e){return v==dc::CdrVersion::XCDR2&&e==dc::Extensibility::APPENDABLE?dc::Encoding::DELIMITED:dc::Encoding::PLAIN;}
inline std::vector<uint8_t> encode(dc::CdrVersion v,dc::Endianness e,dc::Extensibility ext,Sample s,bool header){
    dc::CdrBuffer b(v,e);
    check(!header||dc::write_encapsulation(b,encoding(v,ext),dc::WireContext::RTPS),"our encapsulation");
    check(dc::AggregateCodec::write(b,ext,put,&s),"our encode");
    return b.bytes();
}
inline void decode(dc::CdrVersion v,dc::Endianness e,dc::Extensibility ext,const std::vector<uint8_t>& wire,const Sample& expected,bool header){
    dc::CdrBuffer b(v,e);check(b.borrow_input(wire.data(),wire.size()),"our bind");
    if(header){dc::Encapsulation h;check(dc::read_encapsulation(b,dc::WireContext::RTPS,h,dc::RtpsOptionsPolicy::IGNORE_UNASSIGNED)&&h.version==v&&h.endian==e&&h.encoding==encoding(v,ext),"our read header");}
    Sample actual;check(dc::AggregateCodec::read(b,ext,get,&actual)&&equal(actual,expected)&&b.remaining()==0,"our decode exact");
}
}
