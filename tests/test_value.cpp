#include "dds/cdr/ValueCodec.h"
#include <cstdlib>
#include <cstring>
using namespace dds::cdr;
static void check(bool b){if(!b)std::abort();}
int main(){
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        CdrBuffer b(v,e);
        const bool le=e==Endianness::LITTLE;
        const uint64_t a[]={1,2};
        check(ValueCodec::write_primitive_sequence(b,a,2,8,2));
        std::vector<uint8_t> g=le?std::vector<uint8_t>{2,0,0,0}:std::vector<uint8_t>{0,0,0,2};
        if(v==CdrVersion::XCDR1)g.insert(g.end(),4,0);
        for(uint8_t x:{uint8_t(1),uint8_t(2)}){
            if(le){g.push_back(x);g.insert(g.end(),7,0);}
            else{g.insert(g.end(),7,0);g.push_back(x);}
        }
        check(b.bytes()==g);check(b.load(g.data(),g.size()));
        std::vector<uint8_t> out;
        check(ValueCodec::read_primitive_sequence(b,out,8,2)&&out.size()==sizeof(a)&&std::memcmp(out.data(),a,sizeof(a))==0);
        check(b.load(g.data(),g.size()-1));check(!ValueCodec::read_primitive_sequence(b,out,8,2));
        CdrBuffer arr(v,e);
        check(ValueCodec::write_primitive_array(arr,a,2,8));
        check(arr.bytes()==std::vector<uint8_t>(g.end()-16,g.end()));
        check(arr.load(arr.bytes().data(),arr.bytes().size()));
        uint64_t dest[2]={};check(ValueCodec::read_primitive_array(arr,dest,2,8)&&dest[0]==1&&dest[1]==2);
        CdrBuffer str(v,e);
        check(ValueCodec::write_string(str,"abc",3));
        const std::vector<uint8_t> sg=le?std::vector<uint8_t>{4,0,0,0,97,98,99,0}:std::vector<uint8_t>{0,0,0,4,97,98,99,0};
        check(str.bytes()==sg);check(str.load(sg.data(),sg.size()));
        std::string s;check(ValueCodec::read_string(str,s,3)&&s=="abc");
        auto bad=sg;bad.back()=1;check(str.load(bad.data(),bad.size()));check(!ValueCodec::read_string(str,s,3)&&s=="abc");
        check(!ValueCodec::write_string(str,"abcd",3));
        CdrBuffer flag(v,e);check(ValueCodec::write_bool(flag,true));check(flag.bytes()==std::vector<uint8_t>{1});
        const uint8_t invalid=2;check(flag.load(&invalid,1));bool value=true;check(!ValueCodec::read_bool(flag,value)&&value);
    }
}
