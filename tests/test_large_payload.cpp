// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/ValueCodec.h"
#include <cstdlib>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
int main(){
    // REV-12: 64 MiB is payload, not the default total wire byte cap.
    // Use an explicit cap including count/alignment. Nonuniform bytes catch
    // conversion errors; no product data or vendor dependency.
    constexpr size_t bytes=64u*1024u*1024u,width=4,count=bytes/width;
    std::vector<uint8_t> source(bytes);
    for(size_t i=0;i<bytes;++i)source[i]=static_cast<uint8_t>((i*17u+3u)%251u);
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(version,endian,bytes+4);
        check(b.reserve_output(bytes+4));
        check(ValueCodec::write_primitive_sequence(b,source.data(),count,width,count)&&b.position()==bytes+4);
        const auto& wire=b.bytes();
        // Borrow from a separate writer: no copy of the 64 MiB wire sample.
        CdrBuffer reader(version,endian,bytes+4);
        std::vector<uint8_t> out;out.reserve(bytes);
        check(reader.configure_decode_budgets(0,bytes,16)&&reader.borrow_input(wire.data(),wire.size()));
        check(ValueCodec::read_primitive_sequence(reader,out,width,count)&&reader.remaining()==0&&out==source);
        const auto* ptr=out.data();const auto capacity=out.capacity();
        out.clear();
        check(reader.borrow_input(wire.data(),wire.size())&&ValueCodec::read_primitive_sequence(reader,out,width,count)&&out==source&&out.data()==ptr&&out.capacity()==capacity);
        check(reader.borrow_input(wire.data(),wire.size()-1));
        check(!ValueCodec::read_primitive_sequence(reader,out,width,count)&&reader.position()==0&&out==source&&out.data()==ptr);
        check(reader.borrow_input(wire.data(),wire.size())&&reader.configure_decode_budgets(0,bytes-1,16));
        check(!ValueCodec::read_primitive_sequence(reader,out,width,count)&&reader.position()==0&&out==source&&out.data()==ptr);
        check(reader.reset_output());
        CdrBuffer tight(version,endian,bytes);
        check(!ValueCodec::write_primitive_sequence(tight,source.data(),count,width,count)&&tight.bytes().empty()&&tight.position()==0);
    }
}
