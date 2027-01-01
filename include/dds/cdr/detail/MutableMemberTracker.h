// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>
namespace dds::cdr::detail {
// Store both duplicate-detection and handled state in one index. Up to 32
// distinct members need no dynamic allocation. Keep overflow hashed so an
// adversarially large mutable sample does not induce a quadratic full scan.
// Entries are local to one aggregate read, not shared across nested callbacks.
/// @brief 한 구조체 내 중복 ID 검출과 실제 처리 상태 추적.
class MutableMemberTracker {
    // 32개까지 해시 할당 없이 처리한다.
    static constexpr std::size_t inline_capacity=32;
    // ID 존재와 handled 상태는 별개이다. UNKNOWN도 ID 등록.
    struct Entry {uint32_t id;bool handled;};
    std::array<Entry,inline_capacity> local_;
    std::size_t used_=0;
    // 초과분만 해시로 관리한다. 할당 예외는 상위 트랜잭션으로 전파된다.
    std::optional<std::unordered_map<uint32_t,bool>> extra_;
    /// @brief ID의 handled 주소 조회. 미등록이면 nullptr.
    const bool* find(uint32_t id) const {
        // 초기화된 used_개만 검사한다.
        for(std::size_t i=0;i<used_;++i)
            if(local_[i].id==id)return &local_[i].handled;
        // 생성된 경우에만 해시 조회.
        if(extra_){
            const auto it=extra_->find(id);
            if(it!=extra_->end())return &it->second;
        }
        return nullptr;
    }
public:
    // nullptr denotes duplicate, not an unhandled entry.
    /// @brief ID 등록 후 초기값 false인 처리 상태 주소 반환. 중복이면 nullptr.
    bool* insert(uint32_t id){
        // overflow 이후에도 인라인 ID 중복 검사.
        for(std::size_t i=0;i<used_;++i)if(local_[i].id==id)return nullptr;
        if(used_<inline_capacity){
            // 새 슬롯을 추가한다.
            local_[used_]={id,false};
            return &local_[used_++].handled;
        }
        // 첫 overflow에서만 해시 객체 생성, 삽입 결과로 중복 검사.
        if(!extra_)extra_.emplace();
        const auto entry=extra_->emplace(id,false);
        return entry.second?&entry.first->second:nullptr;
    }
    /// @brief required[0..count) ID가 모두 실제 처리됐는지 검사.
    bool complete(const uint32_t* required,std::size_t count) const {
        for(std::size_t i=0;i<count;++i){
            const auto* entry=find(required[i]);
            // 존재하지만 UNKNOWN이면 필수 멤버 충족으로 인정하지 않는다.
            if(!entry||!*entry)return false;
        }
        return true;
    }
};
}
