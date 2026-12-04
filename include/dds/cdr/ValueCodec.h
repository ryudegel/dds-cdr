#pragma once
#include "CdrBuffer.h"
#include <string>
namespace dds::cdr {
class ValueCodec {
public:
    static bool write_bool(CdrBuffer&,bool);
    static bool read_bool(CdrBuffer&,bool&);
    static bool write_wstring(CdrBuffer&,const std::u16string&,size_t bound);
    static bool read_wstring(CdrBuffer&,std::u16string&,size_t bound);
    static bool write_string(CdrBuffer&,const std::string&,size_t bound);
    static bool read_string(CdrBuffer&,std::string&,size_t bound);
    static bool write_primitive_array(CdrBuffer&,const void*,size_t count,size_t width);
    static bool read_primitive_array(CdrBuffer&,void*,size_t count,size_t width);
    static bool write_primitive_sequence(CdrBuffer&,const void*,size_t count,size_t width,size_t bound);
    static bool read_primitive_sequence(CdrBuffer&,std::vector<uint8_t>&,size_t width,size_t bound);
};
}
