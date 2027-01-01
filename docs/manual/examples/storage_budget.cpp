// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrBuffer.h"
#include <cstdlib>
#include <iostream>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
int main(){
    CdrBuffer buffer(CdrVersion::XCDR2,Endianness::LITTLE,1024);
    check(buffer.reserve_output(128));
    const uint32_t value=0x12345678;
    check(buffer.write_scalar(&value,4));
    std::vector<uint8_t> sample;
    check(buffer.exchange_output(sample));
    check((sample==std::vector<uint8_t>{0x78,0x56,0x34,0x12}));
    check(buffer.set_string_validation(StringValidation::Strict));
    check(buffer.configure_decode_budgets(2,64,8));
    check(buffer.borrow_input(sample.data(),sample.size()));
    check(buffer.is_borrowed()&&buffer.bytes().empty());
    {
        CdrBuffer::ReadTransaction tx(buffer);
        check(buffer.consume_elements(2)&&!buffer.consume_elements(1));
        // commit을 호출하지 않으면 소멸 시 예산도 복원된다.
    }
    check(buffer.consume_elements(2)&&!buffer.consume_elements(1));
    uint32_t decoded=0;
    check(buffer.read_scalar(&decoded,4)&&decoded==value&&buffer.remaining()==0);
    check(buffer.reset_output()&&!buffer.is_borrowed());
    check(buffer.string_validation()==StringValidation::Strict&&buffer.consume_elements(2));
    check(buffer.release_storage());
    std::cout<<"storage_budget PASS\n";
}
