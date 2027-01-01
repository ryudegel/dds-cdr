// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrBuffer.h"
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/CollectionCodec.h"
#include "dds/cdr/Encapsulation.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace dds::cdr;
static void check(bool v){if(!v)std::abort();}
static bool write_body(CdrBuffer& b,void*){
    return ValueCodec::write_string(b,"borrowed",16)&&b.write_scalar(&"x"[0],1);
}
static bool read_body(CdrBuffer& b,void*){
    std::string s;uint8_t x=0;
    return ValueCodec::read_string(b,s,16)&&s=="borrowed"&&b.read_scalar(&x,1)&&x=='x';
}
static bool read_member(CdrBuffer& b,void*){
    uint32_t x=0;return b.read_scalar(&x,4)&&x==7;
}
static MemberResult on_member(CdrBuffer& b,uint32_t id,void* p){
    return id==5?(read_member(b,p)?MemberResult::HANDLED:MemberResult::ERROR):MemberResult::UNKNOWN;
}
static bool write_member(CdrBuffer& b,void*){
    uint32_t x=7;return b.write_scalar(&x,4);
}
static bool write_members(CdrBuffer& b,void*){
    return AggregateCodec::write_mutable_member(b,5,false,4,write_member,nullptr)&&
        (b.version()==CdrVersion::XCDR2||Xcdr1Codec::write_sentinel(b));
}
int main(){
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(version,endian,16u*1024u*1024u);
        const uint8_t zero=0;
        check(b.reserve_output(1024));
        check(b.borrow_input(nullptr,0)&&b.is_borrowed()&&b.input_size()==0);
        check(!b.write_bytes(nullptr,0)&&!b.write_array(nullptr,0,1)&&!b.write_scalar(&zero,1));
        check(!b.reserve_output(0)&&!b.patch_u32(0,0)&&!finish_rtps_encapsulation(b));
        {CdrBuffer::WriteTransaction tx(b);check(!tx.valid()&&!tx.commit(true));}
        check(b.reset_output()&&!b.is_borrowed()&&b.bytes().capacity()>=1024);
        check(b.write_bytes(&zero,1));
        check(!b.borrow_input(b.bytes().data(),1)&&!b.is_borrowed()&&b.bytes().size()==1);
        check(b.reset_output());
        // Use unaligned external storage, with both cursor/endian modes.
        CdrBuffer w(version,endian);
        check(write_encapsulation(w,Encoding::PLAIN,WireContext::RTPS));
        check(AggregateCodec::write(w,Extensibility::FINAL,write_body,nullptr));
        check(finish_rtps_encapsulation(w));
        const auto wire=w.bytes();
        std::vector<uint8_t> external(1,0xff);external.insert(external.end(),wire.begin(),wire.end());
        const auto snapshot=external;
        check(b.borrow_input(external.data()+1,wire.size()));
        check(b.input_data()==external.data()+1&&b.input_size()==wire.size()&&b.bytes().empty());
        check(!b.borrow_input(nullptr,1)&&b.input_data()==external.data()+1);
        check(!b.borrow_input(external.data()+1,16u*1024u*1024u+1));
        check(!b.read_bytes(external.data()+1,1)&&b.position()==0);
        check(!b.read_bytes(external.data(),2)&&b.position()==0);
        {CdrBuffer::ReadTransaction tx(b);
         uint8_t x=0;check(b.read_bytes(&x,1));
         check(!b.borrow_input(nullptr,0)&&!b.load(nullptr,0)&&!b.reset_output()&&!b.release_storage());
        }
        check(b.position()==0);
        Encapsulation h;check(read_encapsulation(b,WireContext::RTPS,h));
        check(AggregateCodec::read(b,Extensibility::FINAL,read_body,nullptr)&&b.remaining()==0);
        check(!b.write_bytes(&zero,1)&&!b.patch_u32(0,0)&&external==snapshot);
        check(b.load(external.data()+1,wire.size())&&!b.is_borrowed()&&b.bytes()==wire);
        if(version==CdrVersion::XCDR1){
            Endianness out=endian;
            check(b.borrow_input(wire.data(),wire.size())&&Xcdr1Codec::read_plain_header(b,out)&&out==endian);
        }
        // Mutable member headers and limits share the same checked read path.
        check(w.reset_output()&&AggregateCodec::write(w,Extensibility::MUTABLE,write_members,nullptr));
        const auto mutable_wire=w.bytes();
        check(b.borrow_input(mutable_wire.data(),mutable_wire.size()));
        const uint32_t required=5;
        check(AggregateCodec::read_mutable(b,on_member,nullptr,&required,1)&&b.remaining()==0);
        for(size_t n=0;n<mutable_wire.size();++n){
            check(b.borrow_input(mutable_wire.data(),n));
            check(!AggregateCodec::read_mutable(b,on_member,nullptr,&required,1)&&b.position()==0);
        }
        // Real large raw input, not a fabricated IDL fixture. Only bind is zero-copy.
        std::vector<uint8_t> large(8u*1024u*1024u);
        for(size_t i=0;i<large.size();++i)large[i]=static_cast<uint8_t>(i);
        std::vector<uint8_t> dest(large.size());
        check(b.borrow_input(large.data(),large.size())&&b.input_data()==large.data());
        {CdrBuffer::ScopedReadLimit guard(b,65536);check(guard.valid());
         check(!b.read_bytes(dest.data(),65537)&&b.position()==0);
         check(!b.reset_output()&&!b.borrow_input(nullptr,0));}
        check(!b.read_array(large.data()+1,1,1)&&b.position()==0);
        check(b.read_array(dest.data(),dest.size(),1)&&dest==large&&b.remaining()==0);
        check(b.release_storage()&&!b.is_borrowed()&&b.bytes().capacity()==0);
        check(b.write_bytes(&zero,1));
        std::cout<<"borrowed input OK version="<<int(version)<<" endian="<<int(endian)<<'\n';
    }
}
