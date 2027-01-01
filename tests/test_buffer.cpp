// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrBuffer.h"
#include <cstdlib>
#include "dds/cdr/CdrSizeCalculator.h"
#include <algorithm>
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Encapsulation.h"
using namespace dds::cdr;
static void check(bool b){if(!b) std::abort();}
int main(){
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(v,e);
        uint32_t x=0x01020304; uint64_t y=0x0102030405060708ULL;
        check(b.write_scalar(&x,4)); check(b.write_scalar(&y,8));
        // Build the exact expected wire length up front. GCC 15 diagnosed
        // the prior four-byte vector fill-insert in an optimized STL path.
        const size_t offset=v==CdrVersion::XCDR1?8u:4u;
        std::vector<uint8_t> golden(offset+8,0);
        for(unsigned i=0;i<4;++i)golden[i]=static_cast<uint8_t>(e==Endianness::LITTLE?4-i:i+1);
        for(unsigned i=0;i<8;++i)golden[offset+i]=static_cast<uint8_t>(e==Endianness::LITTLE?8-i:i+1);
        check(b.bytes()==golden); check(b.load(golden.data(),golden.size()));
        uint32_t a=0; uint64_t z=0;
        check(b.read_scalar(&a,4)&&a==x); check(b.read_scalar(&z,8)&&z==y);
        check(!b.read_scalar(&z,8)); check(b.position()==golden.size());
    }
    CdrBuffer small(CdrVersion::XCDR2,Endianness::LITTLE,3);
    uint32_t x=1; check(!small.write_scalar(&x,4)); check(small.bytes().empty());
    CdrBuffer b(CdrVersion::XCDR2,Endianness::LITTLE);
    size_t marker=0,end=0;
    check(Xcdr2Codec::begin_delimited(b,marker));
    check(Xcdr2Codec::write_member_header(b,3,true,6));
    uint32_t count=2, a=10, z=20;
    check(b.write_scalar(&count,4)&&b.write_scalar(&a,4)&&b.write_scalar(&z,4));
    check(Xcdr2Codec::end_delimited(b,marker));
    const std::vector<uint8_t> golden={16,0,0,0,3,0,0,0xe0,2,0,0,0,10,0,0,0,20,0,0,0};
    check(b.bytes()==golden);
    check(b.load(golden.data(),golden.size()));
    check(Xcdr2Codec::read_delimited(b,end)&&end==20);
    {
        CdrBuffer::ScopedReadLimit scope(b,end);
        check(scope.valid());
        MemberHeader h;
        check(Xcdr2Codec::read_member_header(b,h)&&h.id==3&&h.must_understand&&h.end==20&&b.position()==8);
        CdrBuffer::ScopedReadLimit inner(b,12);
        check(inner.valid()); check(b.read_scalar(&count,4)&&count==2);
        check(!b.read_scalar(&a,4));
    }
    check(b.remaining()==8);
    check(b.load(golden.data(),golden.size()-1));
    check(!Xcdr2Codec::read_delimited(b,end));
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        const bool le=e==Endianness::LITTLE;
        for(uint8_t lc=0;lc<8;++lc){
            CdrBuffer m(CdrVersion::XCDR2,e);
            const uint32_t length=3;
            check(Xcdr2Codec::write_member_header(m,0x123,true,lc,length));
            std::vector<uint8_t> expected={0x23,1,0,static_cast<uint8_t>(0x80u|(lc<<4))};
            if(!le) std::reverse(expected.begin(),expected.end());
            if(lc>=4){
                const uint32_t next=lc==4?length:2;
                if(lc!=4) check(m.write_scalar(&next,4));
                if(le) expected.insert(expected.end(),{static_cast<uint8_t>(next),0,0,0});
                else expected.insert(expected.end(),{0,0,0,static_cast<uint8_t>(next)});
            }
            const size_t payload=lc<4?(size_t(1)<<lc):lc==4?3u:lc==5?2u:lc==6?8u:16u;
            std::vector<uint8_t> data(payload,0x5a);
            check(m.write_bytes(data.data(),data.size()));
            expected.insert(expected.end(),data.begin(),data.end());
            check(m.bytes()==expected);
            check(m.load(expected.data(),expected.size()));
            MemberHeader h;
            check(Xcdr2Codec::read_member_header(m,h)&&h.id==0x123&&h.must_understand&&h.length_code==lc&&h.end==expected.size());
            check(m.position()==(lc==4?8u:4u));
            check(m.load(expected.data(),expected.size()-1));
            check(!Xcdr2Codec::read_member_header(m,h));
        }
        for(auto c:{WireContext::RTPS,WireContext::XTYPES})
        for(auto enc:{Encoding::PLAIN,Encoding::DELIMITED,Encoding::PARAMETER_LIST}){
            CdrBuffer m(CdrVersion::XCDR2,e);
            check(write_encapsulation(m,enc,c));
            const unsigned base_id=c==WireContext::RTPS
                ? (enc==Encoding::PLAIN?0x06u:enc==Encoding::DELIMITED?0x08u:0x0au)
                : (enc==Encoding::PLAIN?0x10u:enc==Encoding::PARAMETER_LIST?0x12u:0x14u);
            const unsigned id=base_id+(le?1u:0u);
            const std::vector<uint8_t> expected={0,static_cast<uint8_t>(id),0,0};
            check(m.bytes()==expected); check(m.load(expected.data(),expected.size()));
            Encapsulation h;
            check(read_encapsulation(m,c,h)&&h.encoding==enc&&h.endian==e);
        }
        CdrBuffer p(CdrVersion::XCDR1,e);
        check(Xcdr1Codec::write_parameter_header(p,7,true,3));
        const uint8_t payload[3]={1,2,3};
        check(p.write_bytes(payload,3));
        check(Xcdr1Codec::write_sentinel(p));
        const std::vector<uint8_t> expected=le?std::vector<uint8_t>{7,0x40,3,0,1,2,3,0,2,0x7f,0,0}:std::vector<uint8_t>{0x40,7,0,3,1,2,3,0,0x7f,2,0,0};
        check(p.bytes()==expected); check(p.load(expected.data(),expected.size()));
        ParameterHeader h;
        check(Xcdr1Codec::read_parameter_header(p,h)&&h.id==7&&h.must_understand&&h.end==7);
        check(p.seek(h.end)); check(Xcdr1Codec::read_parameter_header(p,h)&&h.sentinel);
        CdrBuffer ext(CdrVersion::XCDR1,e);
        check(Xcdr1Codec::write_parameter_header(ext,0x12345,true,3));
        check(ext.write_bytes(payload,3));
        const std::vector<uint8_t> eg=le?std::vector<uint8_t>{1,0x7f,8,0,0x45,0x23,1,0x40,3,0,0,0,1,2,3}:std::vector<uint8_t>{0x7f,1,0,8,0x40,1,0x23,0x45,0,0,0,3,1,2,3};
        check(ext.bytes()==eg); check(ext.load(eg.data(),eg.size()));
        check(Xcdr1Codec::read_parameter_header(ext,h)&&h.id==0x12345&&h.must_understand&&h.end==15);
        check(ext.load(eg.data(),eg.size()-1)); check(!Xcdr1Codec::read_parameter_header(ext,h));
    }
    // Scalar sizing and writes must agree at every possible alignment residue.
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG})
    for(size_t n=0;n<16;++n)
    for(size_t width:{size_t(1),size_t(2),size_t(4),size_t(8),size_t(16)}){
        const size_t alignment=std::min(width,version==CdrVersion::XCDR1?size_t(8):size_t(4));
        const size_t end=((n+alignment-1)/alignment)*alignment+width;
        CdrSizeCalculator exact(version,end),short_size(version,end-1);
        check(exact.bytes(n)&&exact.scalar(width)&&exact.size()==end);
        check(short_size.bytes(n)&&!short_size.scalar(width)&&short_size.size()==n);
        std::array<uint8_t,16> value{};
        value.fill(0xa5);
        CdrBuffer b(version,endian,end);
        check(b.reserve_output(end)&&b.write_bytes(value.data(),n));
        check(b.write_scalar(value.data(),width)&&b.position()==end);
        for(size_t i=n;i<end-width;++i)check(b.bytes()[i]==0);
        check(b.seek(n)&&b.push_read_limit(end-1));
        std::array<uint8_t,16> out{};
        check(!b.read_scalar(out.data(),width)&&b.position()==n&&out.front()==0);
    }
    // REV-11: independent scalar wire, unaligned host addresses, all widths.
    const uint16_t host_one=1;
    const bool host_le=*reinterpret_cast<const uint8_t*>(&host_one)==1;
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG})
    for(size_t width:{size_t(1),size_t(2),size_t(4),size_t(8),size_t(16)}){
        std::array<uint8_t,17> source{};
        for(size_t i=1;i<source.size();++i)source[i]=static_cast<uint8_t>(i*7);
        const size_t offset=std::min(width,version==CdrVersion::XCDR1?size_t(8):size_t(4));
        std::vector<uint8_t> wire(offset+width,0);wire[0]=0x51;
        for(size_t i=0;i<width;++i)wire[offset+i]=source[1+(host_le==(endian==Endianness::LITTLE)?i:width-1-i)];
        CdrBuffer buffer(version,endian,wire.size());
        const uint8_t prefix=0x51;
        check(buffer.write_bytes(&prefix,1)&&buffer.write_scalar(source.data()+1,width)&&buffer.bytes()==wire);
        check(!buffer.write_scalar(source.data()+1,width)&&buffer.bytes()==wire);
        check(buffer.borrow_input(wire.data(),wire.size())&&buffer.seek(1));
        std::array<uint8_t,17> out{};
        check(buffer.read_scalar(out.data()+1,width)&&buffer.remaining()==0);
        check(std::equal(out.begin()+1,out.begin()+1+width,source.begin()+1));
        const auto prior=out;
        check(buffer.borrow_input(wire.data(),wire.size()-1)&&buffer.seek(1));
        check(!buffer.read_scalar(out.data()+1,width)&&out==prior&&buffer.position()==1);
        check(buffer.reset_output());
        const uint32_t value=0x01020304u;
        const uint8_t zeros[4]={};
        CdrBuffer patch_buffer(version,endian);
        check(patch_buffer.write_bytes(zeros,4)&&patch_buffer.patch_u32(0,value));
        const bool le=endian==Endianness::LITTLE;
        for(unsigned i=0;i<4;++i)check(patch_buffer.bytes()[i]==static_cast<uint8_t>(value>>(8u*(le?i:3u-i))));
    }

}
