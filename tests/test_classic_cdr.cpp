// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrBuffer.h"
#include "dds/cdr/CdrSizeCalculator.h"
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/Encapsulation.h"
#include "dds/cdr/AggregateCodec.h"
#include <algorithm>
#include <cstdlib>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}

// Fixed hand-written PLAIN_CDR vectors, independent of the writer and size
// calculator. Origin is after the 4-byte header. No trailing RTPS pad.
int main(){
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        const bool le=e==Endianness::LITTLE;
        std::vector<uint8_t> golden={0,static_cast<uint8_t>(le?1:0),0,0,
            0x7f,0,0,0,0,0,0,0};
        const std::vector<uint8_t> number=le?std::vector<uint8_t>{8,7,6,5,4,3,2,1}:std::vector<uint8_t>{1,2,3,4,5,6,7,8};
        golden.insert(golden.end(),number.begin(),number.end());
        const std::vector<uint8_t> rest=le?
            std::vector<uint8_t>{3,0,0,0,'a','b',0,0,2,0,0,0,0x34,0x12,0x78,0x56,1}:
            std::vector<uint8_t>{0,0,0,3,'a','b',0,0,0,0,0,2,0x12,0x34,0x56,0x78,1};
        golden.insert(golden.end(),rest.begin(),rest.end());
        const uint8_t tag=0x7f;const uint64_t word=0x0102030405060708ULL;
        const uint16_t values[]={0x1234,0x5678};
        CdrBuffer b(CdrVersion::XCDR1,e);
        CdrSizeCalculator size(CdrVersion::XCDR1);
        check(size.encapsulation()&&size.scalar(1)&&size.scalar(8)&&size.string(2)&&size.sequence(2,2)&&size.scalar(1));
        check(size.size()==golden.size()&&golden.size()==37);
        check(b.reserve_output(size.size())&&write_encapsulation(b,Encoding::PLAIN,WireContext::XTYPES));
        check(b.write_scalar(&tag,1)&&b.write_scalar(&word,8)&&ValueCodec::write_string(b,"ab",2)&&
              ValueCodec::write_primitive_sequence(b,values,2,2,2)&&ValueCodec::write_bool(b,true));
        check(b.bytes()==golden);
        // Header-free mode has the identical payload and alignment origin.
        CdrBuffer raw(CdrVersion::XCDR1,e);
        check(raw.write_scalar(&tag,1)&&raw.write_scalar(&word,8)&&ValueCodec::write_string(raw,"ab",2)&&
              ValueCodec::write_primitive_sequence(raw,values,2,2,2)&&ValueCodec::write_bool(raw,true));
        check(raw.bytes()==std::vector<uint8_t>(golden.begin()+4,golden.end()));
        auto decode=[&](CdrBuffer& in){
            uint8_t t=0;uint64_t w=0;std::string str;std::vector<uint8_t> seq;bool flag=false;
            return in.read_scalar(&t,1)&&t==tag&&in.read_scalar(&w,8)&&w==word&&
                ValueCodec::read_string(in,str,2)&&str=="ab"&&ValueCodec::read_primitive_sequence(in,seq,2,2)&&
                seq.size()==4&&std::equal(seq.begin(),seq.end(),reinterpret_cast<const uint8_t*>(values))&&
                ValueCodec::read_bool(in,flag)&&flag&&in.remaining()==0;
        };
        for(auto context:{WireContext::XTYPES,WireContext::RTPS}){
            check(b.borrow_input(golden.data(),golden.size()));
            Encapsulation enc;
            check(read_encapsulation(b,context,enc)&&enc.version==CdrVersion::XCDR1&&enc.encoding==Encoding::PLAIN&&enc.padding==0&&decode(b));
        }
        for(size_t n=0;n<golden.size();++n){
            check(b.borrow_input(golden.data(),n));
            Encapsulation enc;
            if(read_encapsulation(b,WireContext::XTYPES,enc))check(!decode(b));
        }
        check(b.borrow_input(golden.data()+4,golden.size()-4)&&decode(b));
        check(b.reset_output());
        // Legacy DSS-style octet sequence exceeding 64 KiB; exact independent prefix.
        std::vector<uint8_t> payload(131073);
        for(size_t i=0;i<payload.size();++i)payload[i]=static_cast<uint8_t>(i);
        check(write_encapsulation(b,Encoding::PLAIN,WireContext::XTYPES)&&
            ValueCodec::write_primitive_sequence(b,payload.data(),payload.size(),1,payload.size()));
        std::vector<uint8_t> large=le?std::vector<uint8_t>{0,1,0,0,1,0,2,0}:std::vector<uint8_t>{0,0,0,0,0,2,0,1};
        large.insert(large.end(),payload.begin(),payload.end());
        check(b.bytes()==large&&b.borrow_input(large.data(),large.size()));
        Encapsulation enc;std::vector<uint8_t> decoded;
        check(read_encapsulation(b,WireContext::XTYPES,enc)&&ValueCodec::read_primitive_sequence(b,decoded,1,payload.size())&&decoded==payload&&b.remaining()==0);
        check(b.reset_output());
    }
}
