// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrBuffer.h"
#include <cstring>
namespace dds::cdr {
/// @brief 새 샘플의 스트림 상태만 초기화한다. @pre idle() 상태에서 호출한다.
void CdrBuffer::reset_sample_state() noexcept {
    // Idle is a precondition: no guard can retain old sample offsets.
    // 기존 샘플의 커서, 정렬 원점과 가드가 보호하던 하한을 모두 0으로 되돌린다.
    pos_=origin_=patch_floor_=limit_floor_=0;
    // SIZE_MAX는 별도의 payload 끝 제한이 없음을 나타내는 센티널이다.
    payload_end_=SIZE_MAX;
    // 설정값은 보존하고 이번 샘플에 사용 가능한 작업량 및 바이트 예산만 복원한다.
    budget_.reset();
    // 활성 읽기 제한을 제거한다. 내부 overflow 저장소는 재사용한다.
    limits_.clear();
    // 차용 포인터만 해제한다. 외부 소유 메모리는 해제하거나 수정하지 않는다.
    borrowed_=false;borrowed_data_=nullptr;borrowed_size_=0;
}
/// @brief 출력 벡터의 총 용량을 사전 확보한다.
/// @param capacity 추가량이 아닌 최종 필요 용량(바이트).
/// @return 상태 및 상한 검사 실패 시 false, 예약 성공 시 true. 할당 예외는 전파한다.
bool CdrBuffer::reserve_output(size_t capacity){
    // 차용/가드/읽기 경계가 없는 소유 버퍼의 append 위치에서만 재할당을 허용한다.
    if(borrowed_||!idle()||payload_end_!=SIZE_MAX||pos_!=data_.size()||capacity>limit_)return false;
    // reserve는 크기나 커서를 늘리지 않는다. 이미 충분하면 할당하지 않는다.
    data_.reserve(capacity);
    return true;
}
/// @brief 완성된 소유 샘플을 호출자 벡터와 교환하고 새 출력 상태를 만든다.
/// @param output 이전 샘플을 받는 독립 벡터. 기존 내용은 성공 시 폐기된다.
/// @return 교환 성공 여부. 실패 시 양쪽 벡터 및 스트림 상태를 보존한다.
bool CdrBuffer::exchange_output(std::vector<uint8_t>& output) noexcept {
    // 내부 벡터 자체와 교환하거나 읽기/쓰기 가드가 살아 있는 상태는 금지한다.
    if(&output==&data_||borrowed_||!idle()||payload_end_!=SIZE_MAX||pos_!=data_.size())return false;
    // 바이트 복사 없이 할당된 저장소의 소유권을 양방향으로 교환한다.
    data_.swap(output);
    // 전달받은 벡터의 기존 원소만 제거하고 capacity는 다음 직렬화에 재사용한다.
    data_.clear();
    // 이전 샘플의 커서 및 예산이 새 샘플에 남지 않게 한다.
    reset_sample_state();
    return true;
}
/// @brief 샘플을 비우고 기존 할당 용량 및 설정을 유지한다.
/// @return idle 상태에서만 true. 활성 가드가 있으면 false이며 변경하지 않는다.
bool CdrBuffer::reset_output() noexcept {
    // RAII 가드가 기록한 기존 샘플 상태를 무효화하지 않도록 먼저 검사한다.
    if(!idle())return false;
    // clear는 원소 수만 0으로 만든다. 용량 확보 비용을 다음 쓰기에서 절약한다.
    data_.clear();
    // 차용 모드도 종료하며 예산과 원점을 초기화한다.
    reset_sample_state();
    return true;
}
/// @brief 소유 바이트 저장소를 반환하고 빈 출력 상태로 전환한다.
/// @return idle 상태에서 성공. 차용 입력의 외부 메모리는 반환하지 않는다.
bool CdrBuffer::release_storage() noexcept {
    if(!idle())return false;
    // 빈 임시 벡터와 교환한다. 임시 객체 소멸 시 기존 소유 할당이 해제된다.
    std::vector<uint8_t>().swap(data_);
    // DecodeBudget 설정과 StringValidation 정책은 변경하지 않는다.
    reset_sample_state();
    return true;
}
/// @brief 입력 바이트를 소유 저장소로 복사하고 새 샘플을 설정한다.
/// @param v n바이트의 읽기 가능한 입력. n==0일 때 nullptr 허용.
/// @param n 샘플 전체 길이(바이트). limit_ 이하이어야 한다.
/// @return 유효하지 않은 상태/범위이면 false. 성공 시 커서 0.
/// @throws std::bad_alloc 성장 할당 실패 시 기존 샘플 및 스트림 상태 유지.
bool CdrBuffer::load(const uint8_t* v,size_t n){
    // 외부 가드와의 충돌, 샘플 상한 초과, 유효하지 않은 NULL 입력을 먼저 차단한다.
    if(!idle()||n>limit_||(!v&&n))return false;
    // 빈 입력은 재사용 가능한 빈 출력으로 전환한다. 소유 용량을 유지한다.
    if(!n)return reset_output();
    // 입력이 내부 할당 영역과 겹치면 재할당 전에 전체 범위의 유효성을 검사해야 한다.
    if(aliases_owned(v,n)){
        // Verify the whole source is live before moving overlapping bytes.
        // 주소 차이를 이용해 포인터 덧셈의 overflow 및 서로 다른 객체의 포인터 비교를 피한다.
        const auto q=reinterpret_cast<uintptr_t>(v);
        const auto base=reinterpret_cast<uintptr_t>(data_.data());
        // capacity만 확보된 미생성 바이트는 허용하지 않는다. 전체 입력이 live 원소 범위여야 한다.
        if(q<base||q-base>data_.size()||n>data_.size()-(q-base))return false;
        // 겹칠 수 있는 원본과 대상이므로 memcpy 대신 memmove를 사용한다.
        std::memmove(data_.data(),v,n);
        // 이동을 마친 뒤에만 길이를 줄인다. 추가 할당이 필요하지 않다.
        data_.resize(n);
    // 기존 할당 영역과 겹치지 않고 용량이 충분한 경우에는 그대로 재사용한다.
    }else if(n<=data_.capacity()){
        // No allocation and uint8_t element operations cannot throw.
        // uint8_t 원소의 생성/복사에는 사용자 정의 예외가 없고 새 할당이 필요 없다.
        data_.assign(v,v+n);
    }else{
        // R26-04: 기존 내용을 먼저 지울 수 있는 vector::assign 성장 경로에 의존하지 않는다.
        // Stage growth: assign need not preserve the old sample on bad_alloc.
        // 새 벡터의 생성이 실패하면 data_와 차용 상태, 커서 및 예산은 아직 변경되지 않았다.
        std::vector<uint8_t> tmp(v,v+n);
        // 임시 벡터가 완성된 후에만 noexcept swap으로 새 데이터를 반영한다.
        data_.swap(tmp);
    }
    // 데이터 복사/교환 완료 후에만 이전 샘플의 메타데이터를 초기화한다.
    reset_sample_state();
    return true;
}
/// @brief 복사 없이 읽기 전용 외부 입력을 바인딩한다.
/// @param v 호출자가 소유하며 바인딩 기간 동안 유효하고 불변인 n바이트 범위.
/// @param n 샘플 크기(바이트). 0인 경우에만 nullptr 허용.
/// @return 유효한 idle 상태와 범위에서 true. 실패 시 기존 상태를 유지한다.
bool CdrBuffer::borrow_input(const uint8_t* v,size_t n) noexcept {
    // 소유 저장소의 여유 capacity까지 포함해 겹침을 검사한다. clear 후 dangling 참조를 방지한다.
    if(!idle()||n>limit_||(!v&&n)||aliases_owned(v,n))return false;
    // 이전 소유 원소만 제거하고 용량은 남긴다. 차용 입력의 수명 관리는 호출자 책임이다.
    data_.clear(); // keep owned capacity; borrowed storage is never freed here
    // 이전 차용 상태와 모든 샘플별 상태를 먼저 초기화한다.
    reset_sample_state();
    // 빈 차용 입력도 차용 모드이다. 빈 샘플 포인터는 nullptr로 정규화한다.
    borrowed_=true;borrowed_data_=n?v:nullptr;borrowed_size_=n;
    return true;
}
}
