#include <dds/cdr/CdrBuffer.h>
#include <vector>
#include <chrono>
#include <iomanip>
#include <algorithm>
#include <cstdio>
#include <stdexcept>
using namespace dds::cdr;
void require(bool ok){if(!ok)throw std::runtime_error("validation error");}
#include <ctime>
extern "C" double measure(std::size_t width, std::size_t count, bool writer){
        const auto len=width*(count?count:1);
        std::vector<uint8_t> in(len+1),exp(len),result(len+1);
        uint16_t little=1;
        for(std::size_t i=0;i<len;i++){
            in[i+1]=static_cast<uint8_t>(i*127+53);
            exp[i^ (width-1)]=in[i+1];
        }
        CdrBuffer b(CdrVersion::XCDR2,*reinterpret_cast<uint8_t*>(&little)?Endianness::BIG:Endianness::LITTLE);
        auto write=[&]{require(b.reset_output() && (count ? b.write_array(in.data()+1,count,width):b.write_scalar(in.data()+1,width)));};
        auto read=[&]{require(b.seek(0) && (count ? b.read_array(result.data()+1,count,width):b.read_scalar(result.data()+1,width)));};
        write();
        require(exp==b.bytes());
        read();
        require(in==result);

        const auto rep=std::min<size_t>(60000,8192000/len);
        for(size_t k=0;k<rep/8+1;k++) {write();read();}
        auto t0=std::clock();
        if(writer) for(size_t k=0;k<rep;k++)write();
        else for(size_t k=0;k<rep;k++)read();
        auto t1=std::clock();
        require(exp==b.bytes() && result==in);
        return (t1-t0)*(1.0e9/CLOCKS_PER_SEC)/rep;
}
