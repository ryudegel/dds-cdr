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
enum class Endianness : uint8_t { LITTLE, BIG };
enum class StringValidation : uint8_t { Basic, Strict };
enum class CdrVersion : uint8_t { XCDR1, XCDR2 };
enum class WireContext : uint8_t;
enum class Encoding : uint8_t;
enum class RtpsOptionsPolicy : uint8_t;
struct Encapsulation;
class CdrBuffer {
public:
    explicit CdrBuffer(CdrVersion version, Endianness endian, size_t limit = 64u*1024u*1024u);
    CdrBuffer(const CdrBuffer&)=delete;
    CdrBuffer& operator=(const CdrBuffer&)=delete;
    bool idle() const noexcept {return !read_depth_&&!write_depth_&&!origin_depth_&&limits_.empty();}
    // Idle only; shrink the active sample boundary, never expand it until reset/rebind.
    bool set_payload_end(size_t end) noexcept;
    // Depth limits active transactions and read-limit scopes independently;
    // not an IDL schema-depth limit. Internal DHEADER parsing shares its
    // containing transaction. Adapters enforce schema depth separately.
    // Legacy shared element budget (including primitive sequence counts).
    bool configure_decode_limits(size_t max_elements,size_t max_depth) noexcept;
    // Independent callback/member count and dynamic payload byte budgets.
    // Strings charge encoded payload bytes (narrow includes terminator).
    // Legacy shared mode preserves element counting and uses the buffer byte
    // limit for cumulative string bytes, independent of primitive counts.
    bool configure_decode_budgets(size_t callback_elements,size_t bulk_bytes,size_t max_depth) noexcept;
    bool depth_valid() const noexcept {return !write_depth_&&read_depth_<=max_depth_;}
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
    bool load(const uint8_t* value, size_t count);
    // Non-owning, read-only sample. Caller must keep the entire input alive and
    // immutable until replaced/reset or this buffer is destroyed. No copy.
    // Rejects overlap with owned storage; nullptr is allowed only at size zero.
    bool borrow_input(const uint8_t* value,size_t count) noexcept;
    bool is_borrowed() const noexcept {return borrowed_;}
    // Active sample storage (owned or borrowed), including encapsulation.
    // Pointers are valid only under the storage lifetime contract.
    const uint8_t* input_data() const noexcept {return borrowed_?borrowed_data_:data_.data();}
    size_t input_size() const noexcept {return borrowed_?borrowed_size_:data_.size();}
    // Reserve total output capacity (not additional bytes); idle append position only.
    // These operations may throw on allocation failure, like write_bytes.
    bool reserve_output(size_t capacity);
    // Exchange a completed owned sample with a caller vector, then clear the
    // incoming storage and reset sample state. On an empty buffer, this adopts
    // the caller's reusable capacity. Caller receives the previous sample.
    // No byte copy/allocation. Idle append position only; borrowed mode denied.
    // The caller's previous contents are discarded on success, not on failure.
    bool exchange_output(std::vector<uint8_t>& output) noexcept;
    // Reset all sample state; retain configured limits and storage capacity.
    bool reset_output() noexcept;
    // Reset sample state and release owned byte storage. Idle only.
    bool release_storage() noexcept;
    // Idle-only policy; retained across sample resets. Basic assumes valid Unicode.
    // Untrusted network input requires Strict before decoding; adapters must
    // explicitly select their trust policy, including on reused buffers.
    bool set_string_validation(StringValidation policy) noexcept;
    StringValidation string_validation() const noexcept { return string_validation_; }
    CdrVersion version() const noexcept { return version_; }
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
