#include "dds/cdr/ValueCodec.h"
#include <cstdlib>
#include <new>
#include <iostream>
using namespace dds::cdr;
static size_t allocations=0;static bool armed=false;
#if defined(_MSC_VER)
#define NI __declspec(noinline)
#else
#define NI __attribute__((noinline))
#endif
NI void* operator new(size_t n){if(armed)++allocations;if(auto p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
NI void* operator new[](size_t n){return ::operator new(n);}
NI void operator delete(void* p) noexcept{std::free(p);}
NI void operator delete[](void* p) noexcept{std::free(p);}
NI void operator delete(void* p,size_t) noexcept{std::free(p);}
NI void operator delete[](void* p,size_t) noexcept{std::free(p);}
static void check(bool b){if(!b)std::abort();}
int main(){
    CdrBuffer b(CdrVersion::XCDR2,Endianness::LITTLE);check(b.set_string_validation(StringValidation::Strict));
    constexpr size_t n=65536;std::u16string s(n,u'A');check(ValueCodec::write_wstring(b,s,n));auto raw=b.bytes();raw[4]=0xff;raw[5]=0xfe;
    check(b.borrow_input(raw.data(),raw.size()));std::u16string out;
    allocations=0;armed=true;const bool valid=ValueCodec::read_wstring(b,out,n);armed=false;
    check(!valid&&out.empty()&&b.position()==0);std::cout<<"invalid_wstring allocations="<<allocations<<'\n';
    std::vector<uint8_t> bytes(n,0x51);check(b.release_storage()&&b.load(bytes.data(),bytes.size())&&b.seek(n));
    allocations=0;armed=true;const bool grew=b.write_bytes(b.bytes().data(),n);armed=false;
    check(grew&&b.position()==2*n);std::cout<<"self_append_growth allocations="<<allocations<<'\n';
    check(b.load(bytes.data(),n)&&b.seek(n)&&b.reserve_output(2*n));
    allocations=0;armed=true;const bool reserved=b.write_bytes(b.bytes().data(),n);armed=false;
    check(reserved&&b.position()==2*n);std::cout<<"self_append_reserved allocations="<<allocations<<'\n';
}
