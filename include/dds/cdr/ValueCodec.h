#pragma once
#include "CdrBuffer.h"
#include <string>
#include <array>
namespace dds::cdr {
class ValueCodec {
public:
    // Canonical IEEE binary128 bits, most significant byte first.
    using Float128=std::array<uint8_t,16>;
    using AliasBody=bool (*)(CdrBuffer&,void*);
    static bool write_float128(CdrBuffer&,const Float128&);
    static bool read_float128(CdrBuffer&,Float128&);
    // Arrays of canonical MSB-first IEEE binary128 values; no length prefix.
    // Same alignment and alias/bounds contract as the primitive array engine.
    static bool write_float128_array(CdrBuffer&,const Float128*,size_t count);
    static bool read_float128_array(CdrBuffer&,Float128*,size_t count);
    static bool write_enum(CdrBuffer&,int32_t,unsigned bit_bound);
    static bool read_enum(CdrBuffer&,int32_t&,unsigned bit_bound);
    // Encode rejects out-of-bound API values; decode ignores unused wire bits.
    static bool write_bitmask(CdrBuffer&,uint64_t,unsigned bit_bound);
    static bool read_bitmask(CdrBuffer&,uint64_t&,unsigned bit_bound);
    static bool write_alias(CdrBuffer&,AliasBody,void*);
    static bool read_alias(CdrBuffer&,AliasBody,void*);
    static bool write_bool(CdrBuffer&,bool);
    static bool read_bool(CdrBuffer&,bool&);
    // Standard string codecs expect valid UTF-8/UTF-16; Basic assumes it, Strict checks it.
    // Adapters receiving untrusted input must select Strict before decoding. Narrow bound is
    // bytes, wide bound is UTF-16 code units (adapter owns IDL bound policy).
    // Wide strings reject leading FEFF/FFFE and trailing NUL as wire markers;
    // interior NUL/FEFF are data. Narrow strings reject embedded NUL.
    static bool write_wstring(CdrBuffer&,const std::u16string&,size_t bound);
    static bool read_wstring(CdrBuffer&,std::u16string&,size_t bound);
    static bool write_string(CdrBuffer&,const std::string&,size_t bound);
    static bool read_string(CdrBuffer&,std::string&,size_t bound);
    // Explicit legacy XCDR1/Classic CDR octet-string compatibility.
    // Byte bound, required final NUL, no embedded NUL; no transcoding.
    // Not an OMG XTypes UTF-8 codec. XCDR2 rejects this opt-in.
    // Basic standard strings still require valid UTF-8 by caller contract.
    static bool write_raw_string(CdrBuffer&,const std::string&,size_t bound);
    static bool read_raw_string(CdrBuffer&,std::string&,size_t bound);
    // Raw primitive array/sequence elements are host-endian byte representations,
    // including width=16. Use the typed Float128 APIs for canonical MSB-first bits.
    static bool write_primitive_array(CdrBuffer&,const void*,size_t count,size_t width);
    static bool read_primitive_array(CdrBuffer&,void*,size_t count,size_t width);
    static bool write_primitive_sequence(CdrBuffer&,const void*,size_t count,size_t width,size_t bound);
    // Reuse destination capacity after complete validation; growth is staged.
    // Failure leaves destination unchanged. Outer transaction rollback does not
    // undo publication to caller-owned output; use decode_atomic staging.
    static bool read_primitive_sequence(CdrBuffer&,std::vector<uint8_t>&,size_t width,size_t bound);
private:
    static bool write_string_impl(CdrBuffer&,const std::string&,size_t,bool utf8);
    static bool read_string_impl(CdrBuffer&,std::string&,size_t,bool utf8);
};
}
