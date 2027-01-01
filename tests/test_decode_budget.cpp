// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/CollectionCodec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/detail/DecodeBudget.h"
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
int main(){
    // F04: skipped PID_IGNORE headers are charged and failure restores budget.
    for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
        const bool le=endian==Endianness::LITTLE;
        CdrBuffer b(CdrVersion::XCDR1,endian);
        for(size_t n:{size_t(5),size_t(6)}){
            std::vector<uint8_t> raw;
            for(size_t i=0;i<n;++i){
                if(le)raw.insert(raw.end(),{0x03,0x3f,0,0});
                else raw.insert(raw.end(),{0x3f,0x03,0,0});
            }
            if(le)raw.insert(raw.end(),{0x02,0x7f,0,0});
            else raw.insert(raw.end(),{0x7f,0x02,0,0});
            check(b.borrow_input(raw.data(),raw.size())&&b.configure_decode_budgets(5,64,8));
            ParameterHeader h;h.id=99;
            if(n==5)check(Xcdr1Codec::read_parameter_header(b,h)&&h.sentinel&&b.remaining()==0&&!b.consume_elements(1));
            else check(!Xcdr1Codec::read_parameter_header(b,h)&&h.id==99&&b.position()==0&&b.consume_elements(5)&&!b.consume_elements(1));
            check(b.reset_output());
        }
    }
    // REV-01: both string codecs participate in cumulative dynamic byte
    // accounting. Failed validation and enclosing transactions restore it.
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(version,endian);
        const std::string s(65,'A');
        const std::u16string w(33,u'B');
        check(ValueCodec::write_string(b,s,s.size())&&ValueCodec::write_wstring(b,w,w.size()));
        const auto wire=b.bytes();
        std::string out="old";std::u16string wide=u"old";
        check(b.borrow_input(wire.data(),wire.size())&&b.configure_decode_budgets(0,65,16));
        check(!ValueCodec::read_string(b,out,s.size())&&out=="old"&&b.position()==0);
        check(b.configure_decode_budgets(0,66,16));
        {CdrBuffer::ReadTransaction outer(b);
         check(ValueCodec::read_string(b,out,s.size())&&out==s);
         const auto p=b.position();
         check(!ValueCodec::read_wstring(b,wide,w.size())&&wide==u"old"&&b.position()==p);}
        check(b.position()==0&&ValueCodec::read_string(b,out,s.size())&&out==s);
        check(b.borrow_input(wire.data(),wire.size())&&b.configure_decode_budgets(0,132,16));
        check(ValueCodec::read_string(b,out,s.size())&&ValueCodec::read_wstring(b,wide,w.size())&&wide==w&&b.remaining()==0);
        check(b.seek(0)&&!ValueCodec::read_string(b,out,s.size())&&b.position()==0);
        check(b.borrow_input(wire.data(),wire.size())&&b.configure_decode_limits(1,16));
        check(ValueCodec::read_string(b,out,s.size())&&ValueCodec::read_wstring(b,wide,w.size())&&b.consume_elements(1)&&!b.consume_elements(1));
        check(b.reset_output()&&b.configure_decode_budgets(0,0,16));
        check(ValueCodec::write_wstring(b,u"",0));
        const auto empty=b.bytes();check(b.borrow_input(empty.data(),empty.size()));
        check(ValueCodec::read_wstring(b,wide,0)&&wide.empty());
    }
    detail::DecodeBudget policy(10);
    check(policy.consume_bulk(10,10)&&!policy.consume_bulk(1,1));
    check(policy.consume_elements(1000000)&&!policy.consume_elements(1));
    policy.configure_split(2,8);
    auto snapshot=policy.snapshot();
    check(policy.consume_elements(2)&&policy.consume_bulk(4,8));
    policy.restore(snapshot);
    check(policy.consume_elements(2)&&policy.consume_bulk(4,8));
    policy.reset();check(policy.consume_bulk(1,8)&&policy.consume_elements(2));
    policy.configure_shared(3,10);
    check(policy.consume_bytes(10)&&!policy.consume_bytes(1));
    check(policy.consume_bulk(2,100)&&policy.consume_elements(1)&&!policy.consume_bulk(1,1));
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
        constexpr size_t MiB=1024u*1024u;
        CdrBuffer b(version,endian,8*MiB+64);
        std::vector<uint8_t> source(8*MiB);
        for(size_t i=0;i<source.size();++i)source[i]=static_cast<uint8_t>(i);
        check(ValueCodec::write_primitive_sequence(b,source.data(),source.size(),1,source.size()));
        const auto wire=b.bytes();
        check(b.borrow_input(wire.data(),wire.size()));
        std::vector<uint8_t> out{99};
        check(ValueCodec::read_primitive_sequence(b,out,1,source.size())&&out==source&&b.remaining()==0);
        check(b.borrow_input(wire.data(),wire.size())&&b.configure_decode_limits(1000000,128));
        out={99};check(!ValueCodec::read_primitive_sequence(b,out,1,source.size())&&out==std::vector<uint8_t>{99}&&b.position()==0);
        check(b.configure_decode_budgets(2,source.size(),128));
        {CdrBuffer::ReadTransaction outer(b);
         check(ValueCodec::read_primitive_sequence(b,out,1,source.size()));
         check(b.consume_elements(2)&&!b.consume_elements(1));
         check(!b.configure_decode_budgets(5,5,5));}
        check(b.position()==0&&b.consume_elements(2));
        check(ValueCodec::read_primitive_sequence(b,out,1,source.size())&&out==source);
        check(b.seek(0));out={99};
        check(!ValueCodec::read_primitive_sequence(b,out,1,source.size())&&out==std::vector<uint8_t>{99}&&b.position()==0);
        check(b.borrow_input(wire.data(),wire.size())&&b.consume_elements(2));
        check(ValueCodec::read_primitive_sequence(b,out,1,source.size()));
        check(b.borrow_input(wire.data(),wire.size()-1));out={99};
        check(!ValueCodec::read_primitive_sequence(b,out,1,source.size())&&out==std::vector<uint8_t>{99}&&b.position()==0);
        check(b.borrow_input(wire.data(),wire.size())&&b.configure_decode_budgets(2,source.size()-1,128));
        check(!ValueCodec::read_primitive_sequence(b,out,1,source.size())&&out==std::vector<uint8_t>{99}&&b.position()==0);
        check(b.reset_output()&&b.configure_decode_budgets(2,source.size(),128));
        uint32_t three=3;check(b.write_scalar(&three,4));
        const auto count_wire=b.bytes();check(b.borrow_input(count_wire.data(),count_wire.size()));
        size_t count=99,calls=0;
        auto callback=[](CdrBuffer&,size_t,void* p){++*static_cast<size_t*>(p);return true;};
        check(!CollectionCodec::read(b,CollectionKind::SEQUENCE,true,0,3,callback,&calls,count)&&calls==0&&count==99&&b.position()==0);
        check(b.reset_output()&&b.configure_decode_budgets(1,8,128));
        uint64_t values[]={7,8};check(ValueCodec::write_primitive_sequence(b,values,2,8,2));
        const auto wide=b.bytes();check(b.borrow_input(wide.data(),wide.size()));
        check(!ValueCodec::read_primitive_sequence(b,out,8,2)&&b.position()==0);
        check(b.configure_decode_budgets(0,16,128));
        check(ValueCodec::read_primitive_sequence(b,out,8,2)&&out.size()==16);
        // R02: enough bytes for raw elements but not their alignment gap.
        // The aligned XCDR1 payload is four bytes longer than the raw count.
        for(size_t width:{size_t(8),size_t(16)}){
            check(b.reset_output()&&b.configure_decode_budgets(0,131072,128));
            std::vector<uint8_t> data(131072,0x5a);
            const size_t n=data.size()/width;
            check(ValueCodec::write_primitive_sequence(b,data.data(),n,width,n));
            const auto sample=b.bytes();
            if(version==CdrVersion::XCDR1){
                check(b.borrow_input(sample.data(),4+data.size()));
                out={99};const auto cap=out.capacity();
                check(!ValueCodec::read_primitive_sequence(b,out,width,n)&&b.position()==0&&out==std::vector<uint8_t>{99}&&out.capacity()==cap);
            }
            check(b.borrow_input(sample.data(),sample.size()));
            check(ValueCodec::read_primitive_sequence(b,out,width,n)&&out==data);
            check(b.reset_output());
            // Borrowed input must survive a rejected attempt to swap out its
            // own backing vector. This is a real vector, not type-punned storage.
            auto alias=sample;
            check(b.borrow_input(alias.data(),alias.size()));
            const auto* ptr=alias.data();
            check(!ValueCodec::read_primitive_sequence(b,alias,width,n)&&alias==sample&&alias.data()==ptr&&b.position()==0);
            check(ValueCodec::read_primitive_sequence(b,out,width,n)&&out==data);
            check(b.reset_output());
            // Empty sequences never demand element alignment or byte budget.
            check(b.configure_decode_budgets(0,0,128));
            check(ValueCodec::write_primitive_sequence(b,nullptr,0,width,0));
            const auto empty=b.bytes();
            check(b.borrow_input(empty.data(),empty.size()));
            check(ValueCodec::read_primitive_sequence(b,out,width,0)&&out.empty()&&b.remaining()==0);
        }
        // R02 reuse: preserve allocation across varying sequence lengths and
        // empty payloads, with full rollback on malformed and over-budget data.
        for(size_t width:{size_t(1),size_t(2),size_t(4),size_t(8),size_t(16)}){
            check(b.reset_output());
            std::vector<uint8_t> data(131088);
            for(size_t i=0;i<data.size();++i)data[i]=static_cast<uint8_t>(i%251);
            check(b.configure_decode_budgets(0,data.size(),128));
            out.resize(data.size());
            const auto capacity=out.capacity();
            const auto* ptr=out.data();
            for(size_t len:{size_t(131088),size_t(65536),size_t(0),size_t(131088)}){
                check(b.reset_output()&&ValueCodec::write_primitive_sequence(b,data.data(),len/width,width,len/width));
                const auto sample=b.bytes();
                check(b.borrow_input(sample.data(),sample.size()));
                // Exercise the caller's cleared-vector reuse as well as
                // growing/shrinking live output. Capacity must stay unchanged.
                if(len==131088)out.clear();
                const auto previous=out;
                if(len){
                    check(b.set_payload_end(sample.size()-1));
                    check(!ValueCodec::read_primitive_sequence(b,out,width,len/width)&&out==previous&&out.capacity()==capacity&&b.position()==0);
                    check(b.borrow_input(sample.data(),sample.size()));
                    check(b.configure_decode_budgets(0,len-1,128));
                    check(!ValueCodec::read_primitive_sequence(b,out,width,len/width)&&out==previous&&b.position()==0);
                    check(b.configure_decode_budgets(0,data.size(),128));
                }
                check(ValueCodec::read_primitive_sequence(b,out,width,len/width)&&out.size()==len&&out.capacity()==capacity&&b.remaining()==0);
                if(len)check(out.data()==ptr&&std::memcmp(out.data(),data.data(),len)==0);
                check(b.reset_output());
            }
        }
        // R02 fresh swapped growth: threshold, partial chunks, exact bytes,
        // allocation replacement and unchanged destination on truncation.
        for(size_t width:{size_t(2),size_t(4),size_t(8),size_t(16)}){
            for(size_t n:{16384/width-1,16384/width,16384/width+1,size_t(131088)/width}){
                const size_t len=n*width;
                std::vector<uint8_t> data(len);
                for(size_t i=0;i<len;++i)data[i]=static_cast<uint8_t>((i*13+7)%251);
                check(b.reset_output()&&b.configure_decode_budgets(0,len,128));
                check(ValueCodec::write_primitive_sequence(b,data.data(),n,width,n));
                const auto sample=b.bytes();
                std::vector<uint8_t> fresh{0x99};
                check(b.borrow_input(sample.data(),sample.size()-1));
                check(!ValueCodec::read_primitive_sequence(b,fresh,width,n)&&fresh==std::vector<uint8_t>{0x99}&&b.position()==0);
                check(b.borrow_input(sample.data(),sample.size()));
                check(ValueCodec::read_primitive_sequence(b,fresh,width,n)&&fresh==data&&b.remaining()==0);
                check(b.reset_output());
            }
        }
        std::cout<<"decode budget OK version="<<int(version)<<" endian="<<int(endian)<<'\n';
    }
}
