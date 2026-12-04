#pragma once
#include "CdrBuffer.h"
namespace dds::cdr {
struct ParameterHeader { uint32_t id=0; bool must_understand=false; bool sentinel=false; size_t end=0; };
class Xcdr1Codec {
public:
    static bool write_parameter_header(CdrBuffer&,uint32_t id,bool mu,uint32_t length);
    static bool write_sentinel(CdrBuffer&);
    // Skip PID_IGNORE and unknown non-MU implementation/OMG-reserved short
    // parameters (or implementation-specific extended members), charging each
    // skipped header to the decode budget. Unknown required extensions fail.
    // Built-in discovery PID=1 and unspecified extended flag bits are not enabled.
    static bool read_parameter_header(CdrBuffer&,ParameterHeader&);
    static bool write_plain_header(CdrBuffer&,Endianness);
    static bool read_plain_header(CdrBuffer&,Endianness&);
    static bool read_plain_header(CdrBuffer&,Endianness&,RtpsOptionsPolicy);
};
}
