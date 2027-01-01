// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/ValueCodec.h"
#include <chrono>
#include <iostream>
#include <cstdlib>
using namespace dds::cdr;
int main(){
    using clock=std::chrono::steady_clock;
    for(size_t n:{size_t(16),size_t(256),size_t(2048),size_t(8192)})
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(bool seq:{false,true}){
        std::vector<uint64_t> a(n,0x123456789abcdef0ULL);
        double elapsed[2]={};
        std::vector<uint8_t> golden;
        for(int mode=0;mode<2;++mode){
            auto start=clock::now();
            for(int r=0;r<200;++r){
                CdrBuffer b(CdrVersion::XCDR2,e);
                bool ok=true;
                if(mode==0){
                    if(seq){uint32_t count=static_cast<uint32_t>(n);ok=b.write_scalar(&count,4);}
                    for(auto x:a)ok=ok&&b.write_scalar(&x,8);
                }else ok=seq?ValueCodec::write_primitive_sequence(b,a.data(),n,8,n):ValueCodec::write_primitive_array(b,a.data(),n,8);
                if(!ok)std::abort();
                if(mode==0&&r==0)golden=b.bytes();
                if(b.bytes()!=golden)std::abort();
            }
            elapsed[mode]=std::chrono::duration<double,std::micro>(clock::now()-start).count()/200;
        }
        double decode[2]={};
        std::vector<uint64_t> dest(n);
        CdrBuffer reader(CdrVersion::XCDR2,e);
        if(!reader.load(golden.data(),golden.size()))std::abort();
        for(int mode=0;mode<2;++mode){
            auto start=clock::now();
            for(int r=0;r<200;++r){
                if(!reader.seek(0))std::abort();
                uint32_t count=static_cast<uint32_t>(n);
                if(seq&&(!reader.read_scalar(&count,4)||count!=n))std::abort();
                if(mode==0){for(auto& x:dest)if(!reader.read_scalar(&x,8))std::abort();}
                else if(!reader.read_array(dest.data(),n,8))std::abort();
                if(dest!=a)std::abort();
            }
            decode[mode]=std::chrono::duration<double,std::micro>(clock::now()-start).count()/200;
        }
        std::cout<<"decode bytes="<<n*8<<" endian="<<(e==Endianness::LITTLE?"LE":"BE")<<" kind="<<(seq?"seq":"array")<<" scalar_us="<<decode[0]<<" bulk_us="<<decode[1]<<" speedup="<<decode[0]/decode[1]<<'\n';
        std::cout<<"bytes="<<n*8<<" endian="<<(e==Endianness::LITTLE?"LE":"BE")<<" kind="<<(seq?"seq":"array")<<" scalar_us="<<elapsed[0]<<" bulk_us="<<elapsed[1]<<" speedup="<<elapsed[0]/elapsed[1]<<'\n';
    }
    for(size_t n:{size_t(1),size_t(256),size_t(8192)}){
        std::vector<uint64_t> a(n,7);
        double us[2]={};
        for(int mode=0;mode<2;++mode){
            auto start=clock::now();
            for(int i=0;i<2000;++i){
                CdrBuffer b(CdrVersion::XCDR2,Endianness::LITTLE);
                if(mode){CdrBuffer::WriteTransaction tx(b);if(!tx.valid()||!tx.commit(b.write_array(a.data(),n,8)))std::abort();}
                else if(!b.write_array(a.data(),n,8))std::abort();
                if(b.bytes().size()!=n*8)std::abort();
            }
            us[mode]=std::chrono::duration<double,std::micro>(clock::now()-start).count()/2000;
        }
        std::cout<<"transaction bytes="<<n*8<<" baseline_us="<<us[0]<<" guarded_us="<<us[1]<<" ratio="<<us[1]/us[0]<<'\n';
    }
}
