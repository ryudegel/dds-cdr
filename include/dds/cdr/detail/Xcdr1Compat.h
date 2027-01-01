// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include "../AggregateCodec.h"
namespace dds::cdr::detail {
/// @brief 지원되는 호환 정책 조합인지 검사한다. XCDR2는 레거시 옵션을 허용하지 않는다.
inline bool valid_compat(CdrVersion version,Xcdr1CompatOptions options) noexcept {
    // 알 수 없는 enum 값을 먼저 거부해 암묵적인 프로파일 선택을 방지한다.
    if(options.header!=Xcdr1ParameterProfile::STRICT&&
       options.header!=Xcdr1ParameterProfile::OPENDDS_LEGACY_USER_TYPE)return false;
    // XCDR1만 명시적 레거시 헤더/패딩을 허용한다.
    return version==CdrVersion::XCDR1||
        (options.header==Xcdr1ParameterProfile::STRICT&&!options.allow_padded_length);
}
/// @brief 멤버의 schema 기반 tail 정책이 정의된 두 값 중 하나인지 검사한다.
inline bool valid_tail(Xcdr1MemberTail tail) noexcept {
    return tail==Xcdr1MemberTail::EXACT||tail==Xcdr1MemberTail::APPENDABLE;
}
// Caller owns the transaction and member-local read limit/origin. Do not
// conflate schema evolution with legacy padding; neither is inferred.
/// @brief 알려진 멤버 본문 해석 후 남은 바이트를 명시적 정책으로 처리한다.
/// @pre 호출자가 멤버 원점/읽기 제한/트랜잭션을 소유한다. @return 처리 가능 여부.
inline bool finish_known_member(CdrBuffer& b,size_t start,size_t end,
                                Xcdr1MemberTail tail,Xcdr1CompatOptions options){
    // 커서가 해당 멤버의 시작~끝 범위에 있는지 확인한다.
    const size_t pos=b.position();
    if(pos<start||pos>end)return false;
    // 본문을 정확히 소비했다면 별도 호환 처리가 필요 없다.
    if(pos==end)return true;
    // XCDR2에서는 이 XCDR1 전용 tail 완화 정책을 적용하지 않는다.
    if(b.version()!=CdrVersion::XCDR1)return false;
    // 스키마가 APPENDABLE로 지정된 경우에만 미지의 후행 확장 바이트를 건너뛴다.
    if(tail==Xcdr1MemberTail::APPENDABLE)return b.seek(end);
    // EXACT는 레거시 padded-length 옵션이 명시된 경우에만 후행 패딩을 허용한다.
    if(!options.allow_padded_length)return false;
    // 멤버 로컬 원점 기준 다음 4바이트 경계까지의 정확한 패딩을 계산한다.
    const size_t padding=(4-(pos-start)%4)%4;
    // 남은 길이가 예상 패딩과 정확히 일치해야 한다. 임의 후행 데이터는 거부한다.
    if(!padding||end-pos!=padding)return false;
    // 최대 3바이트만 읽으며 전체 바이트가 0인지 확인한다. 실패 복원은 외부 가드 책임이다.
    uint8_t bytes[3]={};
    if(!b.read_bytes(bytes,padding))return false;
    for(size_t i=0;i<padding;++i)if(bytes[i]!=0)return false;
    return true;
}
}
