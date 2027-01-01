// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrSizeCalculator.h"
#include "dds/cdr/Encapsulation.h"
#include <cstdlib>
#include <iostream>
using namespace dds::cdr;
static void check(bool b){if(!b)std::abort();}
static void finalize(CdrVersion v,Endianness e){
    for(size_t n=0;n<9;++n)for(size_t spare=0;spare<5;++spare){
        const size_t limit=4+n+spare;
        CdrBuffer b(v,e,limit);CdrSizeCalculator s(v,limit);
        const uint8_t bytes[9]={};
        check(!s.finish_rtps_encapsulation()&&!finish_rtps_encapsulation(b));
        check(s.encapsulation()&&write_encapsulation(b,Encoding::PLAIN,WireContext::RTPS));
        check(s.bytes(n)&&b.write_bytes(bytes,n));
        const size_t pad=(4-n%4)%4;
        for(unsigned repeat=0;repeat<3;++repeat){
            const auto old=b.bytes();const size_t old_size=s.size();
            const bool expected=pad<=spare&&(!repeat||!pad);
            check(s.finish_rtps_encapsulation()==expected&&finish_rtps_encapsulation(b)==expected);
            check(s.size()==b.bytes().size()&&b.position()==s.size());
            if(!expected)check(b.bytes()==old&&s.size()==old_size);
        }
    }
    // Zero-pad finalization is repeatable, including a subsequent append.
    CdrBuffer b(v,e);CdrSizeCalculator s(v);uint8_t x=7;
    check(s.encapsulation()&&write_encapsulation(b,Encoding::PLAIN,WireContext::RTPS));
    check(s.finish_rtps_encapsulation()&&finish_rtps_encapsulation(b));
    check(s.bytes(1)&&b.write_bytes(&x,1));
    check(s.finish_rtps_encapsulation()&&finish_rtps_encapsulation(b)&&s.size()==8&&b.position()==8);
    check(!s.finish_rtps_encapsulation()&&!finish_rtps_encapsulation(b));
}
static void origin(CdrVersion v,Endianness e){
    CdrBuffer b(v,e);uint8_t x=1;uint32_t y=0x10203040;
    check(b.write_bytes(&x,1));
    {CdrBuffer::WriteTransaction t(b);check(t.valid()&&!b.try_reset_origin());b.reset_origin();check(t.commit(true));}
    check(b.write_scalar(&y,4)&&b.position()==8); // rejected resets cannot change alignment
    check(b.reset_output()&&b.write_bytes(&x,1)&&b.try_reset_origin());
    check(b.write_scalar(&y,4)&&b.position()==5);
    const auto wire=b.bytes();check(b.borrow_input(wire.data(),wire.size())&&b.seek(1));
    {CdrBuffer::ReadTransaction t(b);check(!b.try_reset_origin()&&t.commit(true));}
    {CdrBuffer::ScopedReadLimit l(b,5);check(l.valid()&&!b.try_reset_origin());}
    {CdrBuffer::ScopedOrigin o(b);check(!b.try_reset_origin());}
    check(b.idle()&&b.try_reset_origin());uint32_t out=0;
    check(b.read_scalar(&out,4)&&out==y&&b.remaining()==0);
}
int main(){for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto e:{Endianness::LITTLE,Endianness::BIG}){finalize(v,e);origin(v,e);}std::cout<<"finalizer and origin PASS\n";}
