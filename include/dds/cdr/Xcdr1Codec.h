#pragma once
#include "CdrBuffer.h"
namespace dds::cdr {
class Xcdr1Codec {
public:
    static bool write_plain_header(CdrBuffer&,Endianness);
    static bool read_plain_header(CdrBuffer&,Endianness&);
};
}
