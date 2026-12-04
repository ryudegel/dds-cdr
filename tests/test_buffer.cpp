#include "dds/cdr/CdrBuffer.h"
#include <cstdlib>
#include "dds/cdr/Xcdr2Codec.h"
using namespace dds::cdr;
static void check(bool b){if(!b) std::abort();}
int main(){
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(v,e);
        uint32_t x=0x01020304; uint64_t y=0x0102030405060708ULL;
        check(b.write_scalar(&x,4)); check(b.write_scalar(&y,8));
        std::vector<uint8_t> golden=e==Endianness::LITTLE?std::vector<uint8_t>{4,3,2,1}:std::vector<uint8_t>{1,2,3,4};
        if(v==CdrVersion::XCDR1) golden.insert(golden.end(),4,0);
        for(unsigned i=0;i<8;++i) golden.push_back(static_cast<uint8_t>(e==Endianness::LITTLE?8-i:i+1));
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
}
