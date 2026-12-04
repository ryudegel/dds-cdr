#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Encapsulation.h"
namespace dds::cdr {
bool Xcdr1Codec::write_plain_header(CdrBuffer& b,Endianness e){
    return b.version()==CdrVersion::XCDR1 && b.endianness()==e && write_encapsulation(b,Encoding::PLAIN,WireContext::RTPS);
}
bool Xcdr1Codec::read_plain_header(CdrBuffer& b,Endianness& e){
    if(b.aliases(&e,sizeof(e)))return false;
    Encapsulation h;
    if(!inspect_encapsulation(b.input_data(),b.remaining(),WireContext::RTPS,h) ||
       h.version!=CdrVersion::XCDR1 || h.encoding!=Encoding::PLAIN ||
       !read_encapsulation(b,WireContext::RTPS,h)) return false;
    e=h.endian; return true;
}
bool Xcdr1Codec::write_parameter_header(CdrBuffer& b,uint32_t id,bool mu,uint32_t length){
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    return tx.commit([&]()->bool{
    if(b.version()!=CdrVersion::XCDR1 || id>0x0fffffffu) return false;
    // Align the parameter header as a 4-byte unit.
    if(id<=0x3f00u && length<=0xffffu){
        const uint32_t h=b.endianness()==Endianness::LITTLE?
            (length<<16)|(mu?0x4000u:0u)|id:
            ((id|(mu?0x4000u:0u))<<16)|length;
        return b.write_scalar(&h,4);
    }
    const uint32_t h=b.endianness()==Endianness::LITTLE?0x00087f01u:0x7f010008u;
    const uint32_t member=id|(mu?0x40000000u:0u);
    return b.write_scalar(&h,4)&&b.write_scalar(&member,4)&&b.write_scalar(&length,4);
    }());
}
bool Xcdr1Codec::write_sentinel(CdrBuffer& b){
    if(b.version()!=CdrVersion::XCDR1) return false;
    const uint32_t h=b.endianness()==Endianness::LITTLE?0x00007f02u:0x7f020000u;
    return b.write_scalar(&h,4);
}
bool Xcdr1Codec::read_parameter_header(CdrBuffer& b,ParameterHeader& out){
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid()||b.version()!=CdrVersion::XCDR1) return false;
    for(;;){
    uint32_t h=0;
    if(!b.read_scalar(&h,4)) return false;
    const bool le=b.endianness()==Endianness::LITTLE;
    const uint32_t pid=le?h&0xffffu:h>>16;
    uint32_t length=le?h>>16:h&0xffffu;
    if((pid&0xbfffu)==0x3f03u){
        if(!b.consume_elements(1)||length>b.remaining()||!b.seek(b.position()+length))return false;
        continue;
    }
    ParameterHeader p;
    if((pid&0xbfffu)==0x3f02u){if(length) return false; p.sentinel=true;}
    else if((pid&0xbfffu)==0x3f01u){
        uint32_t member=0;
        if(length!=8 || !b.read_scalar(&member,4) || !b.read_scalar(&length,4) || (member&0xb0000000u)) return false;
        p.id=member&0x0fffffffu; p.must_understand=(member&0x40000000u)!=0;
    }else{
        p.id=pid&0x3fffu; p.must_understand=(pid&0x4000u)!=0;
        if(p.id>0x3f00u || (pid&0x8000u)) return false;
    }
    if(length>b.remaining()) return false;
    p.end=b.position()+length;
    if(!tx.commit(true))return false;
    out=p;return true;
    }
}
}
