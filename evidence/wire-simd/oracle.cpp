#include <dds/cdr/detail/UnicodeValidation.h>
#include <random>
#include <vector>
#include <iostream>
#include <chrono>
using namespace dds::cdr::detail;
int main(){std::mt19937 r(42); for(int k=0;k<1000000;++k){size_t n=r()%129; bool le=k%2; std::vector<uint8_t> b(2*n+1); auto p=b.data()+1; for(size_t i=0;i<n;++i){unsigned u=(k%3==0)?r()%65536:(k%3==1?0xac00+r()%11172:65+r()%26); if(k%7==0&&i==n/2)u=0xd800+r()%2048; p[2*i+!le]=u&255;p[2*i+le]=u>>8;} auto unit=[&](size_t i){return char16_t(le?p[2*i]|(p[2*i+1]<<8):(p[2*i]<<8)|p[2*i+1]);};if(valid_utf16_wire(p,n,le)!=valid_utf16_units(n,unit))return 1;}std::cout<<"1000000 comparisons passed\n";}
