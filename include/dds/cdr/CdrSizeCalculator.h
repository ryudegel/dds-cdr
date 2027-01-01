// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include "CdrBuffer.h"
namespace dds::cdr {
/// @brief 버퍼 없이 동일한 정렬/헤더 규칙으로 와이어 크기를 누적한다.
/// @note 데이터/스키마 유효성은 호출자 책임. 계산기는 serializer가 아니다.
class CdrSizeCalculator {
public:
    /// @brief 버전과 샘플 크기 상한(바이트). 초기 크기/원점 0.
    explicit CdrSizeCalculator(CdrVersion version,size_t limit=64u*1024u*1024u);
    /// @brief 1/2/4/8/16바이트 scalar 패딩 및 길이.
    bool scalar(size_t width);
    /// @brief count개 width바이트 배열. 0개는 패딩 없음.
    bool array(size_t count,size_t width);
    /// @brief 정렬 없는 count바이트 추가. 상한 초과 시 false, 상태 불변.
    bool bytes(size_t count);
    /// @brief UTF-8 바이트 length(terminator 제외), 길이 필드와 terminator 포함.
    bool string(size_t length);
    /// @brief UTF-16 코드 단위 length, 바이트 길이 필드와 배열.
    bool wstring(size_t length);
    /// @brief primitive Sequence 원소 count 및 배열 크기.
    bool sequence(size_t count,size_t width);
    // Four-octet sample framing, matching write_encapsulation in either
    // engine context; not a standalone two-octet ENC_HEADER size.
    /// @brief 시작에서 4바이트 프레이밍 및 새 원점 설정.
    bool encapsulation();
    // Requires prior encapsulation(). Match the writer: a successful
    // nonzero RTPS padding finalization cannot be repeated; zero padding
    // may be finalized again. Failure leaves size/state unchanged.
    /// @brief RTPS 종료 0~3바이트 패딩 추가.
    bool finish_rtps_encapsulation();
    /// @brief XCDR1 sentinel 크기. 다른 버전 거부.
    bool sentinel();
    /// @brief 1~32 bit_bound enum 와이어 폭.
    bool enum_value(unsigned bit_bound);
    /// @brief 1~64 bit_bound bitmask 와이어 폭.
    bool bitmask_value(unsigned bit_bound);
    /// @brief XCDR2 Optional presence 1바이트. 본문 별도.
    bool optional_xcdr2();
    /// @brief XCDR2 DHEADER 4바이트. 본문 별도.
    bool dheader();
    /// @brief XCDR2 LC0~7 EMHEADER. LC4는 별도 NEXTINT 포함.
    bool emheader(uint8_t lc);
    /// @brief 고정 길이에서 compact writer와 같은 LC 선택.
    bool compact_emheader(uint32_t fixed_length);
    /// @brief XCDR1 id/length에 따른 short/extended 헤더. 본문 별도.
    bool parameter_header(uint32_t id,uint32_t length);
    // Header only, matching AggregateCodec::write_mutable_member_sized.
    // For XCDR1, scope the subsequent body with ScopedOrigin.
    /// @brief 가변 멤버 예약 헤더. XCDR1 extended/XCDR2 LC4.
    bool sized_member_header(uint32_t id);
    /// @brief XCDR1 멤버 로컬 원점 RAII 가드.
    class ScopedOrigin {
    public:
        /// @brief 현재 크기를 원점으로 설정하고 이전 원점 저장.
        explicit ScopedOrigin(CdrSizeCalculator& s) noexcept:s_(s),old_(s.origin_){s.origin_=s.size_;}
        /// @brief 이전 원점 복원. 크기 자체는 되돌리지 않는다.
        ~ScopedOrigin(){s_.origin_=old_;}
        /// @brief 원점 복원 중복 방지를 위해 복사 금지.
        ScopedOrigin(const ScopedOrigin&)=delete;
        /// @brief 같은 이유로 대입 금지.
        ScopedOrigin& operator=(const ScopedOrigin&)=delete;
    private:
        CdrSizeCalculator& s_;size_t old_;
    };
    /// @brief 누적 와이어 바이트 수 반환.
    size_t size() const noexcept;
private:
    CdrVersion version_;
    // size_<=limit_, origin_<=size_ 불변식 유지.
    size_t limit_,size_=0,origin_=0;
    bool encapsulated_=false;
};
}
