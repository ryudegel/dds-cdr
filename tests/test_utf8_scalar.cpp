// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/detail/UnicodeValidation.h"
#include <cstdlib>
#include <algorithm>
#include <vector>
#include <iostream>
#include <random>
#include <string>
using dds::cdr::detail::valid_utf8_string;
static void check(bool b){if(!b)std::abort();}
// Independent scalar-value oracle: reconstruct code points and check their
// minimum value for the encoded width rather than comparing lead/tail pairs.
static bool reference(const char* p,size_t n){
    size_t i=0;
    while(i<n){
        const auto a=static_cast<unsigned char>(p[i++]);
        uint32_t cp=0,min=0;unsigned tail=0;
        if(a<128){cp=a;}
        else if((a&0xe0)==0xc0){cp=a&31;min=0x80;tail=1;}
        else if((a&0xf0)==0xe0){cp=a&15;min=0x800;tail=2;}
        else if((a&0xf8)==0xf0){cp=a&7;min=0x10000;tail=3;}
        else return false;
        if(tail>n-i)return false;
        for(unsigned j=0;j<tail;++j){const auto c=static_cast<unsigned char>(p[i++]);if((c&0xc0)!=0x80)return false;cp=(cp<<6)|(c&63);}
        if(!cp||cp<min||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))return false;
    }
    return true;
}
static std::string encode(uint32_t cp,unsigned width){
    std::string s(width,'\0');
    for(unsigned j=width;j>1;--j){s[j-1]=static_cast<char>(0x80|(cp&63));cp>>=6;}
    const unsigned prefix[]={0,0,0xc0,0xe0,0xf0};
    s[0]=static_cast<char>(prefix[width]|cp);return s;
}
int main(){
    size_t cases=0;
    auto compare=[&](const char* p,size_t n){check(valid_utf8_string(p,n)==reference(p,n));++cases;};
    for(uint32_t cp=0;cp<=0x10ffff;++cp){
        const unsigned w=cp<0x80?1:cp<0x800?2:cp<0x10000?3:4;
        const auto s=encode(cp,w);const bool expected=cp!=0&&!(cp>=0xd800&&cp<=0xdfff);
        check(valid_utf8_string(s.data(),s.size())==expected);++cases;
        const std::string prefix=std::string(33,'A')+s+"B";compare(prefix.data(),prefix.size());
        for(unsigned k=w+1;k<=4;++k){const auto overlong=encode(cp,k);check(!valid_utf8_string(overlong.data(),overlong.size()));++cases;}
    }
    for(unsigned a=0;a<256;++a)for(unsigned b=0;b<256;++b){const char p[]={static_cast<char>(a),static_cast<char>(b)};compare(p,1);compare(p,2);}
    std::mt19937 rng(20261205);
    for(unsigned k=0;k<200000;++k){
        const size_t offset=rng()%16,n=rng()%129;
        std::string s(offset+n,'A');
        for(size_t j=offset;j<s.size();++j)if(rng()%4==0)s[j]=static_cast<char>(rng()%256);
        compare(s.data()+offset,n);
    }
    for(size_t offset=0;offset<16;++offset)for(size_t n:{31u,32u,33u,63u,64u,65u,131073u}){
        std::string s(offset+n,'A');compare(s.data()+offset,n);
        for(size_t j=0;j<16;++j){s[offset+j]=char(0xed);s[offset+j+1]=char(0x95);s[offset+j+2]=char(0x9c);compare(s.data()+offset,n);s[offset+j+2]=char(0xff);compare(s.data()+offset,n);s.replace(offset+j,3,"AAA");}
        s.back()=char(0xf4);compare(s.data()+offset,n);
    }
    // Force all scalars across a SIMD block boundary, including restricted leads.
    for(uint32_t cp=0;cp<=0x10ffff;++cp){
        const unsigned w=cp<0x80?1:cp<0x800?2:cp<0x10000?3:4;
        const std::string s=std::string(15,'A')+encode(cp,w)+std::string(33,'B');compare(s.data(),s.size());
    }
    for(size_t pos:{13u,14u,15u,16u,17u,29u,30u,31u,32u})
    for(unsigned a=0;a<256;++a)for(unsigned b=0;b<256;++b){
        std::string s(49,'A');s[pos]=char(a);s[pos+1]=char(b);compare(s.data(),s.size());
    }
    // Exact-size, unaligned allocations expose a SIMD read past the input.
    for(unsigned k=0;k<200000;++k){
        std::string s;const unsigned n=rng()%96;
        for(unsigned j=0;j<n;++j){uint32_t cp;switch(rng()%4){case 0:cp=1+rng()%127;break;case 1:cp=0x80+rng()%0x780;break;case 2:cp=0xac00+rng()%11172;break;default:cp=0x10000+rng()%0x100000;}
            s+=encode(cp,cp<128?1:cp<2048?2:cp<65536?3:4);}
        const auto exact=[&](){const size_t off=k%16;std::vector<char> b(off+s.size());std::copy(s.begin(),s.end(),b.begin()+off);compare(b.empty()?nullptr:b.data()+off,s.size());};
        exact();if(!s.empty()){s[rng()%s.size()]=char(rng()%256);exact();s.resize(rng()%(s.size()+1));exact();}
    }
    std::cout<<"UTF8 scalar oracle cases="<<cases<<" PASS\n";
}
