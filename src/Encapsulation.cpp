#include "dds/cdr/Encapsulation.h"
namespace dds::cdr {
bool inspect_encapsulation(const uint8_t* d,size_t n,WireContext c,Encapsulation& out){
    if(!d || n<4 || d[0] || d[2] || (c==WireContext::RTPS?(d[3]>3 || (d[3] && (n%4 || n-4<d[3]))):d[3]!=0)) return false;
    Encapsulation e;
    e.padding=d[3];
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
    if(b.position()!=0 || (e!=Encoding::PLAIN&&e!=Encoding::DELIMITED&&e!=Encoding::PARAMETER_LIST)) return false;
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
    if(!b.idle() || b.position()!=0 || !inspect_encapsulation(b.input_data(),b.remaining(),c,e) ||
       e.version!=b.version() || e.endian!=b.endianness()) return false;
    uint8_t h[4]; if(!b.read_bytes(h,4)) return false;
    if(e.padding&&!b.set_payload_end(b.input_size()-e.padding))return false;
    b.reset_origin(); out=e; return true;
}
bool finish_rtps_encapsulation(CdrBuffer& b){
    Encapsulation e;
    if(b.is_borrowed()||!b.idle()||b.position()!=b.bytes().size()||!inspect_encapsulation(b.bytes().data(),b.bytes().size(),WireContext::RTPS,e)||e.padding||e.version!=b.version()||e.endian!=b.endianness())return false;
    const uint8_t pad=static_cast<uint8_t>((4-b.position()%4)%4);
    const uint8_t zero[3]={};
    const auto id=b.bytes()[1];
    if(!b.write_bytes(zero,pad))return false;
    const uint32_t word=b.endianness()==Endianness::LITTLE?
        (static_cast<uint32_t>(id)<<8)|(static_cast<uint32_t>(pad)<<24):
        (static_cast<uint32_t>(id)<<16)|pad;
    return b.patch_u32(0,word);
}
}
