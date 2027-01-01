// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/ValueCodec.h"
#include <chrono>
#include <iostream>
#include <cstdlib>
using namespace dds::cdr;
int main(){
 for(size_t n:{size_t(32),size_t(128),size_t(2048),size_t(65536)}){
 std::string s(n,'a');
 for(bool str:{false,true}){
 auto start=std::chrono::steady_clock::now();
 size_t total=0;
 for(int i=0;i<10000;++i){
 CdrBuffer b(CdrVersion::XCDR2,Endianness::LITTLE);
 if(!(str?ValueCodec::write_string(b,s,n):b.write_bytes(reinterpret_cast<const uint8_t*>(s.data()),n)))std::abort();
 total+=b.bytes().size();
 }
 std::cout<<"bytes="<<n<<" kind="<<(str?"string":"raw")<<" us="<<std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start).count()/10000<<" total="<<total<<'\n';
 }
 }
}
