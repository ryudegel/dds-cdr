#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/CollectionCodec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/detail/DecodeBudget.h"
#include <cstdlib>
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
    detail::DecodeBudget policy(10);
    check(policy.consume_bulk(10,10)&&!policy.consume_bulk(1,1));
    check(policy.consume_elements(1000000)&&!policy.consume_elements(1));
    policy.configure_split(2,8);
    auto snapshot=policy.snapshot();
    check(policy.consume_elements(2)&&policy.consume_bulk(4,8));
    policy.restore(snapshot);
    check(policy.consume_elements(2)&&policy.consume_bulk(4,8));
    policy.reset();check(policy.consume_bulk(1,8)&&policy.consume_elements(2));
    policy.configure_shared(3);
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
        std::cout<<"decode budget OK version="<<int(version)<<" endian="<<int(endian)<<'\n';
    }
}
