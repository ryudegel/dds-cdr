// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include <cstddef>
namespace dds::cdr::detail {
// Policy only: no wire format, allocation, cursor, or product dependencies.
// A snapshot is valid until the next configuration change. CdrBuffer prohibits
// configuration changes during a transaction.
/// @brief 샘플당 누적 디코딩 작업량과 동적 payload 바이트를 제한하는 내부 정책 객체.
/// @note 바이트는 와이어 payload 길이이며 전체 CPU 시간/할당량의 상한을 뜻하지 않는다.
class DecodeBudget {
public:
    /// @brief 트랜잭션에서 복원할 현재 잔여 작업량 및 바이트 예산.
    struct Snapshot {std::size_t elements,bytes;};
    /// @brief 기본 split 정책으로 초기화한다. @param byte_limit 동적 payload 바이트 상한.
    explicit DecodeBudget(std::size_t byte_limit) noexcept
        :max_bytes_(byte_limit),bytes_(byte_limit){}
    /// @brief 레거시 shared 정책: primitive sequence도 원소 수 예산을 공유한다.
    /// @param elements 원소/콜백 작업 수 상한. @param bytes 문자열 누적 바이트 상한.
    void configure_shared(std::size_t elements,std::size_t bytes) noexcept {
        // 정책 변경 즉시 새 상한으로 재설정한다. 호출자는 활성 트랜잭션이 없어야 한다.
        shared_=true;max_elements_=elements;max_bytes_=bytes;reset();
    }
    /// @brief split 정책: 콜백 작업 수와 bulk/string 바이트 예산을 독립적으로 제한한다.
    /// @param elements 작업 수 상한. @param bytes 누적 동적 payload 바이트 상한.
    void configure_split(std::size_t elements,std::size_t bytes) noexcept {
        // shared 모드를 끄고 두 잔여 예산을 새 상한과 일치시킨다.
        shared_=false;max_elements_=elements;max_bytes_=bytes;reset();
    }
    /// @brief 샘플 교체 시 누적 사용량을 초기화한다. 정책과 상한은 유지한다.
    void reset() noexcept {elements_=max_elements_;bytes_=max_bytes_;}
    /// @brief 현재 잔여 예산만 값으로 반환한다. 트랜잭션 중 설정 변경 금지.
    Snapshot snapshot() const noexcept {return {elements_,bytes_};}
    /// @brief 동일 설정에서 얻은 snapshot으로 잔여량을 복원한다. 외부 검증은 하지 않는다.
    void restore(Snapshot s) noexcept {elements_=s.elements;bytes_=s.bytes;}
    /// @brief n개 작업량을 차감한다. 초과 시 false이고 기존 잔여량 유지.
    bool consume_elements(std::size_t n) noexcept {
        // 먼저 비교하여 unsigned 뺄셈의 underflow를 방지한다.
        if(n>elements_)return false;
        // 성공 경로에서만 소비량을 반영한다. 0개 요청은 허용된다.
        elements_-=n;return true;
    }
    /// @brief primitive sequence의 count 또는 bytes를 현재 정책에 따라 소비한다.
    /// @param count 원소 수. @param bytes 검증된 payload 바이트 수(패딩/길이 필드 제외).
    /// @return 예산 내이면 true, 부족하면 false이며 잔여량 불변.
    bool consume_bulk(std::size_t count,std::size_t bytes) noexcept {
        // 레거시 모드는 원소 수를 공유하므로 bulk bytes 예산을 차감하지 않는다.
        if(shared_)return consume_elements(count);
        // split 모드에서는 primitive 데이터의 바이트 크기로 작업량을 제한한다.
        return consume_bytes(bytes);
    }
    // Strings charge encoded bytes even in legacy shared-element mode.
    /// @brief bytes바이트를 차감한다. 문자열은 shared 모드에서도 이 경로를 사용한다.
    bool consume_bytes(std::size_t bytes) noexcept {
        // 남은 예산을 초과하면 차감하지 않는다. 호출자가 트랜잭션으로 전체 실패를 처리한다.
        if(bytes>bytes_)return false;
        bytes_-=bytes;return true;
    }
private:
    // 기본 작업량은 샘플당 100만 단위. 현재 값과 설정 상한을 분리해 snapshot을 작게 유지한다.
    std::size_t max_elements_=1000000;
    std::size_t max_bytes_;
    std::size_t elements_=1000000;
    std::size_t bytes_;
    // false: split, true: legacy shared. 어떤 정책인지 snapshot에 복사할 필요가 없다.
    bool shared_=false;
};
}
