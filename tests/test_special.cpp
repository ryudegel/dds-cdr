// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/Encapsulation.h"
#include "dds/cdr/CdrSizeCalculator.h"
#include <cstdlib>
#include <algorithm>
using namespace dds::cdr;
static void check(bool b){if(!b)std::abort();}
int main(){
 for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
 for(auto e:{Endianness::LITTLE,Endianness::BIG}){
    const bool le=e==Endianness::LITTLE;
    ValueCodec::Float128 one{};one[0]=0x3f;one[1]=0xff;
    CdrBuffer f(v,e);uint8_t prefix=1;
    check(f.write_scalar(&prefix,1)&&ValueCodec::write_float128(f,one));
    std::vector<uint8_t> golden(v==CdrVersion::XCDR1?8:4,0);golden[0]=1;
    auto wire=one;if(le)std::reverse(wire.begin(),wire.end());
    golden.insert(golden.end(),wire.begin(),wire.end());check(f.bytes()==golden);
    // F08: real Float128 object backing a borrowed sample; aliasing must
    // reject without consuming or modifying the object.
    auto aliased=one;
    check(f.borrow_input(aliased.data(),aliased.size()));
    check(!ValueCodec::read_float128(f,aliased)&&f.position()==0&&aliased==one);
    check(!ValueCodec::write_float128(f,aliased)&&f.position()==0&&aliased==one);
    check(f.reset_output());
    CdrSizeCalculator c(v);check(c.scalar(1)&&c.scalar(16)&&c.size()==golden.size());
    for(size_t n=1;n<golden.size();++n){check(f.load(golden.data(),n)&&f.seek(1));ValueCodec::Float128 out{};check(!ValueCodec::read_float128(f,out)&&f.position()==1&&out==ValueCodec::Float128{});}
    check(f.load(golden.data(),golden.size())&&f.seek(1));ValueCodec::Float128 out{};check(ValueCodec::read_float128(f,out)&&out==one);
    for(unsigned bits:{8u,16u,32u}){
      CdrBuffer b(v,e);check(ValueCodec::write_enum(b,-2,bits));
      std::vector<uint8_t> g(bits/8,255);g[le?0:g.size()-1]=254;check(b.bytes()==g);
      check(b.load(g.data(),g.size()));int32_t x=0;check(ValueCodec::read_enum(b,x,bits)&&x==-2);
    }
    for(unsigned bits:{8u,16u,32u,64u}){
      CdrBuffer b(v,e);const uint64_t x=uint64_t(1)<<(bits-1);check(ValueCodec::write_bitmask(b,x,bits));
      std::vector<uint8_t> g(bits/8,0);g[le?g.size()-1:0]=128;check(b.bytes()==g);
      check(b.load(g.data(),g.size()));uint64_t y=0;check(ValueCodec::read_bitmask(b,y,bits)&&y==x);
    }
    // Table 33: nonzero unused wire bits do not belong to the bitmask.
    for(unsigned bits:{1u,7u,8u,9u,15u,16u,17u,31u,32u,33u,63u,64u}){
      const unsigned width=bits<=8?1u:bits<=16?2u:bits<=32?4u:8u;
      const uint64_t mask=bits==64?UINT64_MAX:(uint64_t{1}<<bits)-1;
      std::vector<uint8_t> mask_wire(width,0xff);
      mask_wire[le?0u:width-1]=0xfd;
      CdrBuffer b(v,e);uint64_t value=0;
      check(b.load(mask_wire.data(),mask_wire.size()));
      check(ValueCodec::read_bitmask(b,value,bits)&&value==(mask&~uint64_t{2})&&b.remaining()==0);
      check(b.load(mask_wire.data(),mask_wire.size()-1));value=0x1234;
      check(!ValueCodec::read_bitmask(b,value,bits)&&value==0x1234&&b.position()==0);
      check(!ValueCodec::read_bitmask(b,value,0)&&!ValueCodec::read_bitmask(b,value,65)&&value==0x1234&&b.position()==0);
      CdrBuffer mask_output(v,e);
      if(bits<64)check(!ValueCodec::write_bitmask(mask_output,uint64_t{1}<<bits,bits)&&mask_output.bytes().empty());
      check(ValueCodec::write_bitmask(mask_output,mask,bits));
      std::vector<uint8_t> expected(width,0);
      for(unsigned i=0;i<width;++i)expected[le?i:width-1-i]=static_cast<uint8_t>(mask>>(8u*i));
      check(mask_output.bytes()==expected);
    }
    CdrBuffer a(v,e);uint16_t x=0x1234;
    auto put=[](CdrBuffer& b,void* p){return b.write_scalar(p,2);};
    auto get=[](CdrBuffer& b,void* p){return b.read_scalar(p,2);};
    check(ValueCodec::write_alias(a,put,&x));
    const std::vector<uint8_t> ag=le?std::vector<uint8_t>{0x34,0x12}:std::vector<uint8_t>{0x12,0x34};
    check(a.bytes()==ag&&a.load(ag.data(),ag.size()));x=0;check(ValueCodec::read_alias(a,get,&x)&&x==0x1234);
    if(v==CdrVersion::XCDR2){
      struct Identifier {Encoding encoding;uint8_t xcdr,rtps;};
      // Table 39 orders PL before DELIMITED; RTPS Table 60 reverses them.
      const Identifier ids[]={{Encoding::PLAIN,0x10,0x06},{Encoding::PARAMETER_LIST,0x12,0x0a},{Encoding::DELIMITED,0x14,0x08}};
      for(auto context:{WireContext::XTYPES,WireContext::RTPS})for(const auto& id:ids){
        const bool rtps=context==WireContext::RTPS;
        const std::vector<uint8_t> g={0,static_cast<uint8_t>((rtps?id.rtps:id.xcdr)+(le?1u:0u)),0,0};
        CdrBuffer b(v,e);check(write_encapsulation(b,id.encoding,context)&&b.bytes()==g);
        check(b.load(g.data(),g.size()));
        Encapsulation h;
        check(!inspect_encapsulation(g.data(),g.size(),rtps?WireContext::XTYPES:WireContext::RTPS,h));
        check(read_encapsulation(b,context,h)&&h.encoding==id.encoding&&h.endian==e&&b.remaining()==0);
      }
    }
    for(uint8_t n=1;n<=4;++n){
      CdrBuffer b(v,e);check(write_encapsulation(b,Encoding::PLAIN,WireContext::RTPS));
      const uint8_t data[]={1,2,3,4};check(b.write_bytes(data,n)&&finish_rtps_encapsulation(b));
      std::vector<uint8_t> g={0,static_cast<uint8_t>((v==CdrVersion::XCDR1?0:6)+(le?1:0)),0,static_cast<uint8_t>(4-n),0,0,0,0};
      std::copy(data,data+n,g.begin()+4);check(b.bytes()==g);
      check(b.load(g.data(),g.size()));Encapsulation h;check(read_encapsulation(b,WireContext::RTPS,h)&&h.padding==4-n);
      CdrBuffer::ScopedReadLimit limit(b,b.bytes().size()-h.padding);check(limit.valid()&&b.remaining()==n);
    }
 }
}
