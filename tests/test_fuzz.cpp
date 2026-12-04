#include "dds/cdr/CdrBuffer.h"
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Encapsulation.h"
#include <cstdlib>
#include <random>
using namespace dds::cdr;
int main(){
 std::mt19937 rng(20261204);
 for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto e:{Endianness::LITTLE,Endianness::BIG}){
 CdrBuffer b(v,e,4096);
 for(unsigned i=0;i<500000;++i){
 std::vector<uint8_t> raw(rng()%65);
 for(auto& x:raw)x=static_cast<uint8_t>(rng());
 if(!b.load(raw.data(),raw.size()))std::abort();
 bool ok=false;
 switch(i%4){
 case 0:{std::string s;ok=ValueCodec::read_string(b,s,64);break;}
 case 1:{std::u16string s;ok=ValueCodec::read_wstring(b,s,64);break;}
 case 2:{std::vector<uint8_t> s;ok=ValueCodec::read_primitive_sequence(b,s,4,64);break;}
 default:{bool x=false;ok=ValueCodec::read_bool(b,x);break;}
 }
 if(b.position()>raw.size()||(!ok&&b.position()!=0))std::abort();
 }
 }
}
