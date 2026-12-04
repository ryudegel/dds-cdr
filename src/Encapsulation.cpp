#include "dds/cdr/Encapsulation.h"
namespace dds::cdr {
namespace {
// XTypes 1.3 Table 39 (XCDR) and Table 60 (RTPS) order these IDs differently.
unsigned xcdr2_encoding_id(Encoding encoding,WireContext context){
    if(context==WireContext::RTPS)
        return encoding==Encoding::PLAIN?0x06u:encoding==Encoding::DELIMITED?0x08u:0x0au;
    return encoding==Encoding::PLAIN?0x10u:encoding==Encoding::PARAMETER_LIST?0x12u:0x14u;
}
}
bool inspect_encapsulation(const uint8_t* d,size_t n,WireContext c,Encapsulation& out){
    return inspect_encapsulation(d,n,c,out,RtpsOptionsPolicy::STRICT);
}
bool inspect_encapsulation(const uint8_t* d,size_t n,WireContext c,Encapsulation& out,RtpsOptionsPolicy policy){
    if(!d||n<4||d[0]||(c!=WireContext::RTPS&&c!=WireContext::XTYPES)||
       (policy!=RtpsOptionsPolicy::STRICT&&policy!=RtpsOptionsPolicy::IGNORE_UNASSIGNED))return false;
    // Standalone inspection also promises read-only input. Reject an
    // output object anywhere in the supplied sample, not just its header.
    const auto input=reinterpret_cast<uintptr_t>(d);
    const auto output=reinterpret_cast<uintptr_t>(&out);
    if(output>=input?output-input<n:input-output<sizeof(out))return false;
    const bool rtps=c==WireContext::RTPS;
    const uint8_t pad=rtps?static_cast<uint8_t>(d[3]&3u):uint8_t(0);
    if(!rtps||policy==RtpsOptionsPolicy::STRICT){
        if(d[2]||(rtps?(d[3]&0xfcu)!=0:d[3]!=0))return false;
    }
    if(pad&&(n%4||n-4<pad))return false;
    Encapsulation e;
    e.padding=pad;
    e.endian=(d[1]&1)?Endianness::LITTLE:Endianness::BIG;
    const unsigned id=d[1]&0xfeu;
    if(id==0 || id==2){e.version=CdrVersion::XCDR1; e.encoding=id==0?Encoding::PLAIN:Encoding::PARAMETER_LIST;}
    else {
        e.version=CdrVersion::XCDR2;
        if(id==xcdr2_encoding_id(Encoding::PLAIN,c)) e.encoding=Encoding::PLAIN;
        else if(id==xcdr2_encoding_id(Encoding::DELIMITED,c)) e.encoding=Encoding::DELIMITED;
        else if(id==xcdr2_encoding_id(Encoding::PARAMETER_LIST,c)) e.encoding=Encoding::PARAMETER_LIST;
        else return false;
    }
    out=e; return true;
}
bool write_encapsulation(CdrBuffer& b,Encoding e,WireContext c){
    if(b.position()!=0 || b.origin_!=0 || b.origin_depth_ || (c!=WireContext::RTPS&&c!=WireContext::XTYPES) || (e!=Encoding::PLAIN&&e!=Encoding::DELIMITED&&e!=Encoding::PARAMETER_LIST)) return false;
    unsigned id=0;
    if(b.version()==CdrVersion::XCDR1){
        if(e==Encoding::DELIMITED) return false;
        id=e==Encoding::PLAIN?0u:2u;
    }else{
        id=xcdr2_encoding_id(e,c);
    }
    const uint8_t h[4]={0,static_cast<uint8_t>(id+(b.endianness()==Endianness::LITTLE?1u:0u)),0,0};
    if(!b.write_bytes(h,4)) return false;
    b.origin_=b.pos_; return true;
}
bool read_encapsulation(CdrBuffer& b,WireContext c,Encapsulation& out){
    return read_encapsulation(b,c,out,RtpsOptionsPolicy::STRICT);
}
bool read_encapsulation(CdrBuffer& b,WireContext c,Encapsulation& out,RtpsOptionsPolicy policy){
    // Validate the whole framing operation before mutating sample state.
    // remaining() is the active frame length at position zero, not the
    // underlying allocation size. In a read transaction its boundary is
    // snapshotted together with cursor and origin.
    if(!b.depth_valid()||b.pos_!=0||b.origin_!=0||b.origin_depth_||
       !b.limits_.empty()||b.aliases(&out,sizeof(out)))return false;
    const size_t sample_end=b.remaining();
    Encapsulation e;
    if(!inspect_encapsulation(b.input_data(),sample_end,c,e,policy)||
       e.version!=b.version()||e.endian!=b.endianness())return false;
    // inspect_encapsulation guarantees header + padding fit. No failure
    // path remains, and no additional transaction/depth charge is needed.
    b.pos_=b.origin_=4;
    if(e.padding)b.payload_end_=sample_end-e.padding;
    out=e;return true;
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
