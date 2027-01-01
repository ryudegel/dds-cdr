// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include "CdrBuffer.h"
namespace dds::cdr {
/// @brief EMHEADER 해석 결과. end는 해석된 멤버 본문의 끝 절대 오프셋. LC5~7의 본문에는 NEXTINT도 포함된다.
struct MemberHeader { uint32_t id=0; bool must_understand=false; uint8_t length_code=0; size_t end=0; };
/// @brief XCDR2 DHEADER 및 EMHEADER의 쓰기/읽기와 길이 경계를 처리한다.
class Xcdr2Codec {
public:
    /// @brief 정렬된 4바이트 DHEADER 자리표시자를 기록하고 그 시작 위치를 반환한다.
    /// @param marker 독립 출력 오프셋. 실패 시 불변. 호출자는 begin/body/end를 쓰기 가드로 묶는다.
    static bool begin_delimited(CdrBuffer&,size_t& marker);
    /// @brief marker 이후 본문 길이를 계산해 DHEADER를 패치한다. 32비트 길이 한계 적용.
    static bool end_delimited(CdrBuffer&,size_t marker);
    /// @brief DHEADER 길이와 현재 읽기 범위를 검사해 본문 끝 위치를 반환한다.
    /// @note end 반환만 수행한다. 호출자는 필요한 read-limit을 별도로 설치한다.
    static bool read_delimited(CdrBuffer&,size_t& end);
    /// @brief 1/2/4/8바이트 고정 크기에 LC0~3을 선택하고 나머지는 LC4를 반환한다.
    static constexpr uint8_t compact_length_code(uint32_t length) noexcept {
        return length==1?0:length==2?1:length==4?2:length==8?3:4;
    }
    /// @brief id, MU, LC를 기록한다. LC4만 명시적 32비트 length를 추가 기록한다.
    /// @note LC5~7의 NEXTINT는 본문에 존재해야 한다. 호출자가 schema에 맞게 선택한다.
    static bool write_member_header(CdrBuffer&,uint32_t id,bool must_understand,uint8_t lc,uint32_t length=0);
    /// @brief EMHEADER 및 필요한 NEXTINT를 검사한다. 실패 시 스트림과 out을 복원한다.
    /// @note LC5~7은 NEXTINT 위치로 돌아가므로 본문 디코더가 길이를 다시 소비한다.
    static bool read_member_header(CdrBuffer&,MemberHeader&);
private:
    friend class AggregateCodec;
    friend class CollectionCodec;
    // Caller owns the active read transaction and must roll back on failure.
    // Used only for an internal DHEADER, not a nested schema operation.
    /// @brief 내부 DHEADER 읽기. 활성 읽기 트랜잭션과 실패 복원은 호출자가 관리한다.
    static bool read_delimited_body(CdrBuffer&,size_t& end);
};
}
