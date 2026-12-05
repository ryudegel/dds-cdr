#include "dds/cdr/ValueCodec.h"
#include <cstdlib>
#include <iostream>
#include <new>
#include <limits>
using namespace dds::cdr;
static size_t allocations=0;static bool armed=false;
__attribute__((noinline)) void* operator new(size_t n){if(armed)++allocations;if(auto p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
__attribute__((noinline)) void* operator new[](size_t n){return ::operator new(n);}
__attribute__((noinline)) void operator delete(void* p) noexcept{std::free(p);}
__attribute__((noinline)) void operator delete[](void* p) noexcept{std::free(p);}
__attribute__((noinline)) void operator delete(void* p,size_t) noexcept{std::free(p);}
__attribute__((noinline)) void operator delete[](void* p,size_t) noexcept{std::free(p);}
static void check(bool b){if(!b)std::abort();}
template<class F>size_t count(F f){allocations=0;armed=true;bool ok=f();armed=false;check(ok);return allocations;}
int main(){
 CdrBuffer b(CdrVersion::XCDR2,Endianness::LITTLE);const std::string s(1048576,'a');const std::u16string w(524288,u'한');const std::vector<uint8_t> a(1048576,0x5a);
 std::cout<<"fixture,fresh_write,reused_write,fresh_read,reused_read\n";
 for(int f=0;f<3;++f){check(b.load(nullptr,0));auto put=[&](){return f==0?ValueCodec::write_string(b,s,s.size()):f==1?ValueCodec::write_wstring(b,w,w.size()):ValueCodec::write_primitive_sequence(b,a.data(),a.size(),1,a.size());};
  // Fresh CdrBuffer avoids inherited capacity from an earlier fixture.
  CdrBuffer x(CdrVersion::XCDR2,Endianness::LITTLE);auto put_fresh=[&](){return f==0?ValueCodec::write_string(x,s,s.size()):f==1?ValueCodec::write_wstring(x,w,w.size()):ValueCodec::write_primitive_sequence(x,a.data(),a.size(),1,a.size());};
  size_t fw=count(put_fresh);check(x.load(nullptr,0));size_t rw=count(put_fresh);auto wire=x.bytes();std::string so;std::u16string wo;std::vector<uint8_t> ao;
  auto get=[&](){return f==0?ValueCodec::read_string(b,so,s.size()):f==1?ValueCodec::read_wstring(b,wo,w.size()):ValueCodec::read_primitive_sequence(b,ao,1,a.size());};
  check(b.load(wire.data(),wire.size()));size_t fr=count(get);check(f==0?so==s:f==1?wo==w:ao==a);check(b.load(wire.data(),wire.size()));size_t rr=count(get);check(f==0?so==s:f==1?wo==w:ao==a);std::cout<<f<<','<<fw<<','<<rw<<','<<fr<<','<<rr<<'\n';(void)put;
 }
 const uint8_t malformed_utf8[]={3,0,0,0,0xc0,0x80,0};const uint8_t malformed_utf16[]={2,0,0,0,0x00,0xd8};const uint8_t bom[]={2,0,0,0,0xff,0xfe};
 auto policy=[&](const char* label){std::string str="old";std::u16string wide=u"old";check(b.load(malformed_utf8,sizeof(malformed_utf8)));const bool u8=ValueCodec::read_string(b,str,10);if(!u8)check(str=="old"&&b.position()==0);check(b.load(malformed_utf16,sizeof(malformed_utf16)));const bool u16=ValueCodec::read_wstring(b,wide,10);if(!u16)check(wide==u"old"&&b.position()==0);wide=u"old";check(b.load(bom,sizeof(bom)));const bool mark=ValueCodec::read_wstring(b,wide,10);if(!mark)check(wide==u"old"&&b.position()==0);std::cout<<label<<" malformed_utf8_accepted="<<u8<<" lone_surrogate_accepted="<<u16<<" bom_accepted="<<mark<<'\n';};
#ifdef NEW_ENGINE
 check(b.string_validation()==StringValidation::Basic);policy("Basic");check(b.set_string_validation(StringValidation::Strict));policy("Strict");check(b.configure_decode_budgets(0,4,128));const uint8_t raw[]={5,0,0,0,1,2,3,4,5};check(b.load(raw,sizeof(raw)));std::vector<uint8_t> output{99};check(!ValueCodec::read_primitive_sequence(b,output,1,5)&&b.position()==0&&output==std::vector<uint8_t>{99});check(b.configure_decode_budgets(0,5,128)&&ValueCodec::read_primitive_sequence(b,output,1,5)&&output.size()==5);std::cout<<"budget reject and exact-limit retry PASS\n";
#else
 policy("Legacy");
#endif
}
