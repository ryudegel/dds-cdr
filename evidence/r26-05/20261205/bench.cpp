#include "dds/cdr/ValueCodec.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <vector>
#include <string>
#include <cstring>
using namespace dds::cdr;
using Clock=std::chrono::steady_clock;
static void check(bool x){if(!x)std::abort();}
static volatile size_t sink=0;
static void word(std::vector<uint8_t>& b,uint32_t x,size_t n,Endianness e){for(size_t i=0;i<n;++i)b.push_back(static_cast<uint8_t>(x>>(8*(e==Endianness::LITTLE?i:n-1-i))));}
int main(){
 std::cout<<"version,endian,policy,bytes,kind,mode,reps,ns\n";
 const uint16_t one=1;const bool le=*reinterpret_cast<const uint8_t*>(&one)==1;
 for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto e:{Endianness::LITTLE,Endianness::BIG})for(auto p:{StringValidation::Basic,StringValidation::Strict})for(size_t n:{128u,65536u,1048576u,10485760u})for(int k=0;k<4;++k){
  std::string s(n-1,'A');std::u16string w(n/2,u'\ud55c');std::vector<uint8_t> a(n);for(size_t i=0;i<n;++i)a[i]=uint8_t(i%251);
  size_t width=k==3?8:1;std::vector<uint8_t> golden;word(golden,static_cast<uint32_t>(k<2?n:n/width),4,e);
  if(k==0){golden.insert(golden.end(),s.begin(),s.end());golden.push_back(0);}else if(k==1){for(auto c:w)word(golden,c,2,e);}else{if(k==3&&v==CdrVersion::XCDR1)golden.resize(8,0);for(size_t i=0;i<n;i+=width)for(size_t j=0;j<width;++j)golden.push_back(a[i+((le==(e==Endianness::LITTLE))?j:width-1-j)]);}
  CdrBuffer b(v,e);check(b.set_string_validation(p));auto put=[&](){return k==0?ValueCodec::write_string(b,s,s.size()):k==1?ValueCodec::write_wstring(b,w,w.size()):ValueCodec::write_primitive_sequence(b,a.data(),n/width,width,n/width);};
  size_t reps=std::max<size_t>(4,std::min<size_t>(20000,2*1024*1024/n));
  for(int mode=0;mode<2;++mode){auto run=[&](){check(mode==0?b.release_storage():b.reset_output());check(put());sink=b.position();};run();check(b.bytes()==golden);auto st=Clock::now();for(size_t i=0;i<reps;++i)run();double ns=std::chrono::duration<double,std::nano>(Clock::now()-st).count()/reps;check(b.bytes()==golden);std::cout<<int(v)<<','<<int(e)<<','<<int(p)<<','<<n<<','<<k<<','<<mode<<','<<reps<<','<<ns<<'\n';}
 }
}
