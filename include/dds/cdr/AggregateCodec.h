#pragma once
#include "CdrBuffer.h"
namespace dds::cdr {
enum class Extensibility { FINAL, APPENDABLE, MUTABLE };
using BodyCodec=bool (*)(CdrBuffer&,void*);
enum class MemberResult { HANDLED, UNKNOWN, ERROR };
using MemberReader=MemberResult (*)(CdrBuffer&,uint32_t,void*);
using BranchSelector=bool (*)(CdrBuffer&,void*,BodyCodec&);
class AggregateCodec {
public:
    // Mutable bodies own member iteration, unknown-member policy and XCDR1 sentinel.
    static bool write(CdrBuffer&,Extensibility,BodyCodec,void*);
    static bool read(CdrBuffer&,Extensibility,BodyCodec,void*);
    // Discriminator callback selects the active branch in context.
    static bool union_body(CdrBuffer&,BodyCodec discriminator,BodyCodec branch,void*);
    // XCDR2 plain/delimited optional presence, not mutable member omission.
    static bool read_mutable(CdrBuffer&,MemberReader,void*,const uint32_t* required=nullptr,size_t required_count=0);
    static bool selected_union(CdrBuffer&,BranchSelector,void*);
    static bool read_optional_xcdr1(CdrBuffer&,uint32_t id,bool& present,BodyCodec,void*);
    static bool write_optional_xcdr1(CdrBuffer&,uint32_t id,bool present,uint32_t length,BodyCodec,void*);
    static bool write_optional(CdrBuffer&,bool present,BodyCodec,void*);
    static bool read_optional(CdrBuffer&,bool& present,BodyCodec,void*);
};
}
