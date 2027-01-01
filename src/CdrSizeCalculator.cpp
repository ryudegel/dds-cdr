// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrSizeCalculator.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <algorithm>
#include <limits>
namespace dds::cdr {
/// @brief 버퍼 할당 없이 버전/크기 상한 초기화.
CdrSizeCalculator::CdrSizeCalculator(CdrVersion v,size_t limit):version_(v),limit_(limit){}
/// @brief 남은 한도를 먼저 확인해 unsigned overflow 없는 n바이트 누적.
bool CdrSizeCalculator::bytes(size_t n){if(n>limit_-size_)return false;size_+=n;return true;}
/// @brief 첫 정렬과 배열 길이 계산. 실패 시 size_ 불변.
bool CdrSizeCalculator::array(size_t n,size_t w){
    // 지원 폭만 허용. 빈 배열 패딩 없음.
    if(w!=1&&w!=2&&w!=4&&w!=8&&w!=16)return false;
    if(!n)return true;
    // XCDR2 최대 정렬 4, XCDR1 최대 정렬 8.
    const size_t a=std::min(w,version_==CdrVersion::XCDR2?size_t(4):size_t(8));
    // 원점 상대 위치에서 다음 정렬 경계까지 패딩 계산.
    // 검증된 정렬 폭은 2의 거듭제곱이다. CdrBuffer::padding과 동일한 원점 기준.
    const size_t p=(size_t(0)-(size_-origin_))&(a-1);
    // 남은 길이를 폭으로 나눠 곱셈 overflow 방지.
    if(p>limit_-size_||n>(limit_-size_-p)/w)return false;
    size_+=p+n*w;return true;
}
/// @brief scalar는 한 원소 배열과 동일한 정렬 규칙.
bool CdrSizeCalculator::scalar(size_t w){return array(1,w);}
/// @brief narrow string 길이 필드 및 terminator 포함 크기.
bool CdrSizeCalculator::string(size_t n){
    // n+1의 uint32 표현 가능 여부 확인.
    if(n>=std::numeric_limits<uint32_t>::max())return false;
    // 임시 계산기에 적용 후 성공 시 반영. 복합 계산 실패 원자화.
    auto tmp=*this;if(!tmp.scalar(4)||!tmp.bytes(n+1))return false;*this=tmp;return true;
}
/// @brief wide string 바이트 길이 및 UTF-16 배열 크기.
bool CdrSizeCalculator::wstring(size_t n){
    // 2*n의 uint32 표현 가능 여부 확인.
    if(n>std::numeric_limits<uint32_t>::max()/2u)return false;
    auto tmp=*this;if(!tmp.scalar(4)||!tmp.array(n,2))return false;*this=tmp;return true;
}
/// @brief primitive Sequence count와 배열. 두 단계 성공 시 반영.
bool CdrSizeCalculator::sequence(size_t n,size_t w){
    if(n>std::numeric_limits<uint32_t>::max())return false;
    auto tmp=*this;if(!tmp.scalar(4)||!tmp.array(n,w))return false;*this=tmp;return true;
}
/// @brief 빈 샘플에 프레이밍 4바이트 추가 및 원점=4.
bool CdrSizeCalculator::encapsulation(){if(size_||!bytes(4))return false;origin_=size_;encapsulated_=true;return true;}
/// @brief RTPS 종료 패딩. 실제 writer의 재호출 계약 유지.
bool CdrSizeCalculator::finish_rtps_encapsulation(){
    // 프레이밍 없이 RTPS 종료 계산 불가.
    if(!encapsulated_)return false;
    // unsigned 모듈러 산술로 0~3바이트 패딩 계산.
    const size_t pad=(size_t(0)-size_)&size_t(3);
    if(!bytes(pad))return false;
    // A nonzero padding count is now recorded in the real RTPS header.
    // Its finalizer rejects another call, even if the cursor advances.
    // nonzero 패딩을 기록하면 재종료 불가. 0이면 상태 유지.
    if(pad)encapsulated_=false;
    return true;
}
/// @brief XCDR1 sentinel 크기(정렬 포함).
bool CdrSizeCalculator::sentinel(){return version_==CdrVersion::XCDR1&&scalar(4);}
/// @brief enum bit_bound 검증 후 1/2/4바이트 폭.
bool CdrSizeCalculator::enum_value(unsigned bits){return bits&&bits<=32&&scalar(bits<=8?1u:bits<=16?2u:4u);}
/// @brief bitmask bit_bound 검증 후 1/2/4/8바이트 폭.
bool CdrSizeCalculator::bitmask_value(unsigned bits){return bits&&bits<=64&&scalar(bits<=8?1u:bits<=16?2u:bits<=32?4u:8u);}
/// @brief XCDR2 Optional presence 크기.
bool CdrSizeCalculator::optional_xcdr2(){return version_==CdrVersion::XCDR2&&scalar(1);}
/// @brief XCDR2 DHEADER 크기.
bool CdrSizeCalculator::dheader(){return version_==CdrVersion::XCDR2&&scalar(4);}
/// @brief LC4 별도 길이 포함. LC5~7은 본문 첫 uint32 재사용.
bool CdrSizeCalculator::emheader(uint8_t lc){return version_==CdrVersion::XCDR2&&lc<=7&&array(lc==4?2:1,4);}
/// @brief 실제 writer와 동일한 compact LC 선택 함수 사용.
bool CdrSizeCalculator::compact_emheader(uint32_t length){return emheader(Xcdr2Codec::compact_length_code(length));}
/// @brief short PID 조건 4바이트, 이외 12바이트 확장 헤더.
bool CdrSizeCalculator::parameter_header(uint32_t id,uint32_t length){return version_==CdrVersion::XCDR1&&id<0x0fffffffu&&array(id<=0x3f00u&&length<=0xffffu?1:3,4);}
/// @brief 가변 멤버 예약 헤더 크기.
bool CdrSizeCalculator::sized_member_header(uint32_t id){
    // 지원 ID 상한 검사 후 버전별 헤더 크기 계산.
    if(id>=0x0fffffffu)return false;
    return version_==CdrVersion::XCDR1?array(3,4):emheader(4);
}
/// @brief 프레이밍 및 패딩 포함 누적 크기 반환.
size_t CdrSizeCalculator::size() const noexcept{return size_;}
}
