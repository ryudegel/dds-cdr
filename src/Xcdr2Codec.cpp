#include "dds/cdr/Xcdr2Codec.h"
#include <limits>
namespace dds::cdr {
bool Xcdr2Codec::begin_delimited(CdrBuffer& b,size_t& marker){
    if(b.version()!=CdrVersion::XCDR2||b.aliases(&marker,sizeof(marker)))return false;
    const uint32_t zero=0;
    if(!b.write_scalar(&zero,4)) return false;
    marker=b.position()-4; return true;
}
bool Xcdr2Codec::end_delimited(CdrBuffer& b,size_t marker){
    if(b.version()!=CdrVersion::XCDR2)return false;
    if(marker>b.position() || b.position()-marker<4) return false;
    const size_t n=b.position()-marker-4;
    return n<=std::numeric_limits<uint32_t>::max() && b.patch_u32(marker,static_cast<uint32_t>(n));
}
bool Xcdr2Codec::read_delimited(CdrBuffer& b,size_t& end){
    if(b.version()!=CdrVersion::XCDR2||b.aliases(&end,sizeof(end)))return false;
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    size_t result=0;
    if(!read_delimited_body(b,result)||!tx.commit(true))return false;
    end=result;return true;
}
bool Xcdr2Codec::read_delimited_body(CdrBuffer& b,size_t& end){
    uint32_t n=0;
    if(b.version()!=CdrVersion::XCDR2||!b.read_scalar(&n,4)||n>b.remaining())return false;
    end=b.position()+n;return true;
}
bool Xcdr2Codec::write_member_header(CdrBuffer& b,uint32_t id,bool mu,uint8_t lc,uint32_t length){
    if(b.version()!=CdrVersion::XCDR2)return false;
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    return tx.commit([&]()->bool{
    if(id>=0x0fffffffu || lc>7) return false;
    const uint32_t h=(mu?0x80000000u:0u)|(static_cast<uint32_t>(lc)<<28)|id;
    return b.write_scalar(&h,4) && (lc!=4 || b.write_scalar(&length,4));
    }());
}
bool Xcdr2Codec::read_member_header(CdrBuffer& b,MemberHeader& out){
    if(b.version()!=CdrVersion::XCDR2||b.aliases(&out,sizeof(out)))return false;
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    uint32_t h=0;
    if(!b.read_scalar(&h,4)) return false;
    MemberHeader m; m.id=h&0x0fffffffu; m.must_understand=(h>>31)!=0;
    if(m.id==0x0fffffffu)return false;
    m.length_code=static_cast<uint8_t>((h>>28)&7u);
    size_t n=0;
    if(m.length_code<=3) n=size_t(1)<<m.length_code;
    else {
        const size_t p=b.position();
        uint32_t next=0;
        if(!b.read_scalar(&next,4)) return false;
        if(m.length_code==4) n=next;
        else {
            const size_t width=m.length_code==5?1u:m.length_code==6?4u:8u;
            if(next>b.remaining()/width || !b.seek(p)) return false;
            n=4+static_cast<size_t>(next)*width;
        }
    }
    if(n>b.remaining()) return false;
    m.end=b.position()+n;
    if(!tx.commit(true))return false;
    out=m;return true;
}
}
