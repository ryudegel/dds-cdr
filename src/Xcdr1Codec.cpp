#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Encapsulation.h"
namespace dds::cdr {
bool Xcdr1Codec::write_plain_header(CdrBuffer& b,Endianness e){
    return b.version()==CdrVersion::XCDR1 && b.endianness()==e && write_encapsulation(b,Encoding::PLAIN,WireContext::RTPS);
}
bool Xcdr1Codec::read_plain_header(CdrBuffer& b,Endianness& e){
    return read_plain_header(b,e,RtpsOptionsPolicy::STRICT);
}
bool Xcdr1Codec::read_plain_header(CdrBuffer& b,Endianness& e,RtpsOptionsPolicy policy){
    if(b.aliases(&e,sizeof(e)))return false;
    Encapsulation h;
    if(!inspect_encapsulation(b.input_data(),b.remaining(),WireContext::RTPS,h,policy) ||
       h.version!=CdrVersion::XCDR1 || h.encoding!=Encoding::PLAIN ||
       !read_encapsulation(b,WireContext::RTPS,h,policy)) return false;
    e=h.endian; return true;
}
bool Xcdr1Codec::write_parameter_header(CdrBuffer& b,uint32_t id,bool mu,uint32_t length){
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    return tx.commit([&]()->bool{
    if(b.version()!=CdrVersion::XCDR1 || id>=0x0fffffffu) return false;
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
    return read_parameter_header(b,out,Xcdr1ParameterProfile::STRICT);
}
bool Xcdr1Codec::read_parameter_header(CdrBuffer& b,ParameterHeader& out,Xcdr1ParameterProfile profile){
    if(profile!=Xcdr1ParameterProfile::STRICT&&profile!=Xcdr1ParameterProfile::OPENDDS_LEGACY_USER_TYPE)return false;
    if(b.aliases(&out,sizeof(out)))return false;
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid()||b.version()!=CdrVersion::XCDR1) return false;
    for(;;){
    uint32_t h=0;
    if(!b.read_scalar(&h,4)) return false;
    const bool le=b.endianness()==Endianness::LITTLE;
    const uint32_t pid=le?h&0xffffu:h>>16;
    uint32_t length=le?h>>16:h&0xffffu;
    const bool impl=(pid&0x8000u)!=0;
    const bool mu=(pid&0x4000u)!=0;
    const uint32_t short_id=pid&0x3fffu;
    // XTypes 1.3 7.4.1.2.1/Table 34: implementation-specific PIDs
    // never denote the OMG reserved markers, even when the low bits match.
    // Every ignored header is charged to the same bounded decode budget.
    auto skip=[&](){return b.consume_elements(1)&&length<=b.remaining()&&b.seek(b.position()+length);};
    // OpenDDS 3.34 writes both short flags unconditionally, including
    // the outer extended marker. Keep MU for unknown-member rejection;
    // never reinterpret implementation-specific reserved markers.
    const bool legacy=profile==Xcdr1ParameterProfile::OPENDDS_LEGACY_USER_TYPE
        &&impl&&mu&&short_id<=0x3f01u;
    if((impl&&!legacy)||short_id>=0x3f04u){
        if(mu||!skip())return false;
        continue;
    }
    if(short_id==0x3f03u){
        if(!skip())return false;
        continue;
    }
    ParameterHeader p;
    if(short_id==0x3f02u){if(length)return false;p.sentinel=true;}
    else if(short_id==0x3f01u){
        uint32_t member=0;
        // The outer PID's MU is not the extended member's MU (Figure 24).
        // The two unspecified high bits remain unsupported in this profile.
        if(length!=8||!b.read_scalar(&member,4)||!b.read_scalar(&length,4)||(member&0x30000000u))return false;
        p.id=member&0x0fffffffu;p.must_understand=(member&0x40000000u)!=0;
        // This legacy writer never encodes schema MU reliably. Refuse unknown
        // members rather than guessing that an unmarked long ID is optional.
        if(legacy)p.must_understand=true;
        if(member&0x80000000u){
            if(p.must_understand||!skip())return false;
            continue;
        }
    }else{
        p.id=short_id;p.must_understand=mu;
    }
    // Application MEMBER_ID_INVALID is never a member on the wire. Keep
    // the separate implementation-specific non-MU skip policy above.
    if(p.id==0x0fffffffu||length>b.remaining())return false;
    p.end=b.position()+length;
    if(!tx.commit(true))return false;
    out=p;return true;
    }
}
}
