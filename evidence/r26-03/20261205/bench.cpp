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
 for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto e:{Endianness::LITTLE,Endianness::BIG})for(size_t n:{128u,65536u,1048576u,10485760u}){
  size_t reps=std::max<size_t>(4,std::min<size_t>(10000,2*1024*1024/n));
  std::u16string in(n/2,u'B');for(size_t i=0;i<in.size();i+=2)in[i]=u'\ud55c';
  for(int pattern=0;pattern<2;++pattern){
   if(pattern)for(size_t i=7;i+1<in.size();i+=32){in[i]=0xd83d;in[i+1]=0xde00;}
   std::vector<uint8_t> golden;golden.reserve(n+4);word(golden,static_cast<uint32_t>(n),4,e);for(auto c:in)word(golden,c,2,e);
   for(auto p:{StringValidation::Basic,StringValidation::Strict}){
    CdrBuffer b(v,e),w(v,e);check(b.set_string_validation(p)&&w.set_string_validation(p));std::u16string out;
    auto run=[&](int mode){if(mode==0){check(w.load(nullptr,0)&&ValueCodec::write_wstring(w,in,in.size()));sink=w.position();}else{if(mode==1)std::u16string{}.swap(out);else if(mode==3)out.clear();check(b.borrow_input(golden.data(),golden.size())&&ValueCodec::read_wstring(b,out,in.size())&&b.remaining()==0);sink=out.size();}};
    for(int mode=0;mode<4;++mode){run(mode);if(mode==0)check(w.bytes()==golden);else check(out==in);auto start=Clock::now();for(size_t j=0;j<reps;++j)run(mode);double ns=std::chrono::duration<double,std::nano>(Clock::now()-start).count()/reps;if(mode==0)check(w.bytes()==golden);else check(out==in);std::cout<<int(v)<<','<<int(e)<<','<<int(p)<<','<<n<<','<<pattern<<','<<mode<<','<<reps<<','<<ns<<'\n';}
   }
  }
  // Independent width-2 array golden bytes and roundtrip (unaligned IO).
  std::vector<uint8_t> src(n+1),out(n+1),golden;golden.reserve(n);
  const uint16_t one=1;bool reverse=(*reinterpret_cast<const uint8_t*>(&one)==1)!=(e==Endianness::LITTLE);
  for(size_t i=0;i<src.size();++i)src[i]=static_cast<uint8_t>(i%251);
  for(size_t i=0;i<n;i+=2){golden.push_back(src[1+i+reverse]);golden.push_back(src[2+i-reverse]);}
  CdrBuffer b(v,e),w(v,e);check(w.reserve_output(n));
  for(int mode=0;mode<2;++mode){auto run=[&](){if(!mode){check(w.load(nullptr,0)&&w.write_array(src.data()+1,n/2,2));sink=w.position();}else{check(b.borrow_input(golden.data(),n)&&b.read_array(out.data()+1,n/2,2)&&b.remaining()==0);sink=out.back();}};run();auto start=Clock::now();for(size_t j=0;j<reps;++j)run();double ns=std::chrono::duration<double,std::nano>(Clock::now()-start).count()/reps;if(!mode)check(w.bytes()==golden);else check(std::equal(src.begin()+1,src.end(),out.begin()+1));std::cout<<int(v)<<','<<int(e)<<",0,"<<n<<",2,"<<mode<<','<<reps<<','<<ns<<'\n';}
 }
}
