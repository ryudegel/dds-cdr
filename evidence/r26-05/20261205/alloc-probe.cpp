#include "dds/cdr/ValueCodec.h"
#include <cstdlib>
#include <iostream>
#include <new>
using namespace dds::cdr;
static bool armed=false;static size_t calls=0;
void* operator new(size_t n){if(armed)++calls;if(auto p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void* operator new[](size_t n){return ::operator new(n);}
void operator delete(void* p) noexcept{std::free(p);}void operator delete[](void* p) noexcept{std::free(p);}
void operator delete(void* p,size_t) noexcept{std::free(p);}void operator delete[](void* p,size_t) noexcept{std::free(p);}
int main(){
 const std::string s(65535,'A');const std::u16string w(32768,u'\ud55c');const std::vector<uint8_t> a(65536,0x42);
 for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto e:{Endianness::LITTLE,Endianness::BIG})for(auto p:{StringValidation::Basic,StringValidation::Strict})for(int k=0;k<4;++k){CdrBuffer b(v,e);if(!b.set_string_validation(p))return 1;calls=0;armed=true;bool ok=k==0?ValueCodec::write_string(b,s,s.size()):k==1?ValueCodec::write_wstring(b,w,w.size()):ValueCodec::write_primitive_sequence(b,a.data(),k==2?a.size():a.size()/8,k==2?1:8,a.size());armed=false;if(!ok)return 2;std::cout<<int(v)<<','<<int(e)<<','<<int(p)<<','<<k<<','<<calls<<'\n';}
}
