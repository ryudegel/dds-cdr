#pragma once
#include "CdrBuffer.h"
namespace dds::cdr {
enum class Encoding : uint8_t { PLAIN, DELIMITED, PARAMETER_LIST };
enum class WireContext : uint8_t { RTPS, XTYPES };
struct Encapsulation {
    CdrVersion version=CdrVersion::XCDR1;
    Endianness endian=Endianness::LITTLE;
    Encoding encoding=Encoding::PLAIN;
};
bool inspect_encapsulation(const uint8_t* data,size_t size,WireContext context,Encapsulation& out);
bool write_encapsulation(CdrBuffer& b,Encoding encoding,WireContext context);
bool read_encapsulation(CdrBuffer& b,WireContext context,Encapsulation& out);
}
