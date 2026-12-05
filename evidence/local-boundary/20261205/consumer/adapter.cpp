#include "dds/cdr/ValueCodec.h"
#include <cstddef>
#include <cstdint>
#include <cstring>
// Diagnostic consumer-owned C ABI, not the actual DSS adapter.
extern "C" __attribute__((visibility("default"))) bool cdr_probe(const uint8_t* p,size_t n,uint8_t* out,size_t capacity) noexcept {
    using namespace dds::cdr;
    try {
        CdrBuffer b(CdrVersion::XCDR2,Endianness::LITTLE);
        if(!b.borrow_input(p,n))return false;
        uint32_t v=0;
        if(!b.read_scalar(&v,sizeof(v))||b.remaining())return false;
        if(!out||capacity<4||!b.reset_output()||!b.write_scalar(&v,sizeof(v)))return false;
        std::memcpy(out,b.bytes().data(),4);
        return true;
    } catch(...) {return false;}
}
