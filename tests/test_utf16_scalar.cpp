// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/detail/UnicodeValidation.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <random>
#include <string>
#include <vector>
using namespace dds::cdr::detail;
// Independent reference: reconstruct scalar values rather than SIMD lane masks.
static bool reference(const std::u16string& s,bool strict){
    if(s.empty())return true;
    if(s.front()==0xfeff||s.front()==0xfffe||s.back()==0)return false;
    if(!strict)return true;
    for(size_t i=0;i<s.size();){
        uint32_t cp=s[i++];
        if(cp>=0xd800&&cp<=0xdbff){
            if(i==s.size())return false;
            const uint32_t t=s[i++];
            if(t<0xdc00||t>0xdfff)return false;
            cp=0x10000+((cp-0xd800)<<10)+(t-0xdc00);
        }
        if(cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))return false;
    }
    return true;
}
int main(){
    size_t cases=0,checks=0;
    auto compare=[&](const std::u16string& s,size_t offset){
        for(bool strict:{false,true}){
            const bool want=reference(s,strict);
            if(valid_utf16_string(s,strict)!=want)std::abort();
            ++checks;
            for(bool little:{false,true}){
                std::vector<uint8_t> bytes(offset+2*s.size());
                for(size_t i=0;i<s.size();++i){
                    bytes[offset+2*i+!little]=static_cast<uint8_t>(s[i]);
                    bytes[offset+2*i+little]=static_cast<uint8_t>(s[i]>>8);
                }
                const auto* p=bytes.empty()?nullptr:bytes.data()+offset;
                if(valid_utf16_wire(p,s.size(),little,strict)!=want)std::abort();
                ++checks;
            }
        }
        ++cases;
    };
    compare(u"",0);
    for(uint32_t cp=0;cp<=0x10ffff;++cp){
        std::u16string s;
        if(cp<0x10000)s.push_back(static_cast<char16_t>(cp));
        else {const auto x=cp-0x10000;s.push_back(static_cast<char16_t>(0xd800+(x>>10)));s.push_back(static_cast<char16_t>(0xdc00+(x&1023)));}
        compare(s,cp%16);
        // Rotate every scalar through all eight lanes, including the pair split.
        s.insert(0,8+cp%8,u'A');s.append(16,u'\ud55c');compare(s,(cp/8)%16);
    }
    const char16_t values[]={0,1,0x41,0xac00,0xd7ff,0xd800,0xdbff,0xdc00,0xdfff,0xe000,0xfeff,0xfffe,0xffff};
    for(size_t n=0;n<=40;++n)for(size_t pos=0;pos<n;++pos)for(auto a:values)for(auto b:values){
        std::u16string s(n,u'A');s[pos]=a;if(pos+1<n)s[pos+1]=b;compare(s,(pos+n)%16);
    }
    for(size_t n=1;n<=65;++n)for(size_t offset=0;offset<16;++offset)for(size_t pos=0;pos<n;++pos){
        std::u16string s(n,u'\ud55c');s[pos]=0xd800;if(pos+1<n)s[pos+1]=0xdc00;compare(s,offset);
        s[pos]=0xdc00;compare(s,offset);
    }
    std::mt19937 rng(20261205);
    for(size_t k=0;k<200000;++k){
        std::u16string s(rng()%129,u'A');
        for(auto& c:s)c=k%2?values[rng()%13]:static_cast<char16_t>(rng());
        compare(s,rng()%16);
    }
    std::cout<<cases<<" cases, "<<checks<<" comparisons PASS\n";
}
