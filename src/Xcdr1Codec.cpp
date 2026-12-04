#include "dds/cdr/Xcdr1Codec.h"
namespace dds::cdr {
bool Xcdr1Codec::write_plain_header(CdrBuffer& b,Endianness e){
    const uint8_t h[4]={0,static_cast<uint8_t>(e==Endianness::LITTLE?1:0),0,0};
    if(!b.write_bytes(h,4)) return false;
    b.reset_origin(); return true;
}
bool Xcdr1Codec::read_plain_header(CdrBuffer& b,Endianness& e){
    uint8_t h[4];
    if(!b.read_bytes(h,4)||h[0]!=0||h[1]>1||h[2]!=0||h[3]!=0) return false;
    e=h[1]?Endianness::LITTLE:Endianness::BIG;
    b.reset_origin(); return true;
}
}
