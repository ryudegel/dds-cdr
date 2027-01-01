// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include "CdrBuffer.h"
namespace dds::cdr {
/// @brief 샘플 본문의 와이어 구조를 선택한다. XCDR1에는 DELIMITED 형식이 없다.
enum class Encoding : uint8_t { PLAIN, DELIMITED, PARAMETER_LIST };
// Both contexts here use four-octet sample framing. RTPS uses Table 60
// identifiers and RTPS options; XTYPES uses Table 39 identifiers plus two
// zero option octets (this engine's non-RTPS framing profile). The latter
// is not the standalone two-octet XTypes 1.3 ENC_HEADER operation.
/// @brief RTPS 식별자와 엔진의 XTYPES 4바이트 프레이밍을 명시적으로 선택한다.
enum class WireContext : uint8_t { RTPS, XTYPES };
// Explicit receive policy only. XTypes non-RTPS options remain strict.
/// @brief 수신 RTPS 미할당 옵션 비트의 검사 정책. XTYPES에는 완화 정책을 적용하지 않는다.
enum class RtpsOptionsPolicy : uint8_t { STRICT, IGNORE_UNASSIGNED };
/// @brief 검사된 샘플의 버전, 와이어 순서, 인코딩, 후행 패딩 길이(0~3바이트).
struct Encapsulation {
    CdrVersion version=CdrVersion::XCDR1;
    Endianness endian=Endianness::LITTLE;
    Encoding encoding=Encoding::PLAIN;
    uint8_t padding=0;
};
// Read-only input; out must not overlap any byte of the supplied sample.
/// @brief 샘플을 변경하지 않고 헤더를 검사한다. 기본 STRICT 정책을 적용한다.
/// @param data size바이트의 읽기 가능한 샘플. @param size 프레이밍 포함 전체 크기.
/// @param context 예상 프레이밍. @param out 독립 출력 객체. @return 실패 시 out 불변.
bool inspect_encapsulation(const uint8_t* data,size_t size,WireContext context,Encapsulation& out);
/// @brief RTPS 옵션 정책을 명시해 헤더를 검사한다. 미할당 비트만 선택적으로 완화한다.
bool inspect_encapsulation(const uint8_t* data,size_t size,WireContext context,Encapsulation& out,RtpsOptionsPolicy policy);
// Sample-start framing; may execute under a write transaction, never inside
// a member-origin scope. The outer transaction snapshots the origin.
/// @brief 현재 버전/Endian에 맞는 4바이트 헤더를 쓰고 정렬 원점을 본문 시작으로 이동한다.
/// @pre 샘플 시작, 원점 가드 없음, 유효한 소유 append 상태. @return 성공 여부.
bool write_encapsulation(CdrBuffer& b,Encoding encoding,WireContext context);
// RTPS only: append trailing padding and update options after payload encoding.
/// @brief RTPS 직렬화 종료 후 최대 3바이트 패딩을 붙이고 옵션을 갱신한다.
/// @pre idle 소유 append 상태, 유효한 RTPS 헤더. 할당 예외는 전파될 수 있다.
bool finish_rtps_encapsulation(CdrBuffer& b);
// Read at sample start, outside member/origin scopes and write transactions.
// May run inside a read transaction; cursor/origin/payload boundary roll back.
// out is caller-owned (use staging for atomic publication).
/// @brief STRICT 옵션 검사 후 헤더를 소비한다. 현재 버퍼의 버전과 Endian이 일치해야 한다.
/// @param out 검사 결과. 실패 시 스트림과 out 불변. 성공 시 원점 4 및 payload 경계 설정.
bool read_encapsulation(CdrBuffer& b,WireContext context,Encapsulation& out);
/// @brief 명시한 RTPS 옵션 정책으로 읽는다. 버전/Endian을 자동 변경하지 않는다.
bool read_encapsulation(CdrBuffer& b,WireContext context,Encapsulation& out,RtpsOptionsPolicy policy);
}
