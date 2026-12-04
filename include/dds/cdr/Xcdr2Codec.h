#pragma once
#include "CdrBuffer.h"
namespace dds::cdr {
struct MemberHeader { uint32_t id=0; bool must_understand=false; uint8_t length_code=0; size_t end=0; };
class Xcdr2Codec {
public:
    static bool begin_delimited(CdrBuffer&,size_t& marker);
    static bool end_delimited(CdrBuffer&,size_t marker);
    static bool read_delimited(CdrBuffer&,size_t& end);
    static bool write_member_header(CdrBuffer&,uint32_t id,bool must_understand,uint8_t lc,uint32_t length=0);
    static bool read_member_header(CdrBuffer&,MemberHeader&);
private:
    friend class AggregateCodec;
    friend class CollectionCodec;
    // Caller owns the active read transaction and must roll back on failure.
    // Used only for an internal DHEADER, not a nested schema operation.
    static bool read_delimited_body(CdrBuffer&,size_t& end);
};
}
