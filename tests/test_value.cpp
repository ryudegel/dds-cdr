// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/ValueCodec.h"
#include <cstdlib>
#include <cstring>
using namespace dds::cdr;
static void check(bool b){if(!b)std::abort();}
int main(){
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2}){
        const ValueCodec::NativeLayout<1,8,4,1> layout(version);
        const size_t n=version==CdrVersion::XCDR1?21:17;
        const auto order=ValueCodec::native_order(Endianness::LITTLE)?Endianness::LITTLE:Endianness::BIG;
        const uint8_t a=0xf3;
        const double b=-23.5;
        const int32_t c=-99;
        CdrBuffer ref(version,order);
        check(ref.write_scalar(&a,1) && ref.write_scalar(&b,8) &&
              ref.write_scalar(&c,4) && ValueCodec::write_bool(ref,true));
        check(layout.size()==n && layout.offsets()[1]==n-13);
        std::vector<uint8_t> out(n,0xff);
        const auto old=out;
        check(!layout.write(out,n-1,a,b,c,true) && out==old);
        auto* storage=out.data();
        check(layout.write(out,n,a,b,c,true) && out.data()==storage && out==ref.bytes());
        out.assign(1,a);
        check(layout.write(out,n,out[0],b,c,false) && out.back()==0);
        out.back()=1;
        check(out==ref.bytes());
        const ValueCodec::NativeLayout<1> invalid(static_cast<CdrVersion>(42));
        check(!invalid.write(out,n,a) && out==ref.bytes());
    }
    {
        uint8_t data[10]={0,1};
        const uint64_t value=0x123456789abcdef0ULL;
        check(!ValueCodec::write_native_at(nullptr,10,1,value));
        check(!ValueCodec::write_native_at(data,10,SIZE_MAX,value));
        check(!ValueCodec::write_native_at(data,8,1,value));
        check(data[1]==1 && data[8]==0);
        check(ValueCodec::write_native_at(data,9,1,value));
        check(std::memcmp(data+1,&value,sizeof(value))==0);
        check(!ValueCodec::write_native_at(data,9,9,true));
        check(ValueCodec::write_native_at(data,10,9,true) && data[9]==1);
        check(ValueCodec::write_native_at(data,10,9,false) && data[9]==0);
        check(ValueCodec::read_native_at<uint64_t>(data,9,1)==value);
        check(!ValueCodec::read_native_at<uint64_t>(data,8,1));
        check(!ValueCodec::read_native_at<uint32_t>(data,10,SIZE_MAX));
        check(!ValueCodec::read_native_at<uint32_t>(nullptr,4,0));
        check(ValueCodec::read_native_at<bool>(data,10,0)==false);
        data[9]=1;
        check(ValueCodec::read_native_at<bool>(data,10,9)==true);
        data[9]=2;
        check(!ValueCodec::read_native_at<bool>(data,10,9));
        check(!ValueCodec::read_native_at<bool>(data,9,9));
        check(ValueCodec::native_order(Endianness::LITTLE)!=ValueCodec::native_order(Endianness::BIG));
    }
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(v,e);
        const bool le=e==Endianness::LITTLE;
        const uint64_t a[]={1,2};
        check(ValueCodec::write_primitive_sequence(b,a,2,8,2));
        std::vector<uint8_t> g=le?std::vector<uint8_t>{2,0,0,0}:std::vector<uint8_t>{0,0,0,2};
        if(v==CdrVersion::XCDR1)g.insert(g.end(),4,0);
        for(uint8_t x:{uint8_t(1),uint8_t(2)}){
            if(le){g.push_back(x);g.insert(g.end(),7,0);}
            else{g.insert(g.end(),7,0);g.push_back(x);}
        }
        check(b.bytes()==g);check(b.load(g.data(),g.size()));
        std::vector<uint8_t> out;
        check(ValueCodec::read_primitive_sequence(b,out,8,2)&&out.size()==sizeof(a)&&std::memcmp(out.data(),a,sizeof(a))==0);
        check(b.load(g.data(),g.size()-1));check(!ValueCodec::read_primitive_sequence(b,out,8,2));
        CdrBuffer arr(v,e);
        check(ValueCodec::write_primitive_array(arr,a,2,8));
        check(arr.bytes()==std::vector<uint8_t>(g.end()-16,g.end()));
        check(arr.load(arr.bytes().data(),arr.bytes().size()));
        uint64_t dest[2]={};check(ValueCodec::read_primitive_array(arr,dest,2,8)&&dest[0]==1&&dest[1]==2);
        CdrBuffer str(v,e);
        check(ValueCodec::write_string(str,"abc",3));
        const std::vector<uint8_t> sg=le?std::vector<uint8_t>{4,0,0,0,97,98,99,0}:std::vector<uint8_t>{0,0,0,4,97,98,99,0};
        check(str.bytes()==sg);check(str.load(sg.data(),sg.size()));
        std::string s;check(ValueCodec::read_string(str,s,3)&&s=="abc");
        auto bad=sg;bad.at(7)=1;check(str.load(bad.data(),bad.size()));check(!ValueCodec::read_string(str,s,3)&&s=="abc");
        check(!ValueCodec::write_string(str,"abcd",3));
        CdrBuffer wide(v,e);
        const std::u16string ws={u'A',static_cast<char16_t>(0x1234)};
        const std::vector<uint8_t> wg=le?std::vector<uint8_t>{4,0,0,0,65,0,0x34,0x12}:std::vector<uint8_t>{0,0,0,4,0,65,0x12,0x34};
        check(ValueCodec::write_wstring(wide,ws,2)&&wide.bytes()==wg);
        for(size_t n=0;n<wg.size();++n){
            check(wide.load(wg.data(),n));std::u16string outw=u"old";
            check(!ValueCodec::read_wstring(wide,outw,2)&&wide.position()==0&&outw==u"old");
        }
        check(wide.load(wg.data(),wg.size()));std::u16string outw;
        check(ValueCodec::read_wstring(wide,outw,2)&&outw==ws);
        CdrBuffer flag(v,e);check(ValueCodec::write_bool(flag,true));check(flag.bytes()==std::vector<uint8_t>{1});
        const uint8_t invalid=2;check(flag.load(&invalid,1));bool value=true;check(!ValueCodec::read_bool(flag,value)&&value);
    }
    // Fresh swapped sequence: verify conversion against independently
    // constructed wire data, including the 16 KiB threshold and 256 KiB sizes.
    const uint16_t one=1;
    const bool host_le=*reinterpret_cast<const uint8_t*>(&one)==1;
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(size_t width:{size_t(2),size_t(4),size_t(8),size_t(16)})
    for(size_t threshold:{size_t(16384),size_t(262144)})
    for(size_t count:{threshold/width-1,threshold/width,threshold/width+1}){
        const auto e=host_le?Endianness::BIG:Endianness::LITTLE;
        const bool le=e==Endianness::LITTLE;
        std::vector<uint8_t> source(count*width);
        for(size_t i=0;i<source.size();++i)source[i]=static_cast<uint8_t>((i*17+3)%251);
        std::vector<uint8_t> wire;
        const auto n=static_cast<uint32_t>(count);
        for(unsigned i=0;i<4;++i)wire.push_back(static_cast<uint8_t>(n>>(8u*(le?i:3u-i))));
        if(v==CdrVersion::XCDR1&&width>=8)wire.insert(wire.end(),4,0);
        for(size_t i=0;i<count;++i)
            for(size_t j=width;j>0;--j)wire.push_back(source[i*width+j-1]);
        CdrBuffer b(v,e,wire.size());
        check(b.borrow_input(wire.data(),wire.size()));
        std::vector<uint8_t> out{7};
        check(ValueCodec::read_primitive_sequence(b,out,width,count)&&out==source&&b.remaining()==0);
        check(b.borrow_input(wire.data(),wire.size()-1));
        std::vector<uint8_t> small{9};
        const auto* prior=small.data();
        check(!ValueCodec::read_primitive_sequence(b,small,width,count)&&small==std::vector<uint8_t>{9}&&small.data()==prior&&b.position()==0);
        check(b.reset_output());
    }

}
