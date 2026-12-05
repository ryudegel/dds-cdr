#include "dds/cdr/ValueCodec.h"
#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <string>
#include <vector>
using namespace dds::cdr;
using Clock=std::chrono::steady_clock;
static void check(bool b){if(!b)std::abort();}
static void word(std::vector<uint8_t>& b,uint64_t x,size_t w,Endianness e){for(size_t j=0;j<w;++j)b.push_back(static_cast<uint8_t>(x>>(8*(e==Endianness::LITTLE?j:w-j-1))));}
int main(int argc,char** argv){
 const int profile=argc>1?std::atoi(argv[1]):0;
#ifndef NEW_ENGINE
 check(profile==0);
#endif
 std::cout<<"version,endian,fixture,bytes,mode,reps,ns\n";
 for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto e:{Endianness::LITTLE,Endianness::BIG})for(int f=0;f<7;++f)for(size_t n:{128u,256u,1024u,4096u,65536u,131072u,1048576u,10485760u}){
  const size_t w=f==0?1:f==1?4:8;
  std::vector<uint8_t> raw;std::string s;std::u16string ws;std::vector<uint8_t> wire;wire.reserve(n+8);
  if(f<3){raw.resize(n);word(wire,n/w,4,e);if(w==8&&v==CdrVersion::XCDR1)wire.resize(8,0);for(size_t j=0;j<n/w;++j){uint64_t x=0x0123456789abcdefULL+j;switch(w){case 1:{uint8_t y=static_cast<uint8_t>(x);std::memcpy(raw.data()+j,&y,1);break;}case 4:{uint32_t y=static_cast<uint32_t>(x);std::memcpy(raw.data()+4*j,&y,4);break;}default:std::memcpy(raw.data()+8*j,&x,8);break;}word(wire,x,w,e);}}
  else if(f<6){const std::string pat=f==3?"ABCDEFGHIJKLMNOPQRSTUVWXYZ":f==4?u8"한글테스트자료":u8"DDS 데이터 수신 상태 정상 / Sensor data valid. ";s.reserve(n);while(n-s.size()>=pat.size())s+=pat;s.append(n-s.size(),'A');word(wire,n+1,4,e);wire.insert(wire.end(),s.begin(),s.end());wire.push_back(0);}
  else {ws.resize(n/2);word(wire,n,4,e);for(size_t j=0;j<ws.size();++j){ws[j]=j%2?u'A':u'한';word(wire,ws[j],2,e);}}
  auto config=[&](CdrBuffer& b){
#ifdef NEW_ENGINE
   check(b.set_string_validation(profile>=3?StringValidation::Strict:StringValidation::Basic));if(profile==2||profile==4)check(b.configure_decode_budgets(std::numeric_limits<size_t>::max(),std::numeric_limits<size_t>::max(),128));
#else
   (void)b;
#endif
  };
  auto put=[&](CdrBuffer& b){return f<3?ValueCodec::write_primitive_sequence(b,raw.data(),n/w,w,n/w):f<6?ValueCodec::write_string(b,s,n):ValueCodec::write_wstring(b,ws,n/2);};
  std::string out;std::u16string wout;std::vector<uint8_t> rout;
  auto get=[&](CdrBuffer& b){return f<3?ValueCodec::read_primitive_sequence(b,rout,w,n/w):f<6?ValueCodec::read_string(b,out,n):ValueCodec::read_wstring(b,wout,n/2);};
  auto good=[&](){return f<3?rout==raw:f<6?out==s:wout==ws;};
  auto fresh=[&](){std::string{}.swap(out);std::u16string{}.swap(wout);std::vector<uint8_t>{}.swap(rout);};
  CdrBuffer b(v,e);config(b);check(put(b)&&b.bytes()==wire);check(b.load(wire.data(),wire.size())&&get(b)&&b.remaining()==0&&good());
  const size_t reps=std::max<size_t>(2,std::min<size_t>(1000,262144/n));
  for(int mode=0;mode<4;++mode){uint64_t elapsed=0;for(size_t j=0;j<reps;++j){
   if(mode==0){CdrBuffer x(v,e);config(x);auto start=Clock::now();const bool ok=put(x);elapsed+=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();check(ok&&x.bytes()==wire);}
   else if(mode==1){check(b.load(nullptr,0));auto start=Clock::now();const bool ok=put(b);elapsed+=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();check(ok&&b.bytes()==wire);}
   else{check(b.load(wire.data(),wire.size()));if(mode==2)fresh();auto start=Clock::now();const bool ok=get(b);elapsed+=std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now()-start).count();check(ok&&b.remaining()==0&&good());}
  }std::cout<<int(v)<<','<<int(e)<<','<<f<<','<<n<<','<<mode<<','<<reps<<','<<double(elapsed)/reps<<'\n';}
 }
}
