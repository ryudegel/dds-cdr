// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include <cstdint>
#include <cstddef>
#include <vector>
#include <array>
#include <cassert>
#include <type_traits>
#include <utility>
#include <memory>
#include "detail/DecodeBudget.h"
namespace dds::cdr {
/// @brief 와이어의 다중 바이트 값 순서. 호스트 순서와 같을 필요는 없다.
enum class Endianness : uint8_t { LITTLE, BIG };
/// @brief Unicode 검사 정책. Basic은 유효 입력을 전제로 하며 Strict는 인코딩까지 검사한다.
enum class StringValidation : uint8_t { Basic, Strict };
/// @brief 정렬 및 인코딩 규칙 선택. XCDR2 최대 정렬은 4바이트, XCDR1은 8바이트.
enum class CdrVersion : uint8_t { XCDR1, XCDR2 };
enum class WireContext : uint8_t;
enum class Encoding : uint8_t;
enum class RtpsOptionsPolicy : uint8_t;
struct Encapsulation;
/// @brief 소유/차용 샘플, 커서, 원점, 가드 및 디코딩 예산을 관리하는 CDR 버퍼.
/// @warning 동일 인스턴스의 동시 접근은 외부에서 동기화해야 한다. 가드는 버퍼보다 먼저 소멸해야 한다.
class CdrBuffer {
public:
    /// @brief 빈 소유 버퍼를 생성한다. @param version CDR 규칙. @param endian 와이어 순서.
    /// @param limit 샘플 최대 크기(바이트). 기본 64MiB이며 초기 bulk byte budget에도 적용된다.
    explicit CdrBuffer(CdrVersion version, Endianness endian, size_t limit = 64u*1024u*1024u);
    /// @brief 가드/차용 상태를 복제하지 않도록 복사 생성을 금지한다.
    CdrBuffer(const CdrBuffer&)=delete;
    /// @brief 동일한 이유로 복사 대입을 금지한다.
    CdrBuffer& operator=(const CdrBuffer&)=delete;
    /// @brief 활성 읽기/쓰기 트랜잭션, 원점 가드 및 읽기 제한이 없으면 true.
    bool idle() const noexcept {return !read_depth_&&!write_depth_&&!origin_depth_&&limits_.empty();}
    // Idle only; shrink the active sample boundary, never expand it until reset/rebind.
    /// @brief 현재 샘플의 읽기 끝을 절대 바이트 오프셋 end로 축소한다. 실패 시 변경 없음.
    bool set_payload_end(size_t end) noexcept;
    // Depth limits active transactions and read-limit scopes independently;
    // not an IDL schema-depth limit. Internal DHEADER parsing shares its
    // containing transaction. Adapters enforce schema depth separately.
    // Legacy shared element budget (including primitive sequence counts).
    /// @brief 레거시 원소 수 공유 예산을 설정한다. idle 상태 및 깊이 1~128에서만 성공한다.
    /// @param max_elements 작업/primitive sequence 원소 수 상한. @param max_depth 활성 가드 깊이 상한.
    bool configure_decode_limits(size_t max_elements,size_t max_depth) noexcept;
    // Independent callback/member count and dynamic payload byte budgets.
    // Strings charge encoded payload bytes (narrow includes terminator).
    // Legacy shared mode preserves element counting and uses the buffer byte
    // limit for cumulative string bytes, independent of primitive counts.
    /// @brief 콜백/멤버 작업 수와 bulk/string 바이트 예산을 독립 설정한다.
    /// @param callback_elements 작업 수 상한. @param bulk_bytes 누적 payload 바이트 상한.
    /// @param max_depth 활성 읽기/쓰기 트랜잭션 및 읽기 제한 깊이 상한(1~128). IDL 깊이와 다르다.
    /// @return idle 상태와 유효 깊이에서 true. 실패 시 설정 불변.
    bool configure_decode_budgets(size_t callback_elements,size_t bulk_bytes,size_t max_depth) noexcept;
    /// @brief 쓰기 트랜잭션이 없고 현재 읽기 깊이가 상한 이내인지 확인한다.
    bool depth_valid() const noexcept {return !write_depth_&&read_depth_<=max_depth_;}
    /// @brief n개 작업량을 차감한다. 부족한 예산 또는 읽기 깊이 위반이면 false.
    bool consume_elements(size_t n) noexcept;
    // Array source/destination must not alias the internal buffer.
    /// @brief count개 host 원소를 width바이트씩 정렬해 기록한다. 독립 입력 범위 및 append 상태 필요.
    bool write_array(const void*,size_t count,size_t width);
    /// @brief count개 원소를 host 표현으로 읽는다. 실패 시 외부 출력/커서 불변. width=1/2/4/8/16.
    bool read_array(void*,size_t count,size_t width);
    // Scalar source/destination must not alias internal storage, including spare capacity.
    /// @brief value의 width바이트 scalar를 정렬해 기록한다. 할당 실패 예외 전파.
    bool write_scalar(const void* value, size_t width);
    /// @brief scalar를 읽어 value에 기록한다. 범위/정렬/alias 실패 시 변경 없음.
    bool read_scalar(void* value, size_t width);
    /// @brief count바이트를 정렬 없이 append한다. 유효 live self-subrange 허용.
    bool write_bytes(const uint8_t* value, size_t count);
    /// @brief count바이트를 정렬 없이 읽는다. 출력은 활성 입력/소유 저장소와 비중첩이어야 한다.
    bool read_bytes(uint8_t* value, size_t count);
    // Copy input into owned storage; retain capacity for reuse. Valid self-subranges supported.
    // Allocation failure leaves the active sample, cursor and budgets unchanged.
    /// @brief 소유 샘플 복사 및 초기화. value의 count바이트를 읽으며 유효 self-subrange를 지원한다.
    /// @return 실패 시 기존 샘플 유지. 성장 할당 예외도 전파하되 기존 샘플 상태 보존.
    bool load(const uint8_t* value, size_t count);
    // Non-owning, read-only sample. Caller must keep the entire input alive and
    // immutable until replaced/reset or this buffer is destroyed. No copy.
    // Rejects overlap with owned storage; nullptr is allowed only at size zero.
    /// @brief 외부 샘플을 읽기 전용으로 차용한다. 수명/불변성은 호출자 책임이며 복사하지 않는다.
    bool borrow_input(const uint8_t* value,size_t count) noexcept;
    /// @brief 현재 차용 모드인지 반환한다. 빈 차용 입력도 true일 수 있다.
    bool is_borrowed() const noexcept {return borrowed_;}
    // Active sample storage (owned or borrowed), including encapsulation.
    // Pointers are valid only under the storage lifetime contract.
    /// @brief 활성 샘플의 시작 주소. 저장소 변경 또는 외부 수명 종료 후 사용 금지.
    const uint8_t* input_data() const noexcept {return borrowed_?borrowed_data_:data_.data();}
    /// @brief 활성 샘플 전체 크기(바이트). 현재 읽기 제한을 반영한 remaining()과 구분한다.
    size_t input_size() const noexcept {return borrowed_?borrowed_size_:data_.size();}
    // Reserve total output capacity (not additional bytes); idle append position only.
    // These operations may throw on allocation failure, like write_bytes.
    /// @brief 총 출력 용량을 예약한다. idle 소유 append 상태 전용. 할당 예외가 발생할 수 있다.
    bool reserve_output(size_t capacity);
    // Exchange a completed owned sample with a caller vector, then clear the
    // incoming storage and reset sample state. On an empty buffer, this adopts
    // the caller's reusable capacity. Caller receives the previous sample.
    // No byte copy/allocation. Idle append position only; borrowed mode denied.
    // The caller's previous contents are discarded on success, not on failure.
    /// @brief output과 소유 저장소를 교환한다. 성공 시 이전 output 원소는 폐기하고 용량을 재사용한다.
    /// @return 유효한 append 상태에서 true. 실패 시 양쪽 데이터와 상태 불변.
    bool exchange_output(std::vector<uint8_t>& output) noexcept;
    // Reset all sample state; retain configured limits and storage capacity.
    /// @brief 샘플을 비우고 용량/설정을 재사용한다. 활성 가드가 있으면 false.
    bool reset_output() noexcept;
    // Reset sample state and release owned byte storage. Idle only.
    /// @brief 소유 용량까지 반환하고 새 샘플로 초기화한다. 활성 가드가 있으면 false.
    bool release_storage() noexcept;
    // Idle-only policy; retained across sample resets. Basic assumes valid Unicode.
    // Untrusted network input requires Strict before decoding; adapters must
    // explicitly select their trust policy, including on reused buffers.
    /// @brief idle 상태에서 Unicode 검사 정책을 선택한다. 비신뢰 수신 경계는 Strict 설정 성공을 확인해야 한다.
    bool set_string_validation(StringValidation policy) noexcept;
    /// @brief 현재 검사 정책. load/reset/borrow 이후에도 유지된다.
    StringValidation string_validation() const noexcept { return string_validation_; }
    /// @brief 생성 시 선택한 CDR 버전. 수신 프레이밍과 일치해야 한다.
    CdrVersion version() const noexcept { return version_; }
    /// @brief 생성 시 선택한 와이어 바이트 순서. 수신 프레이밍과 일치해야 한다.
    Endianness endianness() const noexcept { return endian_; }
    // Idle-only raw reset; nested bodies must use ScopedOrigin. A raw reset
    // during a transaction or scoped guard has no effect.
    /// @brief idle에서만 정렬 원점을 현재 위치로 변경한다. 실패는 보고하지 않는다.
    void reset_origin() noexcept;
    // Same idle-only operation, with explicit success/failure reporting.
    /// @brief 원점 변경 성공 여부 반환. 활성 가드가 있으면 false.
    bool try_reset_origin() noexcept;
    // Owned bytes only. Empty in borrowed mode; use input_data/input_size for readers.
    /// @brief 소유 바이트 벡터 참조. 저장소 변경 시 이전 주소의 수명을 보장하지 않는다.
    const std::vector<uint8_t>& bytes() const noexcept;
    /// @brief 현재 샘플 절대 커서(바이트).
    size_t position() const noexcept;
    /// @brief 활성 읽기 경계까지 남은 바이트.
    size_t remaining() const noexcept;
    /// @brief pos 절대 오프셋으로 이동한다. 가드 및 원점 범위 밖은 false.
    bool seek(size_t pos) noexcept;
    /// @brief 절대 end의 하위 읽기 범위를 추가한다. 깊이/범위 실패 false, 할당 예외 가능.
    bool push_read_limit(size_t end);
    /// @brief 현재 가드 하한보다 깊은 읽기 제한만 제거한다.
    void pop_read_limit() noexcept;
    /// @brief pos에 있는 기존 4바이트를 와이어 순서 value로 교체한다. 커서 불변.
    bool patch_u32(size_t pos, uint32_t value);
    // All guards must be destroyed in reverse construction order and before the buffer.
    // Commit only after nested guards have been destroyed.
    /// @brief 읽기 스트림 rollback용 RAII. 외부 목적지 데이터는 저장하지 않는다.
    class ReadTransaction {
    public:
        /// @brief b의 스트림 상태와 잔여 예산을 snapshot한다. b는 가드보다 오래 살아야 한다.
        explicit ReadTransaction(CdrBuffer& b) noexcept;
        /// @brief 미commit이면 스트림 복원. 항상 역순 소멸한다.
        ~ReadTransaction();
        /// @brief success와 가드 불변 조건이 모두 참이면 rollback 해제. false이면 복원 예정.
        bool commit(bool success) noexcept;
        /// @brief 동일 snapshot의 중복 소멸 방지를 위해 복사 금지.
        ReadTransaction(const ReadTransaction&)=delete;
        /// @brief 가드 복사 대입 금지.
        ReadTransaction& operator=(const ReadTransaction&)=delete;
    private:
        CdrBuffer& b_; size_t pos_,origin_,payload_end_,floor_,depth_,origin_depth_,read_depth_; detail::DecodeBudget::Snapshot budget_; bool active_=true;
    };
    // Decode into an isolated staging object; publish only after buffer commit.
    // Top-level only: an outer rollback cannot undo publication to destination.
    // Decoder must not mutate external state. Use an owning, non-aliasing T.
    // Direct object overlap is checked; indirect allocations owned by T must
    // not overlap the input (the generic template cannot inspect ownership).
    /// @brief 독립 임시 T에 복합 값을 해석하고 성공 시 destination에 원자적으로 반영한다.
    /// @param destination 독립 소유 객체. @param decoder (CdrBuffer&,T&) -> bool 콜백.
    /// @return 최상위 idle에서 해석 및 commit 성공 시 true. 예외 시 stream/destination 보존(콜백 계약 전제).
    template<class T,class Decoder>
    bool decode_atomic(T& destination,Decoder&& decoder) {
        // commit 후 publication이 실패하지 않도록 noexcept swap을 컴파일 시 요구한다.
        static_assert(std::is_nothrow_swappable_v<T>,"atomic publication requires noexcept swap");
        // 최상위에서만 가능하며 목적지 객체 자체와 입력/저장소의 교차를 금지한다.
        if(!idle()||aliases(std::addressof(destination),sizeof(destination)))return false;
        ReadTransaction tx(*this);
        if(!depth_valid())return false;
        // 기존 목적지에 직접 기록하지 않고 기본 생성된 독립 staging으로 해석한다.
        T staging{};
        // 콜백 실패나 예외 시 가드가 cursor/budget을 복원한다. 성공한 commit 후에만 swap한다.
        if(!tx.commit(std::forward<Decoder>(decoder)(*this,staging)))return false;
        using std::swap;
        swap(destination,staging);
        return true;
    }
    // Reusable top-level atomic decode. Both objects must own independent
    // storage, including all indirect allocations, disjoint from the sample.
    // Direct object overlap is rejected. The decoder must initialize the
    // complete logical staging value (including absent optional members),
    // and must not mutate destination or other external state. Failure or
    // exception leaves destination and stream unchanged; staging may change.
    // On success staging receives the old destination for the next decode.
    /// @brief 재사용 가능한 staging 객체로 원자적 디코딩. 두 객체와 모든 간접 할당은 독립이어야 한다.
    /// @param staging 실패해도 변경 가능. 성공 시 이전 destination을 받는다. @param decoder 완전한 논리값을 초기화할 콜백.
    template<class T,class Decoder>
    bool decode_atomic_with_staging(T& destination,T& staging,Decoder&& decoder) {
        static_assert(std::is_nothrow_swappable_v<T>,"atomic publication requires noexcept swap");
        // 주소 차이로 객체 자체의 overlap을 검출한다. 간접 소유 메모리는 호출자 계약이다.
        const auto d=reinterpret_cast<uintptr_t>(std::addressof(destination));
        const auto s=reinterpret_cast<uintptr_t>(std::addressof(staging));
        if(!idle()||(d>=s?d-s:s-d)<sizeof(T)||
           aliases(std::addressof(destination),sizeof(T))||
           aliases(std::addressof(staging),sizeof(T)))return false;
        // staging에만 변경을 허용하고 stream commit 후 noexcept swap으로 반영한다.
        ReadTransaction tx(*this);
        if(!depth_valid()||!tx.commit(std::forward<Decoder>(decoder)(*this,staging)))return false;
        using std::swap;
        swap(destination,staging);
        return true;
    }
    /// @brief 본문 범위의 임시 정렬 원점을 관리하는 RAII.
    class ScopedOrigin {
    public:
        /// @brief 현재 커서를 b의 임시 원점으로 설정한다.
        explicit ScopedOrigin(CdrBuffer& b) noexcept;
        /// @brief 이전 원점 복원. 역순 소멸 전제.
        ~ScopedOrigin();
        /// @brief 원점 가드 복사 금지.
        ScopedOrigin(const ScopedOrigin&)=delete;
        /// @brief 원점 가드 복사 대입 금지.
        ScopedOrigin& operator=(const ScopedOrigin&)=delete;
    private:
        CdrBuffer& b_; size_t origin_;
    };
    // Append-only transaction: callbacks must not patch earlier bytes or load a new buffer.
    /// @brief append-only 쓰기 rollback 가드. 기존 바이트 수정 금지.
    class WriteTransaction {
    public:
        /// @brief append 상태에서만 유효한 쓰기 가드를 생성한다. valid() 확인 필수.
        explicit WriteTransaction(CdrBuffer& b) noexcept;
        /// @brief 미commit append를 제거한다. 성공한 예약 용량까지 반환하지는 않는다.
        ~WriteTransaction();
        /// @brief 가드 생성 성공 여부.
        bool valid() const noexcept;
        /// @brief 하위 가드 종료 및 append 조건을 확인하고 성공을 확정한다.
        bool commit(bool success) noexcept;
        /// @brief 쓰기 가드 복사 금지.
        WriteTransaction(const WriteTransaction&)=delete;
        /// @brief 쓰기 가드 복사 대입 금지.
        WriteTransaction& operator=(const WriteTransaction&)=delete;
    private:
        CdrBuffer& b_; size_t pos_,origin_,floor_,origin_depth_,write_depth_; bool active_,valid_;
    };
    /// @brief 하위 읽기 범위 및 floor 보호용 RAII.
    class ScopedReadLimit {
    public:
        /// @brief 현재 위치부터 end까지 읽기 제한 생성. 할당 예외 가능.
        ScopedReadLimit(CdrBuffer& b,size_t end);
        /// @brief 활성 제한 제거, 이전 floor 복원.
        ~ScopedReadLimit();
        /// @brief 제한 가드 복사 금지.
        ScopedReadLimit(const ScopedReadLimit&)=delete;
        /// @brief 제한 가드 복사 대입 금지.
        ScopedReadLimit& operator=(const ScopedReadLimit&)=delete;
        /// @brief 제한 생성 성공 여부.
        bool valid() const noexcept;
    private:
        CdrBuffer& b_;
        bool active_;
        size_t depth_,floor_;
    };
private:
    struct Limit {size_t start,end;};
    // Common shallow nesting needs no heap allocation. Overflow storage is retained
    // across pops and loads. Only push_back may allocate.
    class LimitStack {
        static constexpr size_t inline_count=4;
        std::array<Limit,inline_count> local_{};
        std::vector<Limit> overflow_;
        size_t size_=0;
    public:
        /// @brief 논리 제한 깊이가 0인지 반환한다.
        bool empty() const noexcept {return size_==0;}
        /// @brief 논리 제한 깊이 반환. 확보된 overflow 용량과 다르다.
        size_t size() const noexcept {return size_;}
        /// @brief 최내측 제한 참조. 비어 있지 않아야 한다.
        const Limit& back() const noexcept {
            assert(size_);
            return size_<=inline_count?local_[size_-1]:overflow_[size_-inline_count-1];
        }
        /// @brief 제한 v 추가. 인라인 4개 초과 시 기존 overflow 원소 재사용 또는 할당.
        void push_back(Limit v){
            if(size_<inline_count)local_[size_]=v;
            else {
                const size_t i=size_-inline_count;
                // 할당 실패 시 논리 size는 증가하지 않는다.
                if(i==overflow_.size())overflow_.push_back(v);
                else overflow_[i]=v;
            }
            ++size_;
        }
        /// @brief 논리 깊이를 감소시킨다. 저장소는 재사용한다.
        void resize(size_t n) noexcept {assert(n<=size_);size_=n;}
        /// @brief 최내측 논리 제한 하나를 제거한다. 비어 있지 않아야 한다.
        void pop_back() noexcept {assert(size_);--size_;}
        /// @brief 모든 논리 제한 제거. 할당 용량 보존.
        void clear() noexcept {size_=0;}
    };
    LimitStack limits_;
    size_t payload_end_=SIZE_MAX, patch_floor_=0, limit_floor_=0;
    size_t read_depth_=0, write_depth_=0, origin_depth_=0;
    size_t max_depth_=128;
    detail::DecodeBudget budget_;
    // Only framing may change the sample boundary within a read transaction.
    friend bool write_encapsulation(CdrBuffer&,Encoding,WireContext);
    friend bool read_encapsulation(CdrBuffer&,WireContext,Encapsulation&);
    friend bool read_encapsulation(CdrBuffer&,WireContext,Encapsulation&,RtpsOptionsPolicy);
    friend class AggregateCodec;
    friend class Xcdr1Codec;
    friend class Xcdr2Codec;
    friend class CollectionCodec;
    friend class ValueCodec; // Composite source validation and bulk sequence charging.
    // Only called when the count field itself may grow storage. Preflight
    // the whole counted value before reserving, including source aliasing.
    /// @brief 길이 필드 성장 시 payload까지 한 번에 예약한다. 사전 검증된 width/bytes, append 가드 전용.
    bool reserve_counted_growth(const void* source,size_t bytes,size_t width);
    /// @brief split/shared 정책에 따라 bulk sequence 예산 차감.
    bool consume_bulk_sequence(size_t count,size_t bytes) noexcept;
    /// @brief 문자열 payload 바이트 예산 차감.
    bool consume_string_bytes(size_t bytes) noexcept;
    /// @brief 소유 할당 전체와 입력 범위의 겹침 검사.
    bool aliases_owned(const void*,size_t) const noexcept;
    /// @brief 소유 및 차용 입력 양쪽에 대한 겹침 검사.
    bool aliases(const void*,size_t) const noexcept;
    /// @brief idle 상태에서 샘플별 스트림 상태 초기화.
    void reset_sample_state() noexcept;
    /// @brief 폭에 따른 원점 상대 패딩 계산. 유효하지 않으면 false.
    bool padding(size_t width, size_t& pad) const noexcept;
    /// @brief 호스트와 와이어 순서가 다른지 확인한다.
    bool swap_needed() const noexcept;
    // Shared array engine; reverse each element iff the caller's representation
    // differs from the wire order. Only typed codecs may override host order.
    /// @brief 명시적 reverse로 배열 기록. width 및 전체 범위 검사 후 append.
    bool write_array_ordered(const void*,size_t count,size_t width,bool reverse);
    /// @brief 명시적 reverse로 배열 읽기. 전체 범위 검사 후 출력 반영.
    bool read_array_ordered(void*,size_t count,size_t width,bool reverse);
    // No-fail copy after full range/alias validation; count must be nonzero.
    /// @brief 사전 검증된 비중첩 대상에 복사하고 커서를 이동한다.
    void copy_validated_array(void*,size_t count,size_t width,size_t pad,bool reverse) noexcept;
    // Nonzero validated range, independent destination and sufficient capacity.
    // No allocation or writes beyond live vector elements.
    /// @brief 충분한 capacity를 가진 독립 vector에 검증된 sequence를 반영한다.
    void publish_validated_sequence(std::vector<uint8_t>&,size_t count,size_t width,size_t pad);
    // Fresh staging vector, nonzero count and prevalidated aligned wire range.
    // Allocation may throw; caller owns transaction and publication.
    /// @brief 빈 staging에 swapped sequence를 구성한다. 할당 예외 시 상위 가드가 복원한다.
    void copy_validated_swapped_sequence(std::vector<uint8_t>&,size_t count,size_t width,size_t pad);
    CdrVersion version_;
    Endianness endian_;
    StringValidation string_validation_=StringValidation::Basic;
    size_t limit_, pos_=0, origin_=0;
    std::vector<uint8_t> data_;
    const uint8_t* borrowed_data_=nullptr;
    size_t borrowed_size_=0;
    bool borrowed_=false;
};
}
