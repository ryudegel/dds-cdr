// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "sample.h"
#include <fstream>
#include <iterator>
int main(int argc,char** argv){
    using namespace interop;
    check(argc==7,"args: version endian extensibility text-size input output");
    const auto v=std::string(argv[1])=="2"?dc::CdrVersion::XCDR2:dc::CdrVersion::XCDR1;
    const auto e=std::string(argv[2])=="LE"?dc::Endianness::LITTLE:dc::Endianness::BIG;
    const auto ext=std::string(argv[3])=="appendable"?dc::Extensibility::APPENDABLE:dc::Extensibility::FINAL;
    const auto expected=sample(std::stoul(argv[4]));
    std::ifstream input(argv[5],std::ios::binary);check(bool(input),"input open");
    const std::vector<uint8_t> wire((std::istreambuf_iterator<char>(input)),{});
    decode(v,e,ext,wire,expected,true);
    const auto ours=encode(v,e,ext,expected,true);decode(v,e,ext,ours,expected,true);
    std::ofstream output(argv[6],std::ios::binary);
    output.write(reinterpret_cast<const char*>(ours.data()),static_cast<std::streamsize>(ours.size()));
    check(bool(output),"output write");
}
