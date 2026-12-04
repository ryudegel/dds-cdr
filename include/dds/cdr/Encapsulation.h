#pragma once
#include "CdrBuffer.h"
namespace dds::cdr {
enum class Encoding : uint8_t { PLAIN, DELIMITED, PARAMETER_LIST };
enum class WireContext : uint8_t { RTPS, XTYPES };
struct Encapsulation {
    CdrVersion version=CdrVersion::XCDR1;
    Endianness endian=Endianness::LITTLE;
    Encoding encoding=Encoding::PLAIN;
    uint8_t padding=0;
};
bool inspect_encapsulation(const uint8_t* data,size_t size,WireContext context,Encapsulation& out);
bool write_encapsulation(CdrBuffer& b,Encoding encoding,WireContext context);
// RTPS only: append trailing padding and update options after payload encoding.
bool finish_rtps_encapsulation(CdrBuffer& b);
bool read_encapsulation(CdrBuffer& b,WireContext context,Encapsulation& out);
}
