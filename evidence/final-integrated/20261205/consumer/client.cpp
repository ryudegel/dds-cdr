#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
extern "C" bool cdr_probe(const uint8_t*,size_t,uint8_t*,size_t) noexcept;
int main(){
    const uint8_t in[]={0x78,0x56,0x34,0x12};uint8_t out[]={0x11,0x22,0x33,0x44};const uint8_t old[]={0x11,0x22,0x33,0x44};
    if(cdr_probe(in,3,out,4)||std::memcmp(out,old,4))std::abort();
    if(cdr_probe(in,4,out,3)||std::memcmp(out,old,4))std::abort();
    if(!cdr_probe(in,4,out,4)||std::memcmp(out,in,4))std::abort();
}
