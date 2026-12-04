#include "dds/cdr/Encapsulation.h"
namespace dds::cdr {
bool inspect_encapsulation(const uint8_t* d,size_t n,WireContext c,Encapsulation& out){
    if(!d || n<4 || d[0] || d[2] || d[3]) return false;
    Encapsulation e;
    e.endian=(d[1]&1)?Endianness::LITTLE:Endianness::BIG;
    const unsigned id=d[1]&0xfeu;
    if(id==0 || id==2){e.version=CdrVersion::XCDR1; e.encoding=id==0?Encoding::PLAIN:Encoding::PARAMETER_LIST;}
    else {
        const unsigned base=c==WireContext::RTPS?6u:16u;
        if(id<base || id>base+4) return false;
        e.version=CdrVersion::XCDR2;
        e.encoding=id==base?Encoding::PLAIN:id==base+2?Encoding::DELIMITED:Encoding::PARAMETER_LIST;
    }
    out=e; return true;
}
bool write_encapsulation(CdrBuffer& b,Encoding e,WireContext c){
    if(b.position()!=0) return false;
    unsigned id=0;
    if(b.version()==CdrVersion::XCDR1){
        if(e==Encoding::DELIMITED) return false;
        id=e==Encoding::PLAIN?0u:2u;
    }else{
        id=c==WireContext::RTPS?6u:16u;
        id+=e==Encoding::PLAIN?0u:e==Encoding::DELIMITED?2u:4u;
    }
    const uint8_t h[4]={0,static_cast<uint8_t>(id+(b.endianness()==Endianness::LITTLE?1u:0u)),0,0};
    if(!b.write_bytes(h,4)) return false;
    b.reset_origin(); return true;
}
bool read_encapsulation(CdrBuffer& b,WireContext c,Encapsulation& out){
    Encapsulation e;
    if(b.position()!=0 || !inspect_encapsulation(b.bytes().data(),b.remaining(),c,e) ||
       e.version!=b.version() || e.endian!=b.endianness()) return false;
    uint8_t h[4]; if(!b.read_bytes(h,4)) return false;
    b.reset_origin(); out=e; return true;
}
}
