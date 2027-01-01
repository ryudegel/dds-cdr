// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrBuffer.h"
#include "dds/cdr/ValueCodec.h"
#include <iostream>
#include <string>
#include <algorithm>
#include <array>
#include <cstdlib>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
int main(){
    const uint16_t one=1;
    const bool host_le=*reinterpret_cast<const uint8_t*>(&one)==1;
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG})
    for(size_t width:{size_t(1),size_t(2),size_t(4),size_t(8),size_t(16)}){
        const size_t alignment=std::min(width,version==CdrVersion::XCDR1?size_t(8):size_t(4));
        const bool reverse=host_le!=(endian==Endianness::LITTLE);
        const size_t count=131088/width; // >64 KiB, also exercises a final partial swap chunk
        std::vector<uint8_t> src(count*width+1); // intentionally unaligned caller buffers
        for(size_t i=0;i<src.size();++i)src[i]=static_cast<uint8_t>((i*17+3)%251);
        for(size_t prefix:{size_t(0),size_t(1),alignment}){
            const std::vector<uint8_t> initial(prefix,0xa5);
            const size_t pad=(alignment-prefix%alignment)%alignment;
            std::vector<uint8_t> expected=initial;
            expected.insert(expected.end(),pad,0);
            for(size_t i=0;i<count;++i)
                for(size_t j=0;j<width;++j)
                    expected.push_back(src[1+i*width+(reverse?width-1-j:j)]);
            CdrBuffer b(version,endian,expected.size());
            for(bool reserve:{false,true}){
                check(b.release_storage());
                if(reserve)check(b.reserve_output(expected.size()));
                check(b.write_bytes(initial.data(),initial.size()));
                const auto original=b.bytes();
                {CdrBuffer::WriteTransaction tx(b);
                 check(tx.valid()&&b.write_array(src.data()+1,count,width)&&b.bytes()==expected);}
                check(b.bytes()==original&&b.position()==prefix);
                check(b.write_array(src.data()+1,count,width)&&b.bytes()==expected);
                check(!b.write_array(src.data()+1,1,width)&&b.bytes()==expected);
                check(!b.write_array(b.bytes().data(),1,width)&&b.bytes()==expected);
                check(b.borrow_input(expected.data(),expected.size())&&b.seek(prefix));
                std::vector<uint8_t> decoded(src.size());
                check(b.read_array(decoded.data()+1,count,width)&&std::equal(decoded.begin()+1,decoded.end(),src.begin()+1)&&b.remaining()==0);
                check(b.reset_output());
                check(b.borrow_input(expected.data(),expected.size()-1)&&b.seek(prefix));
                const auto before=decoded;
                check(!b.read_array(decoded.data()+1,count,width)&&decoded==before&&b.position()==prefix);
                check(b.reset_output());
            }
            CdrBuffer too_small(version,endian,expected.size()-1);
            check(too_small.write_bytes(initial.data(),initial.size()));
            check(!too_small.write_array(src.data()+1,count,width)&&too_small.bytes()==initial&&too_small.position()==prefix);
        }
    }
    // Boundaries around both swapped-write strategy thresholds.
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(size_t w:{size_t(2),size_t(4),size_t(8),size_t(16)})
    for(size_t threshold:{size_t(512),size_t(16384)})
    for(size_t n:{threshold/w-1,threshold/w,threshold/w+1}){
        const auto e=host_le?Endianness::BIG:Endianness::LITTLE;
        std::vector<uint8_t> source(n*w+1);
        for(size_t i=0;i<source.size();++i)source[i]=static_cast<uint8_t>(i%251);
        const size_t a=std::min(w,v==CdrVersion::XCDR1?size_t(8):size_t(4));
        std::vector<uint8_t> expected(a,0);expected[0]=0x91;
        for(size_t i=0;i<n;++i)
            for(size_t j=w;j>0;--j)expected.push_back(source[1+i*w+j-1]);
        for(bool reserved:{false,true}){
            CdrBuffer b(v,e,expected.size());
            if(reserved)check(b.reserve_output(expected.size()));
            const uint8_t prefix=0x91;check(b.write_bytes(&prefix,1));
            {CdrBuffer::WriteTransaction tx(b);
                check(tx.valid()&&b.write_array(source.data()+1,n,w)&&b.bytes()==expected);}
            check(b.position()==1&&b.bytes()==std::vector<uint8_t>{0x91});
            check(b.write_array(source.data()+1,n,w)&&b.bytes()==expected);
        }
    }
    // Three unaligned uint32 units exercise both the paired swap and odd tail.
    const std::array<uint8_t,13> odd{{0,1,2,3,4,5,6,7,8,9,10,11,12}};
    CdrBuffer swapped(CdrVersion::XCDR2,host_le?Endianness::BIG:Endianness::LITTLE);
    check(swapped.write_array(odd.data()+1,3,4));
    const std::vector<uint8_t> wire{4,3,2,1,8,7,6,5,12,11,10,9};
    check(swapped.bytes()==wire&&swapped.borrow_input(wire.data(),wire.size()));
    std::array<uint8_t,13> result{};
    check(swapped.read_array(result.data()+1,3,4)&&result==odd);
    // R26-03: width-2 tails and unaligned input/output addresses. Expected
    // wire bytes are constructed independently of the implementation.
    size_t array_cases=0,wide_cases=0;
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
        const bool reverse=host_le!=(endian==Endianness::LITTLE);
        for(size_t n=1;n<=33;++n)for(size_t offset=0;offset<8;++offset){
            std::vector<uint8_t> src(offset+2*n),wire;
            for(size_t i=0;i<src.size();++i)src[i]=static_cast<uint8_t>((i*17+9)%251);
            for(size_t i=0;i<n;++i){wire.push_back(src[offset+2*i+reverse]);wire.push_back(src[offset+2*i+!reverse]);}
            CdrBuffer x(version,endian);
            check(x.write_array(src.data()+offset,n,2)&&x.bytes()==wire);
            std::vector<uint8_t> input(offset,0xb6);input.insert(input.end(),wire.begin(),wire.end());
            std::vector<uint8_t> output(offset+2*n,0x5a);
            check(x.borrow_input(input.data()+offset,wire.size()));
            check(x.read_array(output.data()+offset,n,2)&&x.remaining()==0);
            check(std::equal(output.begin()+offset,output.end(),src.begin()+offset));
            check(std::all_of(output.begin(),output.begin()+offset,[](uint8_t b){return b==0x5a;}));
            ++array_cases;
        }
        for(auto policy:{StringValidation::Basic,StringValidation::Strict})
        for(size_t n:{size_t(1),size_t(3),size_t(4),size_t(5),size_t(2047),size_t(2048),size_t(2049),size_t(8191),size_t(8192),size_t(8193),size_t(65539)}){
            std::u16string in(n,u'A');for(size_t i=0;i<n;i+=2)in[i]=u'\ud55c';
            if(n>=3){in[n-3]=0xd83d;in[n-2]=0xde00;}
            std::vector<uint8_t> wire;
            auto word=[&](uint32_t value,size_t w){for(size_t i=0;i<w;++i)wire.push_back(static_cast<uint8_t>(value>>(8*(endian==Endianness::LITTLE?i:w-1-i))));};
            word(static_cast<uint32_t>(2*n),4);for(auto c:in)word(c,2);
            std::vector<uint8_t> unaligned(1,0xb6);unaligned.insert(unaligned.end(),wire.begin(),wire.end());
            // First sample has an invalid leading BOM, followed by an aligned
            // valid sample. Decode the latter without rebinding to prove the
            // byte budget charged by the failed validation was restored.
            auto malformed=wire;
            malformed[4]=endian==Endianness::LITTLE?0xff:0xfe;
            malformed[5]=endian==Endianness::LITTLE?0xfe:0xff;
            while(malformed.size()%4)malformed.push_back(0);
            const auto next=malformed.size();
            malformed.insert(malformed.end(),wire.begin(),wire.end());
            CdrBuffer x(version,endian);check(x.set_string_validation(policy));
            for(int mode=0;mode<4;++mode){
                std::u16string out;
                if(mode==1)out.reserve(n);
                if(mode==2){out.assign(n,u'Z');out.clear();}
                if(mode==3)out.assign(n+1,u'Z');
                const auto before=out;const auto* ptr=out.data();const auto cap=out.capacity();
                check(x.borrow_input(unaligned.data()+1,wire.size()-1)&&x.configure_decode_budgets(0,2*n,128));
                check(!ValueCodec::read_wstring(x,out,n)&&out==before&&out.data()==ptr&&out.capacity()==cap&&x.position()==0);
                check(x.borrow_input(malformed.data(),malformed.size()));
                check(!ValueCodec::read_wstring(x,out,n)&&out==before&&x.position()==0);
                check(x.seek(next)&&ValueCodec::read_wstring(x,out,n)&&out==in&&x.remaining()==0);
                if(cap>=n)check(out.data()==ptr&&out.capacity()==cap);
                check(x.seek(next)&&!ValueCodec::read_wstring(x,out,n)&&out==in&&x.position()==next);
                check(x.borrow_input(unaligned.data()+1,wire.size()));
                check(ValueCodec::read_wstring(x,out,n)&&out==in&&x.remaining()==0);
                ++wide_cases;
            }
        }
    }
    std::cout<<"R26-03 width-2 cases="<<array_cases<<" wide publication cases="<<wide_cases<<" PASS\n";
    // Native-order aligned array self-alias must be rejected even if growth
    // would invalidate the source. Use a limit larger than the original sample.
    CdrBuffer b(CdrVersion::XCDR1,host_le?Endianness::LITTLE:Endianness::BIG);
    const std::array<uint8_t,4> value{1,2,3,4};
    check(b.write_array(value.data(),4,1));
    const auto original=b.bytes();
    check(!b.write_array(b.bytes().data(),4,1)&&b.bytes()==original);
}
