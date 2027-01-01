// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/Encapsulation.h"
namespace dds::cdr {
namespace {
// XTypes 1.3 Table 39 (XCDR) and Table 60 (RTPS) order these IDs differently.
/// @brief 컨텍스트별 XCDR2 인코딩 ID의 짝수 기준값을 반환한다. 호출자가 enum을 검증한다.
unsigned xcdr2_encoding_id(Encoding encoding,WireContext context){
    // RTPS Table 60과 XTypes Table 39의 DELIMITED/PARAMETER_LIST 순서를 구분한다.
    if(context==WireContext::RTPS)
        return encoding==Encoding::PLAIN?0x06u:encoding==Encoding::DELIMITED?0x08u:0x0au;
    return encoding==Encoding::PLAIN?0x10u:encoding==Encoding::PARAMETER_LIST?0x12u:0x14u;
}
}
/// @brief 기본 STRICT 옵션 정책으로 읽기 전용 헤더 검사에 위임한다.
bool inspect_encapsulation(const uint8_t* d,size_t n,WireContext c,Encapsulation& out){
    return inspect_encapsulation(d,n,c,out,RtpsOptionsPolicy::STRICT);
}
/// @brief 프레이밍, 옵션, 길이 및 출력 alias를 검사한 뒤 독립 결과를 반영한다.
bool inspect_encapsulation(const uint8_t* d,size_t n,WireContext c,Encapsulation& out,RtpsOptionsPolicy policy){
    // 4바이트를 읽기 전에 포인터, 길이, 상위 ID 바이트와 정책 enum을 검사한다.
    if(!d||n<4||d[0]||(c!=WireContext::RTPS&&c!=WireContext::XTYPES)||
       (policy!=RtpsOptionsPolicy::STRICT&&policy!=RtpsOptionsPolicy::IGNORE_UNASSIGNED))return false;
    // Standalone inspection also promises read-only input. Reject an
    // output object anywhere in the supplied sample, not just its header.
    // 주소 차이로 전체 입력과 출력의 겹침을 검사한다. 입력에 out을 덮어쓰지 않는다.
    const auto input=reinterpret_cast<uintptr_t>(d);
    const auto output=reinterpret_cast<uintptr_t>(&out);
    if(output>=input?output-input<n:input-output<sizeof(out))return false;
    const bool rtps=c==WireContext::RTPS;
    // RTPS 옵션 하위 2비트만 후행 패딩 개수로 사용한다.
    const uint8_t pad=rtps?static_cast<uint8_t>(d[3]&3u):uint8_t(0);
    // XTYPES의 두 옵션 바이트는 항상 0이어야 한다. RTPS STRICT는 미할당 비트도 거부한다.
    if(!rtps||policy==RtpsOptionsPolicy::STRICT){
        if(d[2]||(rtps?(d[3]&0xfcu)!=0:d[3]!=0))return false;
    }
    // 패딩이 있을 때는 전체 샘플이 4바이트 정렬되고 헤더 이후에 패딩이 존재해야 한다.
    if(pad&&(n%4||n-4<pad))return false;
    // 모든 검사 완료 전까지 외부 출력은 수정하지 않는다.
    Encapsulation e;
    e.padding=pad;
    // ID 하위 비트는 Endian, 나머지 비트는 인코딩 식별자이다.
    e.endian=(d[1]&1)?Endianness::LITTLE:Endianness::BIG;
    const unsigned id=d[1]&0xfeu;
    // XCDR1 ID는 두 컨텍스트에서 공통이며 DELIMITED를 지원하지 않는다.
    if(id==0 || id==2){e.version=CdrVersion::XCDR1; e.encoding=id==0?Encoding::PLAIN:Encoding::PARAMETER_LIST;}
    else {
        // XCDR2 ID는 선택된 컨텍스트에서만 해석한다. 미지원 ID는 실패한다.
        e.version=CdrVersion::XCDR2;
        if(id==xcdr2_encoding_id(Encoding::PLAIN,c)) e.encoding=Encoding::PLAIN;
        else if(id==xcdr2_encoding_id(Encoding::DELIMITED,c)) e.encoding=Encoding::DELIMITED;
        else if(id==xcdr2_encoding_id(Encoding::PARAMETER_LIST,c)) e.encoding=Encoding::PARAMETER_LIST;
        else return false;
    }
    // 유효한 결과만 외부 객체에 반영한다.
    out=e; return true;
}
/// @brief 샘플 시작에 4바이트 프레이밍을 작성하고 본문 정렬 원점을 설정한다.
bool write_encapsulation(CdrBuffer& b,Encoding e,WireContext c){
    // 기존 원점/멤버 가드 또는 잘못된 컨텍스트/인코딩 값으로 헤더를 쓰지 않는다.
    if(b.position()!=0 || b.origin_!=0 || b.origin_depth_ || (c!=WireContext::RTPS&&c!=WireContext::XTYPES) || (e!=Encoding::PLAIN&&e!=Encoding::DELIMITED&&e!=Encoding::PARAMETER_LIST)) return false;
    unsigned id=0;
    // XCDR1에는 PLAIN/PL_CDR 두 형식만 허용한다.
    if(b.version()==CdrVersion::XCDR1){
        if(e==Encoding::DELIMITED) return false;
        id=e==Encoding::PLAIN?0u:2u;
    }else{
        id=xcdr2_encoding_id(e,c);
    }
    // 헤더 ID는 항상 정해진 바이트 위치에 저장한다. 옵션은 종료 처리 전까지 0이다.
    const uint8_t h[4]={0,static_cast<uint8_t>(id+(b.endianness()==Endianness::LITTLE?1u:0u)),0,0};
    // 실제 기록 성공 후에만 원점을 옮긴다. 외부 쓰기 가드는 이를 복원할 수 있다.
    if(!b.write_bytes(h,4)) return false;
    b.origin_=b.pos_; return true;
}
/// @brief 기본 STRICT 정책의 프레이밍 읽기 오버로드.
bool read_encapsulation(CdrBuffer& b,WireContext c,Encapsulation& out){
    return read_encapsulation(b,c,out,RtpsOptionsPolicy::STRICT);
}
/// @brief 검증된 프레이밍을 소비하고 본문 원점 및 후행 패딩 제외 경계를 설정한다.
bool read_encapsulation(CdrBuffer& b,WireContext c,Encapsulation& out,RtpsOptionsPolicy policy){
    // Validate the whole framing operation before mutating sample state.
    // remaining() is the active frame length at position zero, not the
    // underlying allocation size. In a read transaction its boundary is
    // snapshotted together with cursor and origin.
    // 샘플 시작과 유효한 읽기 상태를 요구한다. 기존 멤버/읽기 범위 및 alias는 금지한다.
    if(!b.depth_valid()||b.pos_!=0||b.origin_!=0||b.origin_depth_||
       !b.limits_.empty()||b.aliases(&out,sizeof(out)))return false;
    // 현재 유효 읽기 범위를 사용한다. 전체 allocation 크기와 혼동하지 않는다.
    const size_t sample_end=b.remaining();
    Encapsulation e;
    // 미리 선택한 버전/Endian과 일치해야 한다. 버퍼 설정을 자동 변경하지 않는다.
    if(!inspect_encapsulation(b.input_data(),sample_end,c,e,policy)||
       e.version!=b.version()||e.endian!=b.endianness())return false;
    // inspect_encapsulation guarantees header + padding fit. No failure
    // path remains, and no additional transaction/depth charge is needed.
    // 검사가 완료되었으므로 커서와 정렬 원점을 4로 설정한다.
    b.pos_=b.origin_=4;
    // RTPS 후행 패딩은 payload 경계에서 제외하고 실제 저장소는 보존한다.
    if(e.padding)b.payload_end_=sample_end-e.padding;
    out=e;return true;
}
/// @brief RTPS 샘플의 최종 4바이트 정렬 및 옵션 패치를 수행한다.
bool finish_rtps_encapsulation(CdrBuffer& b){
    Encapsulation e;
    // 완성된 소유 append 샘플만 처리한다. 이미 0이 아닌 패딩 옵션이 있으면 거부한다.
    if(b.is_borrowed()||!b.idle()||b.position()!=b.bytes().size()||!inspect_encapsulation(b.bytes().data(),b.bytes().size(),WireContext::RTPS,e)||e.padding||e.version!=b.version()||e.endian!=b.endianness())return false;
    // 샘플 전체의 다음 4바이트 경계까지 0~3바이트를 계산한다.
    const uint8_t pad=static_cast<uint8_t>((4-b.position()%4)%4);
    const uint8_t zero[3]={};
    const auto id=b.bytes()[1];
    // 먼저 0 패딩을 추가한다. 쓰기 실패하면 옵션을 변경하지 않는다.
    if(!b.write_bytes(zero,pad))return false;
    // patch_u32가 와이어 Endian을 적용한 뒤에도 ID 및 옵션이 원래 바이트 위치에 오도록 조립한다.
    const uint32_t word=b.endianness()==Endianness::LITTLE?
        (static_cast<uint32_t>(id)<<8)|(static_cast<uint32_t>(pad)<<24):
        (static_cast<uint32_t>(id)<<16)|pad;
    // 기존 헤더 범위만 패치한다. 유효 idle/append 상태에서 수행한다.
    return b.patch_u32(0,word);
}
}
