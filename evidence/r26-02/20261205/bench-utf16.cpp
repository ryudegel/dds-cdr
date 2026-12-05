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
static volatile size_t sink=0;
static void word(std::vector<uint8_t>& b,uint32_t x,size_t w,Endianness e){for(size_t j=0;j<w;++j)b.push_back(static_cast<uint8_t>(x>>(8*(e==Endianness::LITTLE?j:w-j-1))));}
int main(){
 std::cout<<"version,endian,policy,bytes,pattern,mode,reps,ns\n";
 for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto e:{Endianness::LITTLE,Endianness::BIG})for(auto p:{StringValidation::Basic,StringValidation::Strict})for(size_t n:{128u,65536u,1048576u,10485760u})for(int pattern=0;pattern<4;++pattern){
  std::u16string input(n/2,u'B');for(size_t i=0;i<input.size();i+=2)input[i]=u'\ud55c';
  if(pattern==1){input[0]=0xd800;input[1]=0xdc00;}
  if(pattern==2){for(size_t i=7;i+1<input.size();i+=32){input[i]=0xd83d;input[i+1]=0xde00;}}
  if(pattern==3){for(size_t i=0;i+1<input.size();i+=2){input[i]=0xd83d;input[i+1]=0xde00;}}
  std::vector<uint8_t> golden;golden.reserve(n+4);word(golden,static_cast<uint32_t>(n),4,e);for(char16_t c:input)word(golden,c,2,e);
  CdrBuffer b(v,e);check(b.set_string_validation(p));check(ValueCodec::write_wstring(b,input,input.size())&&b.bytes()==golden);
  std::u16string out; CdrBuffer x(v,e);check(x.set_string_validation(p));
  auto put=[&](){check(x.load(nullptr,0)&&ValueCodec::write_wstring(x,input,input.size()));sink=x.position();};
  auto get=[&](bool fresh){if(fresh)std::u16string{}.swap(out);check(b.borrow_input(golden.data(),golden.size())&&ValueCodec::read_wstring(b,out,input.size())&&b.remaining()==0);sink=out.size();};
  const size_t reps=std::max<size_t>(3,std::min<size_t>(5000,1024*1024/n));
  for(int mode=0;mode<3;++mode){if(mode==0){put();check(x.bytes()==golden);}else{get(mode==1);check(out==input);}
    auto start=Clock::now();for(size_t j=0;j<reps;++j){if(mode==0)put();else get(mode==1);}
    const double ns=std::chrono::duration<double,std::nano>(Clock::now()-start).count()/reps;
    if(mode==0)check(x.bytes()==golden);else check(out==input);
    std::cout<<int(v)<<','<<int(e)<<','<<int(p)<<','<<n<<','<<pattern<<','<<mode<<','<<reps<<','<<ns<<'\n';
  }
 }
}
