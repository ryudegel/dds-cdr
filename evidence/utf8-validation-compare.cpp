#include "UnicodeValidation.h"
#include "baseline.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>
#include <string>
using dds::cdr::detail::valid_utf8_string;
static void check(bool b){if(!b)std::abort();}
static void same(const char* p,size_t n){check(valid_utf8_string(p,n)==baseline::valid_utf8_string(p,n));}
static size_t run(){
 size_t cases=0;
 for(size_t off=0;off<16;++off) for(size_t len=0;len<=80;++len){
  std::string s(off+len,'A');same(s.data()+off,len);++cases;
  for(size_t i=0;i<len;++i)for(unsigned b=0;b<256;++b){s[off+i]=static_cast<char>(b);same(s.data()+off,len);++cases;s[off+i]='A';}
 }
 const std::vector<std::string> seq={"\xc2\x80","\xdf\xbf","\xe0\xa0\x80","\xed\x9f\xbf","\xf0\x90\x80\x80","\xf4\x8f\xbf\xbf","\xe0\x9f\xbf","\xed\xa0\x80","\xf0\x8f\xbf\xbf","\xf4\x90\x80\x80","\xc2","\xf0\x90\x80"};
 for(size_t off=0;off<16;++off)for(size_t i=0;i<32;++i)for(auto& q:seq){std::string s(off+i,'A');s+=q;s+=std::string(16,'B');for(size_t len=i;len<=s.size()-off;++len){same(s.data()+off,len);++cases;}}
 std::mt19937 rng(123456);for(size_t k=0;k<200000;++k){std::string s(rng()%128,'A');for(size_t i=0;i<s.size();++i)if(rng()%4==0)s[i]=static_cast<char>(rng()%256);same(s.data(),s.size());++cases;}
 for(size_t n:{65535u,65536u,65537u,131072u,1048576u,10485760u}){std::string s(n,'A');same(s.data(),s.size());++cases;for(size_t pos:{size_t(0),size_t(7),size_t(8),n-1}){s[pos]=0;same(s.data(),s.size());++cases;s[pos]='A';}}
 return cases;
}
#if !defined(NO_BENCH)
using Fn=bool(*)(const char*,size_t) noexcept;
static volatile Fn old_fn=baseline::valid_utf8_string, new_fn=valid_utf8_string;
static volatile size_t sink=0;
static double measure(Fn fn,const std::string& s,size_t reps){auto t=std::chrono::steady_clock::now();size_t n=0;for(size_t i=0;i<reps;++i)n+=fn(s.data(),s.size());sink=n;return std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-t).count()/reps;}
static void bench(){for(size_t n:{8u,32u,128u,65536u,1048576u,10485760u})for(bool mixed:{false,true}){std::string s(n,'A');if(mixed)for(size_t i=0;i+3<=n;i+=4){s[i]=char(0xed);s[i+1]=char(0x95);s[i+2]=char(0x9c);}size_t reps=std::max<size_t>(4,8*1024*1024/n);std::vector<double>a,b;for(int k=0;k<9;++k){if(k%2){b.push_back(measure(new_fn,s,reps));a.push_back(measure(old_fn,s,reps));}else{a.push_back(measure(old_fn,s,reps));b.push_back(measure(new_fn,s,reps));}}std::sort(a.begin(),a.end());std::sort(b.begin(),b.end());printf("%zu,%s,%zu,%.3f,%.3f,%.3f\n",n,mixed?"mixed":"ASCII",reps,a[4],b[4],a[4]/b[4]);}}
#endif
int main(){printf("differential cases=%zu PASS\n",run());
#ifndef NO_BENCH
puts("bytes,pattern,reps,old_median_ns,new_median_ns,speedup");bench();
#endif
}
