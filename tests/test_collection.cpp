#include "dds/cdr/CollectionCodec.h"
#include "dds/cdr/ValueCodec.h"
#include <cstdlib>
using namespace dds::cdr;
static void check(bool v){if(!v)std::abort();}
static bool write_element(CdrBuffer& b,size_t,void*){return ValueCodec::write_string(b,"a",1);}
static bool read_element(CdrBuffer& b,size_t,void*){std::string s;return ValueCodec::read_string(b,s,1)&&s=="a";}
static bool write_pair(CdrBuffer& b,size_t i,void*){uint32_t key=static_cast<uint32_t>(i+1);return b.write_scalar(&key,4)&&write_element(b,i,nullptr);}
static bool read_pair(CdrBuffer& b,size_t i,void*){uint32_t key=0;return b.read_scalar(&key,4)&&key==i+1&&read_element(b,i,nullptr);}
int main(){
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(auto k:{CollectionKind::ARRAY,CollectionKind::SEQUENCE,CollectionKind::MAP}){
        CdrBuffer b(v,e);
        const bool map=k==CollectionKind::MAP, del=v==CdrVersion::XCDR2, le=e==Endianness::LITTLE;
        std::vector<uint8_t> g;
        auto u32=[&](uint8_t x){if(le)g.insert(g.end(),{x,0,0,0});else g.insert(g.end(),{0,0,0,x});};
        if(del)u32(static_cast<uint8_t>(map?10:k==CollectionKind::ARRAY?6:10));
        if(k!=CollectionKind::ARRAY&&!(del&&map))u32(1);
        if(map)u32(1);
        u32(2);g.insert(g.end(),{97,0});
        check(CollectionCodec::write(b,k,false,1,4,map?write_pair:write_element,nullptr));
        check(b.bytes()==g);check(b.load(g.data(),g.size()));
        size_t n=0;check(CollectionCodec::read(b,k,false,1,4,map?read_pair:read_element,nullptr,n)&&n==1&&b.remaining()==0);
        check(b.load(g.data(),g.size()-1));check(!CollectionCodec::read(b,k,false,1,4,map?read_pair:read_element,nullptr,n));
    }
}
