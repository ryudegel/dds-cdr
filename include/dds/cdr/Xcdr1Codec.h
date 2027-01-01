// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include "CdrBuffer.h"
namespace dds::cdr {
// Explicitly selected for a trusted, identified legacy user-type writer.
/// @brief 엄격한 표준 해석 또는 식별된 레거시 사용자 타입 송신자용 수신 호환 정책.
enum class Xcdr1ParameterProfile { STRICT, OPENDDS_LEGACY_USER_TYPE };
/// @brief id, MU, 종료 표지 여부 및 멤버 끝 절대 오프셋을 보관한다.
struct ParameterHeader { uint32_t id=0; bool must_understand=false; bool sentinel=false; size_t end=0; };
/// @brief XCDR1 PL_CDR 파라미터 헤더 및 RTPS PLAIN 프레이밍 편의 API.
class Xcdr1Codec {
public:
    /// @brief id와 MU 및 payload 길이(바이트)를 short 또는 extended 형식으로 기록한다.
    /// @return 실패 시 쓰기 트랜잭션이 헤더 전체를 복원한다. 본문은 호출자가 기록한다.
    static bool write_parameter_header(CdrBuffer&,uint32_t id,bool mu,uint32_t length);
    /// @brief 길이 0인 PID_SENTINEL 종료 헤더를 기록한다. XCDR1 전용.
    static bool write_sentinel(CdrBuffer&);
    // Skip PID_IGNORE and unknown non-MU implementation/OMG-reserved short
    // parameters (or implementation-specific extended members), charging each
    // skipped header to the decode budget. Unknown required extensions fail.
    // Built-in discovery PID=1 and unspecified extended flag bits are not enabled.
    // Recognized PID_EXTENDED requires slength == 8 (XTypes 1.3,
    // 7.4.1.2.1/Fig. 24). Other lengths, including possible future
    // header extensions, are rejected rather than skipped or guessed.
    /// @brief STRICT 프로파일로 다음 유효 파라미터를 읽는다. end는 본문 끝 절대 위치이다.
    /// @return 실패 시 스트림/예산과 out 보존. 성공 후 본문 범위 처리는 호출자 책임.
    static bool read_parameter_header(CdrBuffer&,ParameterHeader&);
    /// @brief 명시적 수신 프로파일을 적용하는 오버로드. 자동 벤더 판별을 하지 않는다.
    static bool read_parameter_header(CdrBuffer&,ParameterHeader&,Xcdr1ParameterProfile);
    /// @brief 현재 버전과 Endian이 일치할 때 XCDR1 RTPS PLAIN 헤더를 기록한다.
    static bool write_plain_header(CdrBuffer&,Endianness);
    /// @brief STRICT 정책으로 PLAIN 헤더를 검증하고 소비하며 Endian을 반환한다.
    static bool read_plain_header(CdrBuffer&,Endianness&);
    /// @brief RTPS 옵션 정책을 지정하는 PLAIN 읽기 오버로드. 실패 시 e 불변.
    static bool read_plain_header(CdrBuffer&,Endianness&,RtpsOptionsPolicy);
};
}
