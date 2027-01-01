// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrBuffer.h"
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace dds::cdr;
static void check(bool v){if(!v)std::abort();}
int main(){
    constexpr size_t max=2u*1024u*1024u;
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(version,endian,max);
        check(b.configure_decode_limits(3,8));
        check(!b.reserve_output(max+1));
        check(b.reserve_output(max));
        const auto capacity=b.bytes().capacity();
        const std::vector<uint8_t> large(1024u*1024u,0x5a);
        for(unsigned i=0;i<8;++i){
            check(b.write_bytes(large.data(),large.size()));
            check(b.bytes()==large&&b.bytes().capacity()==capacity);
            check(b.reset_output()&&b.bytes().empty()&&b.position()==0&&b.bytes().capacity()==capacity);
            check(b.load(large.data(),large.size())&&b.bytes()==large&&b.bytes().capacity()==capacity);
            check(!b.reserve_output(max)); // reader positioned before end
            check(b.set_payload_end(64));
            check(b.consume_elements(3)&&!b.consume_elements(1));
            check(b.reset_output()&&b.remaining()==0&&b.consume_elements(3));
            check(b.reset_output());
        }
        const uint8_t input[]={1,2,3,4,5,6};
        check(b.load(input,sizeof(input)));
        const auto original=b.bytes();
        check(!b.load(b.bytes().data()+2,5)&&b.bytes()==original&&b.position()==0);
        check(!b.load(b.bytes().data()+b.bytes().size(),1)&&b.bytes()==original);
        check(!b.load(nullptr,1)&&b.bytes()==original);
        {CdrBuffer::ReadTransaction tx(b);
         check(!b.reset_output()&&!b.release_storage()&&!b.reserve_output(max)&&!b.load(nullptr,0));
         check(tx.commit(true));}
        {CdrBuffer::ScopedReadLimit guard(b,4);check(guard.valid());
         check(!b.reset_output()&&!b.release_storage()&&!b.load(nullptr,0));}
        {CdrBuffer::ScopedOrigin guard(b);
         check(!b.reset_output()&&!b.release_storage()&&!b.load(nullptr,0));}
        check(b.load(b.bytes().data()+2,3)&&b.bytes()==std::vector<uint8_t>({3,4,5}));
        check(b.position()==0&&b.remaining()==3&&b.bytes().capacity()==capacity);
        check(b.load(b.bytes().data(),b.bytes().size())&&b.bytes()==std::vector<uint8_t>({3,4,5}));
        check(b.seek(3));
        {CdrBuffer::WriteTransaction tx(b);check(tx.valid());
         check(!b.reset_output()&&!b.release_storage()&&!b.reserve_output(max)&&!b.load(nullptr,0));
         check(b.write_bytes(input,sizeof(input)));}
        check(b.bytes()==std::vector<uint8_t>({3,4,5})&&b.position()==3);
        check(b.load(nullptr,0)&&b.bytes().capacity()==capacity);
        check(b.release_storage()&&b.bytes().empty()&&b.bytes().capacity()==0&&b.idle());
        check(b.write_bytes(input,sizeof(input)));
        std::cout<<"storage reuse OK version="<<int(version)<<" endian="<<int(endian)<<" retained_capacity="<<capacity<<'\n';
    }
}
