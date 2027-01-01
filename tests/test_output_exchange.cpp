// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrBuffer.h"
#include "dds/cdr/ValueCodec.h"
#include <cstdlib>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
int main(){
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
        const std::vector<uint8_t> source(131073,0x5a);
        CdrBuffer b(version,endian,1024u*1024u);
        std::vector<uint8_t> out{1,2,3};
        out.reserve(source.size());
        const auto cap=out.capacity();
        const auto* ptr=out.data();
        for(int i=0;i<5;++i){
            check(b.exchange_output(out)&&out.empty()&&b.bytes().capacity()==cap);
            check(b.write_bytes(source.data(),source.size())&&b.bytes().data()==ptr);
            {CdrBuffer::WriteTransaction tx(b);check(tx.valid());check(!b.exchange_output(out));}
            check(b.exchange_output(out)&&out==source&&out.data()==ptr&&b.bytes().empty()&&b.position()==0&&b.idle());
        }
        check(b.borrow_input(out.data(),out.size()));
        const auto original=out;
        check(!b.exchange_output(out)&&out==original&&b.input_data()==out.data());
        check(b.reset_output());
        check(b.load(source.data(),source.size()));
        check(!b.exchange_output(out)&&out==original);
        check(b.seek(source.size()));
        {CdrBuffer::ReadTransaction tx(b);check(!b.exchange_output(out));}
        {CdrBuffer::ScopedOrigin guard(b);check(!b.exchange_output(out));}
        {CdrBuffer::ScopedReadLimit guard(b,source.size());check(guard.valid()&&!b.exchange_output(out));}
        check(b.set_payload_end(source.size())&&!b.exchange_output(out));
        check(b.reset_output());
        check(b.exchange_output(out)&&out.empty());
        check(b.configure_decode_limits(1,4)&&b.consume_elements(1)&&!b.consume_elements(1));
        check(b.exchange_output(out)&&b.consume_elements(1));
        check(b.write_bytes(source.data(),source.size()));
        check(!b.exchange_output(const_cast<std::vector<uint8_t>&>(b.bytes())));
        check(b.exchange_output(out)&&out==source);
    }
}
