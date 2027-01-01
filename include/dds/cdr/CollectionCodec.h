// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include "CdrBuffer.h"
namespace dds::cdr {
/// @brief 고정 ARRAY, 가변 SEQUENCE, 키/값 쌍 MAP의 분류.
enum class CollectionKind { ARRAY, SEQUENCE, MAP };
// Applies only to XCDR2 nonprimitive maps. Select explicitly from schema/peer
// configuration; the wire bytes do not reliably identify the profile.
/// @brief XCDR2 nonprimitive Map 호환 정책. 와이어에서 자동 추론하지 않는다.
enum class Xcdr2MapProfile { XTYPES_1_3_PRINTED, COUNTED };
// Callback handles one element (or one key/value pair for MAP).
// Counted loops permit zero-byte elements (e.g. empty FINAL aggregates),
// but not backwards cursor movement. Delimited nonprimitive MAP requires
// positive progress. All read iterations charge the configured work budget.
// For ARRAY, bound is an additional caller-supplied work/size cap.
/// @brief i번째 원소/쌍을 처리한다. ctx는 호출자 소유이며 외부 갱신은 별도 원자화한다.
using ElementCodec=bool (*)(CdrBuffer&,size_t,void*);
/// @brief 스키마 인지 어댑터의 콜백으로 Collection 프레이밍과 작업량을 관리한다.
class CollectionCodec {
public:
    // The caller supplies schema classification: for ARRAY/SEQUENCE,
    // primitive means a primitive element type; for MAP, both key and
    // value must be primitive (e.g. map<string, int32> is false).
    // XCDR2 nonprimitive collections are delimited. Map profile selection
    // affects only nonprimitive XCDR2 maps, never primitive maps.
    /// @brief count개 원소를 bound 이하에서 쓴다. ARRAY는 count 필드 없음. 기본 printed.
    static bool write(CdrBuffer&,CollectionKind,bool primitive,size_t count,size_t bound,ElementCodec,void*);
    /// @brief array_count는 ARRAY 스키마 크기, bound는 작업/크기 상한. 성공 시 count 반영.
    static bool read(CdrBuffer&,CollectionKind,bool primitive,size_t array_count,size_t bound,ElementCodec,void*,size_t& count);
    // The existing overloads retain the 1.3 printed Rule 15 behavior.
    /// @brief Map profile 명시. Map의 key/value 모두 primitive일 때만 primitive=true.
    static bool write(CdrBuffer&,CollectionKind,bool primitive,size_t count,size_t bound,ElementCodec,void*,Xcdr2MapProfile);
    /// @brief Map profile 명시 읽기. min_element_bytes=0인 기존 의미 유지.
    static bool read(CdrBuffer&,CollectionKind,bool primitive,size_t array_count,size_t bound,ElementCodec,void*,size_t& count,Xcdr2MapProfile);
    // Schema-aware work preflight. min_element_bytes is a conservative
    // lower bound on bytes consumed per element/pair, excluding inter-element
    // padding. Zero explicitly permits zero-byte counted elements.
    // Legacy overloads preserve their existing semantics (zero).
    /// @brief 원소/쌍당 보수적 최소 바이트 적용. 패딩 제외, 0 허용.
    /// @return 성공 시 count 갱신. 실패/예외 시 스트림 및 count 보존, ctx는 staging 책임.
    static bool read(CdrBuffer&,CollectionKind,bool primitive,size_t array_count,size_t bound,ElementCodec,void*,size_t& count,Xcdr2MapProfile,size_t min_element_bytes);
};
}
