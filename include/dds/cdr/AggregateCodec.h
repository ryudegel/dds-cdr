#pragma once
#include "CdrBuffer.h"
namespace dds::cdr {
enum class Extensibility { FINAL, APPENDABLE, MUTABLE };
using BodyCodec=bool (*)(CdrBuffer&,void*);
class AggregateCodec {
public:
    // Mutable bodies own member iteration, unknown-member policy and XCDR1 sentinel.
    static bool write(CdrBuffer&,Extensibility,BodyCodec,void*);
    static bool read(CdrBuffer&,Extensibility,BodyCodec,void*);
    // Discriminator callback selects the active branch in context.
    static bool union_body(CdrBuffer&,BodyCodec discriminator,BodyCodec branch,void*);
    // XCDR2 plain/delimited optional presence, not mutable member omission.
    static bool write_optional(CdrBuffer&,bool present,BodyCodec,void*);
    static bool read_optional(CdrBuffer&,bool& present,BodyCodec,void*);
};
}
