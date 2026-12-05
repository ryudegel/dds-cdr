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
    bool write_array(const void*,size_t count,size_t width);
    bool read_array(void*,size_t count,size_t width);
    // Scalar source/destination must not alias internal storage, including spare capacity.
    bool write_scalar(const void* value, size_t width);
    bool read_scalar(void* value, size_t width);
    bool write_bytes(const uint8_t* value, size_t count);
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
    /// @brief 현재 CDR 버전(프레이밍 해석에 의해 변경될 수 있음).
    CdrVersion version() const noexcept { return version_; }
    /// @brief 현재 와이어 바이트 순서(프레이밍 해석에 의해 변경될 수 있음).
    Endianness endianness() const noexcept { return endian_; }
    // Idle-only raw reset; nested bodies must use ScopedOrigin. A raw reset
    // during a transaction or scoped guard has no effect.
    void reset_origin() noexcept;
    // Same idle-only operation, with explicit success/failure reporting.
    bool try_reset_origin() noexcept;
    // Owned bytes only. Empty in borrowed mode; use input_data/input_size for readers.
    const std::vector<uint8_t>& bytes() const noexcept;
    size_t position() const noexcept;
    size_t remaining() const noexcept;
    bool seek(size_t pos) noexcept;
    bool push_read_limit(size_t end);
    void pop_read_limit() noexcept;
    bool patch_u32(size_t pos, uint32_t value);
    // All guards must be destroyed in reverse construction order and before the buffer.
    // Commit only after nested guards have been destroyed.
    class ReadTransaction {
    public:
        explicit ReadTransaction(CdrBuffer& b) noexcept;
        ~ReadTransaction();
        bool commit(bool success) noexcept;
        ReadTransaction(const ReadTransaction&)=delete;
        ReadTransaction& operator=(const ReadTransaction&)=delete;
    private:
        CdrBuffer& b_; size_t pos_,origin_,payload_end_,floor_,depth_,origin_depth_,read_depth_; detail::DecodeBudget::Snapshot budget_; bool active_=true;
    };
    // Decode into an isolated staging object; publish only after buffer commit.
    // Top-level only: an outer rollback cannot undo publication to destination.
    // Decoder must not mutate external state. Use an owning, non-aliasing T.
    // Direct object overlap is checked; indirect allocations owned by T must
    // not overlap the input (the generic template cannot inspect ownership).
    template<class T,class Decoder>
    bool decode_atomic(T& destination,Decoder&& decoder) {
        static_assert(std::is_nothrow_swappable_v<T>,"atomic publication requires noexcept swap");
        if(!idle()||aliases(std::addressof(destination),sizeof(destination)))return false;
        ReadTransaction tx(*this);
        if(!depth_valid())return false;
        T staging{};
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
    template<class T,class Decoder>
    bool decode_atomic_with_staging(T& destination,T& staging,Decoder&& decoder) {
        static_assert(std::is_nothrow_swappable_v<T>,"atomic publication requires noexcept swap");
        const auto d=reinterpret_cast<uintptr_t>(std::addressof(destination));
        const auto s=reinterpret_cast<uintptr_t>(std::addressof(staging));
        if(!idle()||(d>=s?d-s:s-d)<sizeof(T)||
           aliases(std::addressof(destination),sizeof(T))||
           aliases(std::addressof(staging),sizeof(T)))return false;
        ReadTransaction tx(*this);
        if(!depth_valid()||!tx.commit(std::forward<Decoder>(decoder)(*this,staging)))return false;
        using std::swap;
        swap(destination,staging);
        return true;
    }
    class ScopedOrigin {
    public:
        explicit ScopedOrigin(CdrBuffer& b) noexcept;
        ~ScopedOrigin();
        ScopedOrigin(const ScopedOrigin&)=delete;
        ScopedOrigin& operator=(const ScopedOrigin&)=delete;
    private:
        CdrBuffer& b_; size_t origin_;
    };
    // Append-only transaction: callbacks must not patch earlier bytes or load a new buffer.
    class WriteTransaction {
    public:
        explicit WriteTransaction(CdrBuffer& b) noexcept;
        ~WriteTransaction();
        bool valid() const noexcept;
        bool commit(bool success) noexcept;
        WriteTransaction(const WriteTransaction&)=delete;
        WriteTransaction& operator=(const WriteTransaction&)=delete;
    private:
        CdrBuffer& b_; size_t pos_,origin_,floor_,origin_depth_,write_depth_; bool active_,valid_;
    };
    class ScopedReadLimit {
    public:
        ScopedReadLimit(CdrBuffer& b,size_t end);
        ~ScopedReadLimit();
        ScopedReadLimit(const ScopedReadLimit&)=delete;
        ScopedReadLimit& operator=(const ScopedReadLimit&)=delete;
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
        bool empty() const noexcept {return size_==0;}
        size_t size() const noexcept {return size_;}
        const Limit& back() const noexcept {
            assert(size_);
            return size_<=inline_count?local_[size_-1]:overflow_[size_-inline_count-1];
        }
        void push_back(Limit v){
            if(size_<inline_count)local_[size_]=v;
            else {
                const size_t i=size_-inline_count;
                if(i==overflow_.size())overflow_.push_back(v);
                else overflow_[i]=v;
            }
            ++size_;
        }
        void resize(size_t n) noexcept {assert(n<=size_);size_=n;}
        void pop_back() noexcept {assert(size_);--size_;}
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
    bool reserve_counted_growth(const void* source,size_t bytes,size_t width);
    bool consume_bulk_sequence(size_t count,size_t bytes) noexcept;
    bool consume_string_bytes(size_t bytes) noexcept;
    bool aliases_owned(const void*,size_t) const noexcept;
    bool aliases(const void*,size_t) const noexcept;
    void reset_sample_state() noexcept;
    bool padding(size_t width, size_t& pad) const noexcept;
    bool swap_needed() const noexcept;
    // Shared array engine; reverse each element iff the caller's representation
    // differs from the wire order. Only typed codecs may override host order.
    bool write_array_ordered(const void*,size_t count,size_t width,bool reverse);
    bool read_array_ordered(void*,size_t count,size_t width,bool reverse);
    // No-fail copy after full range/alias validation; count must be nonzero.
    void copy_validated_array(void*,size_t count,size_t width,size_t pad,bool reverse) noexcept;
    // Nonzero validated range, independent destination and sufficient capacity.
    // No allocation or writes beyond live vector elements.
    void publish_validated_sequence(std::vector<uint8_t>&,size_t count,size_t width,size_t pad);
    // Fresh staging vector, nonzero count and prevalidated aligned wire range.
    // Allocation may throw; caller owns transaction and publication.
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
