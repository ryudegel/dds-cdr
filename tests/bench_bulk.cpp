#include "dds/cdr/ValueCodec.h"
#include <chrono>
#include <iostream>
#include <cstdlib>
using namespace dds::cdr;
int main(){
    using clock=std::chrono::steady_clock;
    for(size_t n:{size_t(16),size_t(256),size_t(2048),size_t(8192)})
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(bool seq:{false,true}){
        std::vector<uint64_t> a(n,0x123456789abcdef0ULL);
        double elapsed[2]={};
        std::vector<uint8_t> golden;
        for(int mode=0;mode<2;++mode){
            auto start=clock::now();
            for(int r=0;r<200;++r){
                CdrBuffer b(CdrVersion::XCDR2,e);
                bool ok=true;
                if(mode==0){
                    if(seq){uint32_t count=static_cast<uint32_t>(n);ok=b.write_scalar(&count,4);}
                    for(auto x:a)ok=ok&&b.write_scalar(&x,8);
                }else ok=seq?ValueCodec::write_primitive_sequence(b,a.data(),n,8,n):ValueCodec::write_primitive_array(b,a.data(),n,8);
                if(!ok)std::abort();
                if(mode==0&&r==0)golden=b.bytes();
                if(b.bytes()!=golden)std::abort();
            }
            elapsed[mode]=std::chrono::duration<double,std::micro>(clock::now()-start).count()/200;
        }
        std::cout<<"bytes="<<n*8<<" endian="<<(e==Endianness::LITTLE?"LE":"BE")<<" kind="<<(seq?"seq":"array")<<" scalar_us="<<elapsed[0]<<" bulk_us="<<elapsed[1]<<" speedup="<<elapsed[0]/elapsed[1]<<'\n';
    }
}
