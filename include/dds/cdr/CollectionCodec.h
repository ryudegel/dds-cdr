#pragma once
#include "CdrBuffer.h"
namespace dds::cdr {
enum class CollectionKind { ARRAY, SEQUENCE, MAP };
// Callback handles one element (or one key/value pair for MAP).
using ElementCodec=bool (*)(CdrBuffer&,size_t,void*);
class CollectionCodec {
public:
    static bool write(CdrBuffer&,CollectionKind,bool primitive,size_t count,size_t bound,ElementCodec,void*);
    static bool read(CdrBuffer&,CollectionKind,bool primitive,size_t array_count,size_t bound,ElementCodec,void*,size_t& count);
};
}
