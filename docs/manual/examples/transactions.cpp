// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrBuffer.h"
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
struct Sample {uint8_t tag=0;uint64_t value=0;};
int main(){
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(version,endian);
        const Sample src{7,0x0102030405060708ULL};
        {CdrBuffer::WriteTransaction tx(b);
         check(tx.valid()&&b.write_scalar(&src.tag,1)&&b.write_scalar(&src.value,8)&&tx.commit(true));}
        const auto raw=b.bytes();
        check(raw.size()==(version==CdrVersion::XCDR1?16u:12u));
        {CdrBuffer::WriteTransaction tx(b);check(tx.valid()&&b.write_scalar(&src.tag,1));}
        check(b.bytes()==raw&&b.position()==raw.size());
        check(b.set_string_validation(StringValidation::Strict));
        auto decode=[](CdrBuffer& x,Sample& staging){return x.read_scalar(&staging.tag,1)&&x.read_scalar(&staging.value,8);};
        Sample dst{99,42},staging{};
        check(b.borrow_input(raw.data(),raw.size()-1));
        check(!b.decode_atomic_with_staging(dst,staging,decode)&&dst.tag==99&&dst.value==42&&b.position()==0);
        check(b.borrow_input(raw.data(),raw.size()));
        check(b.decode_atomic_with_staging(dst,staging,decode)&&dst.tag==src.tag&&dst.value==src.value&&b.remaining()==0);
        check(staging.tag==99&&staging.value==42);
        check(b.reset_output());
    }
    std::cout<<"transactions PASS (4 configurations)\n";
}
