#include "dds/cdr/ValueCodec.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>
using namespace dds::cdr;
using Clock=std::chrono::steady_clock;
static void check(bool b){if(!b)std::abort();}
static void word(std::vector<uint8_t>& out,uint32_t x,unsigned w,Endianness e){for(unsigned i=0;i<w;++i)out.push_back(static_cast<uint8_t>(x>>(8*(e==Endianness::LITTLE?i:w-1-i))));}
int main(){
    std::cout<<"version,endian,policy,bytes,mode,reps,ns\n";
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(auto policy:{StringValidation::Basic,StringValidation::Strict})for(size_t n:{128u,65536u,1048576u,10485760u}){
        std::u16string input(n/2,u'A');for(size_t i=0;i<input.size();i+=2)input[i]=u'\ud55c';
        std::vector<uint8_t> wire;word(wire,static_cast<uint32_t>(n),4,e);for(auto c:input)word(wire,c,2,e);
        auto bad=wire;bad[4]=e==Endianness::LITTLE?0xff:0xfe;bad[5]=e==Endianness::LITTLE?0xfe:0xff;
        std::vector<uint8_t> raw(n);for(size_t i=0;i<n;++i)raw[i]=static_cast<uint8_t>(i%251);
        auto doubled=raw;doubled.insert(doubled.end(),raw.begin(),raw.end());
        const size_t reps=std::max<size_t>(4,std::min<size_t>(10000,1024*1024/n));
        CdrBuffer b(v,e);check(b.set_string_validation(policy));
        for(int mode=0;mode<4;++mode){
            uint64_t elapsed=0;
            if(mode==3)check(b.reset_output()&&b.reserve_output(2*n));
            for(size_t j=0;j<reps;++j){
                if(mode<2){
                    const auto& data=mode==0?wire:bad;
                    check(b.borrow_input(data.data(),data.size()));
                    std::u16string out;
                    const auto start=Clock::now();const bool ok=ValueCodec::read_wstring(b,out,input.size());
                    elapsed+=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
                    check(mode==0?ok&&out==input&&b.remaining()==0:!ok&&out.empty()&&b.position()==0);
                }else{
                    if(mode==2)check(b.release_storage());
                    check(b.load(raw.data(),raw.size())&&b.seek(n));
                    const auto start=Clock::now();const bool ok=b.write_bytes(b.bytes().data(),n);
                    elapsed+=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();
                    check(ok&&b.bytes()==doubled&&b.position()==2*n);
                }
            }
            std::cout<<int(v)<<','<<int(e)<<','<<int(policy)<<','<<n<<','<<mode<<','<<reps<<','<<double(elapsed)/reps<<'\n';
        }
    }
}
