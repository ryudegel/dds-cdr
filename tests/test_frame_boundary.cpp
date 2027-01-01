// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/Encapsulation.h"
#include "dds/cdr/Xcdr1Codec.h"
#include <array>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}

// Run independently against the original reviewed revision to demonstrate
// that the reported defects really existed, not merely test assumptions.
static void reproduce_review_baseline(){
    const uint8_t raw[]={0,7,0,3,0xaa,0,0,0,0xde,0xad,0xbe,0xef};
    CdrBuffer b(CdrVersion::XCDR2,Endianness::LITTLE);
    Encapsulation enc;
    check(b.borrow_input(raw,sizeof raw)&&b.set_payload_end(8));
    check(read_encapsulation(b,WireContext::RTPS,enc)&&b.remaining()==5);
    check(b.borrow_input(raw,sizeof raw)&&b.set_payload_end(8));
    bool entered=false,header_ok=true;
    uint8_t output=99;
    check(!b.decode_atomic(output,[&](CdrBuffer& in,uint8_t&){
        entered=true;header_ok=read_encapsulation(in,WireContext::RTPS,enc);return header_ok;
    }));
    check(entered&&!header_ok&&output==99&&b.position()==0&&b.remaining()==8);
}
int main(int argc,char** argv){
    if(argc==2&&std::strcmp(argv[1],"--review-baseline")==0){reproduce_review_baseline();return 0;}
    // G2-01: a real enum object inside the borrowed backing range, but
    // outside the active frame. Publication must not mutate borrowed storage.
    for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
        struct Sample {std::array<uint8_t,4> header;Endianness output;};
        Sample sample{{0,static_cast<uint8_t>(endian==Endianness::LITTLE?1:0),0,0},
                      endian==Endianness::LITTLE?Endianness::BIG:Endianness::LITTLE};
        const auto before=sample.output;
        CdrBuffer buffer(CdrVersion::XCDR1,endian);
        check(buffer.borrow_input(reinterpret_cast<const uint8_t*>(&sample),sizeof sample)&&buffer.set_payload_end(4));
        check(!Xcdr1Codec::read_plain_header(buffer,sample.output)&&sample.output==before&&buffer.position()==0&&buffer.remaining()==4);
        Endianness independent=before;
        check(Xcdr1Codec::read_plain_header(buffer,independent)&&independent==endian&&buffer.remaining()==0);
        check(buffer.reset_output());
    }
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG})
    for(bool borrowed:{false,true})
    for(uint8_t pad:{uint8_t(0),uint8_t(1),uint8_t(2),uint8_t(3)}){
        const uint8_t id=static_cast<uint8_t>((v==CdrVersion::XCDR1?0:6)+(endian==Endianness::LITTLE?1:0));
        const std::array<uint8_t,12> raw{0,id,0,pad,0xaa,0,0,0,0xde,0xad,0xbe,0xef};
        CdrBuffer b(v,endian);
        auto bind=[&](){check(borrowed?b.borrow_input(raw.data(),raw.size()):b.load(raw.data(),raw.size()));};
        auto frame=[&](){bind();check(b.set_payload_end(8));};
        const size_t end=8-pad;
        Encapsulation enc;
        frame();
        check(!b.set_payload_end(9)&&b.remaining()==8);
        check(read_encapsulation(b,WireContext::RTPS,enc)&&enc.padding==pad&&b.position()==4&&b.remaining()==end-4);
        check(!b.seek(end+1)&&!b.set_payload_end(end+1));
        uint8_t x=0;check(b.read_bytes(&x,1)&&x==0xaa);
        check(b.seek(end)&&!b.read_bytes(&x,1));

        // Failure, exception and successful atomic publication, including
        // original frame boundary and decode budget restoration.
        frame();check(b.configure_decode_budgets(1,64,8));
        std::vector<uint8_t> output{99};
        auto decode=[&](CdrBuffer& in,std::vector<uint8_t>& dst){
            Encapsulation header;
            if(!read_encapsulation(in,WireContext::RTPS,header)||header.padding!=pad||!in.consume_elements(1))return false;
            dst.resize(in.remaining());
            return in.read_bytes(dst.data(),dst.size())&&in.remaining()==0;
        };
        check(!b.decode_atomic(output,[&](CdrBuffer& in,std::vector<uint8_t>& dst){check(decode(in,dst));return false;}));
        check(b.position()==0&&b.remaining()==8&&output==std::vector<uint8_t>{99}&&b.idle());
        bool caught=false;
        try{b.decode_atomic(output,[&](CdrBuffer& in,std::vector<uint8_t>& dst)->bool{check(decode(in,dst));throw std::runtime_error("rollback");});}
        catch(const std::runtime_error&){caught=true;}
        check(caught&&b.position()==0&&b.remaining()==8&&output==std::vector<uint8_t>{99});
        check(b.decode_atomic(output,decode)&&b.position()==end&&b.remaining()==0&&output.size()==end-4&&output[0]==0xaa&&!b.consume_elements(1));

        // Nested commit must not prevent an outer rollback.
        frame();
        {CdrBuffer::ReadTransaction outer(b);
            {CdrBuffer::ReadTransaction inner(b);
                check(read_encapsulation(b,WireContext::RTPS,enc)&&inner.commit(true));}
            check(b.remaining()==end-4);
        }
        check(b.position()==0&&b.remaining()==8&&b.idle());
        // Old frame limit must survive rollback, whereas reset/rebind
        // explicitly permits a new full-size sample.
        check(!b.set_payload_end(9));bind();check(b.remaining()==12);
        check(b.set_payload_end(8));
        {CdrBuffer::ScopedReadLimit guard(b,8);check(guard.valid()&&!read_encapsulation(b,WireContext::RTPS,enc));}
        {CdrBuffer::ScopedOrigin guard(b);check(!read_encapsulation(b,WireContext::RTPS,enc));}
        check(b.position()==0&&b.remaining()==8);
        // Public setter stays idle-only even inside a read transaction.
        {CdrBuffer::ReadTransaction tx(b);check(!b.set_payload_end(7));}
        check(b.remaining()==8);
        if(v==CdrVersion::XCDR1){
            check(b.decode_atomic(output,[&](CdrBuffer& in,std::vector<uint8_t>& dst){
                Endianness parsed=Endianness::LITTLE;
                if(!Xcdr1Codec::read_plain_header(in,parsed)||parsed!=endian)return false;
                dst.resize(in.remaining());return in.read_bytes(dst.data(),dst.size());
            }));
        }
        frame();check(b.configure_decode_limits(1,1));
        {CdrBuffer::ReadTransaction outer(b);
            {CdrBuffer::ReadTransaction inner(b);check(!read_encapsulation(b,WireContext::RTPS,enc));}
            check(b.position()==0&&b.remaining()==8);
        }
        // Failure leaves caller's header unchanged and does not consume bytes.
        frame();check(b.set_payload_end(3));enc.padding=99;
        check(!read_encapsulation(b,WireContext::RTPS,enc)&&enc.padding==99&&b.position()==0&&b.remaining()==3);
        check(b.reset_output());
    }
}
