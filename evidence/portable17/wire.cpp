#include "dds/cdr/ValueCodec.h"
#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}

// Each build writes the same corpus and consumes the entire corpus from another build.
int main(int argc,char** argv){
    check(argc==3);
    const bool writing=std::string(argv[1])=="write";
    std::fstream file(argv[2],std::ios::binary|(writing?std::ios::out:std::ios::in));
    check(file.good());
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(auto policy:{StringValidation::Basic,StringValidation::Strict})
    for(std::size_t n:{0,1,3,7,8,15,16,17,31,32,33,65,1025,8193}){
        CdrBuffer b(v,e);
        check(b.set_string_validation(policy));
        std::string text(n,'x');
        std::u16string wide(n,u'한');
        text+=u8"한글ñ🚀";
        wide+=u"한글ñ🚀";
        std::vector<uint8_t> src(1+16*n),dst(src.size());
        for(std::size_t i=1;i<src.size();++i)src[i]=static_cast<uint8_t>(i*13+17);
        const auto emit=[&]{
            check(ValueCodec::write_string(b,text,text.size()));
            check(ValueCodec::write_wstring(b,wide,wide.size()));
            for(auto w:{2,4,8,16})check(b.write_array(src.data()+1,n,w));
        };
        emit();
        const auto& bytes=b.bytes();
        if(writing){
            file.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
            check(file.good());
        }else{
            std::vector<uint8_t> wire(bytes.size()+1);
            file.read(reinterpret_cast<char*>(wire.data()+1),bytes.size());
            check(file.good()&&b.borrow_input(wire.data()+1,wire.size()-1));
            std::string a;
            std::u16string z;
            check(ValueCodec::read_string(b,a,text.size())&&a==text);
            check(ValueCodec::read_wstring(b,z,wide.size())&&z==wide);
            for(auto w:{2,4,8,16})check(b.read_array(dst.data()+1,n,w)&&
                std::equal(src.begin()+1,src.begin()+1+n*w,dst.begin()+1));
            check(!b.remaining());
        }
    }
    if(!writing)check(file.peek()==std::char_traits<char>::eof());
    file.close();
    check(!file.bad());
}
