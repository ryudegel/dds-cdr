#include "dds/cdr/ValueCodec.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <vector>
using namespace dds::cdr;
using Clock=std::chrono::steady_clock;
static void check(bool b){if(!b)std::abort();}
static volatile size_t sink=0;
static void word(std::vector<uint8_t>& b,uint32_t x,size_t w,Endianness e){for(size_t j=0;j<w;++j)b.push_back(static_cast<uint8_t>(x>>(8*(e==Endianness::LITTLE?j:w-j-1))));}
int main(){
 std::cout<<"version,endian,policy,fixture,bytes,mode,reps,ns\n";
 for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto e:{Endianness::LITTLE,Endianness::BIG})for(auto p:{StringValidation::Basic,StringValidation::Strict})for(int fixture=0;fixture<4;++fixture)for(size_t n:{128u,65536u,1048576u,10485760u}){
  const std::string patterns[]={"ABCDEFGHIJKLMNOPQRSTUVWXYZ",u8"한글테스트자료",u8"한A글B",u8"DDS 데이터 수신 상태 정상 / Sensor data valid. "};
  const auto& pat=patterns[fixture];std::string input;input.reserve(n);while(n-input.size()>=pat.size())input+=pat;input.append(n-input.size(),'A');
  std::vector<uint8_t> golden;golden.reserve(n+4);word(golden,static_cast<uint32_t>(n+1),4,e);golden.insert(golden.end(),input.begin(),input.end());golden.push_back(0);
  CdrBuffer b(v,e);check(b.set_string_validation(p));check(ValueCodec::write_string(b,input,input.size())&&b.bytes()==golden);check(b.load(golden.data(),golden.size()));check(b.set_string_validation(p));check(b.configure_decode_budgets(std::numeric_limits<size_t>::max(),std::numeric_limits<size_t>::max(),128));
  std::string out;
  auto put=[&](){CdrBuffer x(v,e);check(x.set_string_validation(p)&&ValueCodec::write_string(x,input,input.size()));sink=x.position();};
  auto get=[&](bool fresh){if(fresh)std::string{}.swap(out);check(b.seek(0)&&ValueCodec::read_string(b,out,input.size())&&b.remaining()==0);sink=out.size();};
  const size_t reps=std::max<size_t>(4,std::min<size_t>(10000,512*1024/n));
  for(int mode=0;mode<3;++mode){if(mode==0)put();else{get(mode==1);check(out==input);}
    auto start=Clock::now();for(size_t j=0;j<reps;++j){if(mode==0)put();else get(mode==1);}
    const double ns=std::chrono::duration<double,std::nano>(Clock::now()-start).count()/reps;
    if(mode!=0)check(out==input);
    std::cout<<int(v)<<','<<int(e)<<','<<int(p)<<','<<fixture<<','<<n<<','<<mode<<','<<reps<<','<<ns<<'\n';
  }
 }
}
