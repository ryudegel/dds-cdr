// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/CdrSizeCalculator.h"
#include <algorithm>
#include <cstdlib>
#include <limits>
#include <vector>
using namespace dds::cdr;
using Float128=ValueCodec::Float128;
static void check(bool ok){if(!ok)std::abort();}
int main(){
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(size_t n:{size_t(0),size_t(1),size_t(3),size_t(8193)}){
        std::vector<Float128> source(n);
        for(size_t i=0;i<n;++i)
            for(size_t j=0;j<16;++j)source[i][j]=static_cast<uint8_t>((i*31+j*7+1)%251);
        const uint8_t prefix=0x99;
        std::vector<uint8_t> expected(1,prefix);
        if(n)expected.resize(v==CdrVersion::XCDR1?8u:4u,0);
        for(const auto& value:source){
            if(e==Endianness::BIG)expected.insert(expected.end(),value.begin(),value.end());
            else expected.insert(expected.end(),value.rbegin(),value.rend());
        }
        CdrBuffer b(v,e,expected.size());
        CdrSizeCalculator size(v);
        check(size.scalar(1)&&size.array(n,16)&&size.size()==expected.size());
        check(b.write_bytes(&prefix,1));
        const auto original=b.bytes();
        {CdrBuffer::WriteTransaction tx(b);
            check(tx.valid()&&ValueCodec::write_float128_array(b,source.data(),n)&&b.bytes()==expected);}
        check(b.bytes()==original&&b.position()==1);
        check(ValueCodec::write_float128_array(b,source.data(),n)&&b.bytes()==expected);
        if(n){
            CdrBuffer scalar(v,e,expected.size());
            check(scalar.write_bytes(&prefix,1));
            for(const auto& item:source)check(ValueCodec::write_float128(scalar,item));
            check(scalar.bytes()==expected);
        }
        for(bool borrowed:{false,true}){
            check(borrowed?b.borrow_input(expected.data(),expected.size()):b.load(expected.data(),expected.size()));
            check(b.seek(1));
            std::vector<Float128> out(n);
            check(ValueCodec::read_float128_array(b,out.data(),n)&&out==source&&b.remaining()==0);
            if(n){
                check(borrowed?b.borrow_input(expected.data(),expected.size()-1):b.load(expected.data(),expected.size()-1));
                check(b.seek(1));
                std::fill(out.begin(),out.end(),Float128{});
                const auto saved=out;
                check(!ValueCodec::read_float128_array(b,out.data(),n)&&out==saved&&b.position()==1);
            }
            check(b.reset_output());
        }
        // Whole-range checks: aliasing even when the source starts outside
        // the borrowed subrange. Actual Float128 objects have valid lifetimes.
        if(n>=3){
            const auto saved=source;
            check(b.borrow_input(source[1].data(),16));
            check(!ValueCodec::read_float128_array(b,source.data(),n)&&b.position()==0&&source==saved);
            check(!ValueCodec::write_float128_array(b,source.data(),n)&&source==saved);
            check(b.reset_output());
        }
        Float128 one{};
        check(!ValueCodec::write_float128_array(b,nullptr,1));
        check(!ValueCodec::write_float128_array(b,&one,std::numeric_limits<size_t>::max()));
        check(!ValueCodec::read_float128_array(b,nullptr,1));
        check(!ValueCodec::read_float128_array(b,&one,std::numeric_limits<size_t>::max()));
        check(b.position()==0);
        check(ValueCodec::write_float128_array(b,nullptr,0)&&ValueCodec::read_float128_array(b,nullptr,0));
    }
}
