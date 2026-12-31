#include "dds/cdr/ValueCodec.h"
#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <string>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}

template<class S,class Write,class Read>
static double sample(S pattern,std::size_t bytes,unsigned flags,Write encode,Read decode){
    S src,dst;
    const auto units=bytes/sizeof(typename S::value_type);
    while(src.size()+pattern.size()<=units)src+=pattern;
    src.resize(units,'a');
    const auto version=flags&8?CdrVersion::XCDR1:CdrVersion::XCDR2;
    const auto order=flags&4?Endianness::BIG:Endianness::LITTLE;
    CdrBuffer w(version,order),r(version,order);
    const auto policy=flags&2?StringValidation::Strict:StringValidation::Basic;
    check(w.set_string_validation(policy)&&r.set_string_validation(policy));
    auto write=[&]{check(w.reset_output()&&encode(w,src,units));};
    write();
    const auto wire=w.bytes();
    auto read=[&]{check(r.borrow_input(wire.data(),wire.size())&&decode(r,dst,units)&&!r.remaining());};
    const auto n=std::min(std::size_t{24000},std::size_t{2097152}/bytes);
    for(std::size_t j=0;j<n/10;++j){read();write();}
    check(src==dst&&wire==w.bytes());
    const auto start=std::clock();
    if(flags&1)for(std::size_t j=0;j<n;++j)write();
    else for(std::size_t j=0;j<n;++j)read();
    const auto end=std::clock();
    check(src==dst&&wire==w.bytes());
    return (end-start)*(1.e9/CLOCKS_PER_SEC)/n;
}
extern "C" double strings(unsigned width,unsigned bytes,unsigned flags){
    if(width==1)return sample(std::string(flags&16?"A":u8"A한ñ🚀"),bytes,flags,ValueCodec::write_string,ValueCodec::read_string);
    return sample(std::u16string(flags&16?u"한":u"A한ñ🚀"),bytes,flags,ValueCodec::write_wstring,ValueCodec::read_wstring);
}
