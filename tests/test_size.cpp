#include "dds/cdr/CdrSizeCalculator.h"
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/Encapsulation.h"
#include <cstdlib>
using namespace dds::cdr;
static void check(bool b){if(!b)std::abort();}
int main(){
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(v,e);CdrSizeCalculator s(v);
        uint8_t x=1;uint64_t a[]={1,2};
        check(write_encapsulation(b,Encoding::PLAIN,WireContext::RTPS)&&s.encapsulation());
        check(b.write_scalar(&x,1)&&s.scalar(1));
        check(ValueCodec::write_string(b,"abc",3)&&s.string(3));
        check(ValueCodec::write_primitive_sequence(b,a,2,8,2)&&s.sequence(2,8));
        check(b.bytes().size()==s.size());
        check(s.size()==(v==CdrVersion::XCDR1?44u:36u));
    }
    CdrSizeCalculator s(CdrVersion::XCDR2,8);
    check(!s.sequence(2,8)&&s.size()==0);
}
