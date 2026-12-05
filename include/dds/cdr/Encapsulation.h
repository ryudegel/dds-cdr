#pragma once
#include "CdrBuffer.h"
namespace dds::cdr {
enum class Encoding : uint8_t { PLAIN, DELIMITED, PARAMETER_LIST };
// Both contexts here use four-octet sample framing. RTPS uses Table 60
// identifiers and RTPS options; XTYPES uses Table 39 identifiers plus two
// zero option octets (this engine's non-RTPS framing profile). The latter
// is not the standalone two-octet XTypes 1.3 ENC_HEADER operation.
enum class WireContext : uint8_t { RTPS, XTYPES };
// Explicit receive policy only. XTypes non-RTPS options remain strict.
enum class RtpsOptionsPolicy : uint8_t { STRICT, IGNORE_UNASSIGNED };
struct Encapsulation {
    CdrVersion version=CdrVersion::XCDR1;
    Endianness endian=Endianness::LITTLE;
    Encoding encoding=Encoding::PLAIN;
    uint8_t padding=0;
};
// Read-only input; out must not overlap any byte of the supplied sample.
bool inspect_encapsulation(const uint8_t* data,size_t size,WireContext context,Encapsulation& out);
bool inspect_encapsulation(const uint8_t* data,size_t size,WireContext context,Encapsulation& out,RtpsOptionsPolicy policy);
// Sample-start framing; may execute under a write transaction, never inside
// a member-origin scope. The outer transaction snapshots the origin.
bool write_encapsulation(CdrBuffer& b,Encoding encoding,WireContext context);
// RTPS only: append trailing padding and update options after payload encoding.
bool finish_rtps_encapsulation(CdrBuffer& b);
// Read at sample start, outside member/origin scopes and write transactions.
// May run inside a read transaction; cursor/origin/payload boundary roll back.
// out is caller-owned (use staging for atomic publication).
bool read_encapsulation(CdrBuffer& b,WireContext context,Encapsulation& out);
bool read_encapsulation(CdrBuffer& b,WireContext context,Encapsulation& out,RtpsOptionsPolicy policy);
}
