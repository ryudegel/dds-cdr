#pragma once
#include "CdrBuffer.h"
namespace dds::cdr {
enum class CollectionKind { ARRAY, SEQUENCE, MAP };
// Applies only to XCDR2 nonprimitive maps. Select explicitly from schema/peer
// configuration; the wire bytes do not reliably identify the profile.
enum class Xcdr2MapProfile { XTYPES_1_3_PRINTED, COUNTED };
// Callback handles one element (or one key/value pair for MAP).
// Counted loops permit zero-byte elements (e.g. empty FINAL aggregates),
// but not backwards cursor movement. Delimited nonprimitive MAP requires
// positive progress. All read iterations charge the configured work budget.
// For ARRAY, bound is an additional caller-supplied work/size cap.
using ElementCodec=bool (*)(CdrBuffer&,size_t,void*);
class CollectionCodec {
public:
    // The caller supplies schema classification: for ARRAY/SEQUENCE,
    // primitive means a primitive element type; for MAP, both key and
    // value must be primitive (e.g. map<string, int32> is false).
    // XCDR2 nonprimitive collections are delimited. Map profile selection
    // affects only nonprimitive XCDR2 maps, never primitive maps.
    static bool write(CdrBuffer&,CollectionKind,bool primitive,size_t count,size_t bound,ElementCodec,void*);
    static bool read(CdrBuffer&,CollectionKind,bool primitive,size_t array_count,size_t bound,ElementCodec,void*,size_t& count);
    // The existing overloads retain the 1.3 printed Rule 15 behavior.
    static bool write(CdrBuffer&,CollectionKind,bool primitive,size_t count,size_t bound,ElementCodec,void*,Xcdr2MapProfile);
    static bool read(CdrBuffer&,CollectionKind,bool primitive,size_t array_count,size_t bound,ElementCodec,void*,size_t& count,Xcdr2MapProfile);
    // Schema-aware work preflight. min_element_bytes is a conservative
    // lower bound on bytes consumed per element/pair, excluding inter-element
    // padding. Zero explicitly permits zero-byte counted elements.
    // Legacy overloads preserve their existing semantics (zero).
    static bool read(CdrBuffer&,CollectionKind,bool primitive,size_t array_count,size_t bound,ElementCodec,void*,size_t& count,Xcdr2MapProfile,size_t min_element_bytes);
};
}
