#include "dds/cdr/CdrBuffer.h"
#include <algorithm>
#include <cstring>
#include <limits>
#ifdef _MSC_VER
#include <intrin.h>
#endif
namespace dds::cdr {
/// @brief 버전 v, 와이어 순서 e, 최대 샘플 바이트 limit를 설정한다. 초기 예산은 limit를 사용한다.
CdrBuffer::CdrBuffer(CdrVersion v, Endianness e, size_t limit):budget_(limit),version_(v),endian_(e),limit_(limit){}
/// @brief idle 상태에서 유효한 Unicode 정책만 반영한다. 실패 시 기존 정책을 유지한다.
bool CdrBuffer::set_string_validation(StringValidation policy) noexcept {
    if(!idle()||(policy!=StringValidation::Basic&&policy!=StringValidation::Strict))return false;
    string_validation_=policy;return true;
}
namespace {
/// @brief 두 바이트 범위의 교차 여부. 빈 범위는 겹치지 않는다. 실제 접근 가능성 검사는 호출자 책임.
bool ranges_overlap(const void* p,size_t n,const void* storage,size_t size) noexcept {
    if(!n||!p||!size||!storage)return false;
    const auto q=reinterpret_cast<uintptr_t>(p);
    const auto base=reinterpret_cast<uintptr_t>(storage);
    // 끝 주소를 직접 더하지 않고 시작점 차이를 비교하여 uintptr_t overflow를 피한다.
    return q>=base ? q-base<size : base-q<n;
}
}
namespace {
/// @brief 폭 w의 정렬 패딩 p(바이트)를 원점 기준으로 계산한다. 허용되지 않은 폭/원점이면 false.
inline bool scalar_padding(size_t pos,size_t origin,CdrVersion version,size_t w,size_t& p) noexcept {
    if(pos<origin)return false;
    if(w!=1 && w!=2 && w!=4 && w!=8 && w!=16) return false;
    // XCDR2는 최대 4바이트, XCDR1은 최대 8바이트 정렬을 적용한다(폭 16도 동일 상한).
    const size_t a=std::min(w,version==CdrVersion::XCDR2?size_t(4):size_t(8));
    // 정렬값은 2의 거듭제곱이므로 unsigned 모듈러 연산으로 다음 정렬점까지 거리를 얻는다.
    p=(size_t(0)-(pos-origin))&(a-1);
    return true;
}
}
// Public and internal entry points use the same alignment rules.
bool CdrBuffer::padding(size_t w,size_t& p) const noexcept {
    return scalar_padding(pos_,origin_,version_,w,p);
}
/// @brief 호스트 바이트 순서와 와이어 순서가 다른지 반환한다.
bool CdrBuffer::swap_needed() const noexcept {
    const uint16_t one=1;
    // uint8_t로 객체 표현을 읽어 호스트 순서를 확인한다. 와이어 순서와 XOR 비교한다.
    return (*reinterpret_cast<const uint8_t*>(&one)==1)!=(endian_==Endianness::LITTLE);
}
namespace {
/// @brief 16비트 값의 두 바이트를 교환한다. 비트 자체의 순서는 유지한다.
inline uint16_t reverse_bits_by_byte(uint16_t v) noexcept {
#if defined(_MSC_VER)
    return _byteswap_ushort(v);
#else
    return static_cast<uint16_t>((v>>8)|(v<<8));
#endif
}
/// @brief 32비트 값의 바이트 순서를 뒤집는다. 컴파일러 intrinsic 또는 portable 식 사용.
inline uint32_t reverse_bits_by_byte(uint32_t v) noexcept {
#if defined(_MSC_VER)
    return _byteswap_ulong(v);
#elif defined(__GNUC__) || defined(__clang__)
    return __builtin_bswap32(v);
#else
    // 각 바이트를 분리하여 반대 위치로 옮긴다. unsigned 연산이므로 부호 확장하지 않는다.
    return (v>>24)|((v>>8)&0x0000ff00u)|((v<<8)&0x00ff0000u)|(v<<24);
#endif
}
/// @brief 64비트 값의 바이트 순서를 뒤집는다.
inline uint64_t reverse_bits_by_byte(uint64_t v) noexcept {
#if defined(_MSC_VER)
    return _byteswap_uint64(v);
#elif defined(__GNUC__) || defined(__clang__)
    return __builtin_bswap64(v);
#else
    // portable 경로는 두 32비트 절반을 각각 변환하고 절반의 위치도 교환한다.
    return (uint64_t{reverse_bits_by_byte(static_cast<uint32_t>(v))}<<32)
         | reverse_bits_by_byte(static_cast<uint32_t>(v>>32));
#endif
}
/// @brief n개 UInt 폭 원소를 각각 역순 복사한다. 사전 검증된 비중첩 범위 전용.
template<class UInt>
void copy_swapped(uint8_t* dst,const uint8_t* src,size_t n) noexcept {
    for(size_t i=0;i<n;++i){
        UInt x;
        // 실제 UInt 객체에 memcpy하므로 비정렬 입력 및 타입 aliasing 문제를 피한다.
        std::memcpy(&x,src+i*sizeof(UInt),sizeof(UInt));
        x=reverse_bits_by_byte(x);
        // 변환된 객체 표현만 대상 바이트 범위로 복사한다.
        std::memcpy(dst+i*sizeof(UInt),&x,sizeof(UInt));
    }
}
// memcpy loads/stores accept unaligned caller and wire addresses. Aliasing,
// bounds and the remaining cursor contract are enforced at each caller.
/// @brief 폭 2/4/8/16 원소별 Endian 변환. 호출자가 범위/폭/비중첩을 사전 검증한다.
void copy_endian_array(uint8_t* dst,const uint8_t* src,size_t n,size_t width) noexcept {
    switch(width){
    case 2: copy_swapped<uint16_t>(dst,src,n);break;
    case 4: {
        // Reverse each 4-byte unit without reversing the order of adjacent units.
        // 두 32비트 원소를 한 번에 처리하되 원소 배열 순서까지 뒤집지 않는다.
        const size_t pairs=n/2;
        for(size_t i=0;i<pairs;++i){
            uint64_t x;
            std::memcpy(&x,src+8*i,8);
            x=reverse_bits_by_byte(x);
            // 64비트 bswap으로 바뀐 두 원소 위치를 다시 교환한다.
            x=(x>>32)|(x<<32);
            std::memcpy(dst+8*i,&x,8);
        }
        // 홀수 개이면 마지막 32비트 원소만 별도로 변환한다.
        if(n%2)copy_swapped<uint32_t>(dst+8*pairs,src+8*pairs,1);
        break;
    }
    case 8: copy_swapped<uint64_t>(dst,src,n);break;
    case 16:
        for(size_t i=0;i<n;++i){
            // 16바이트 원소는 두 64비트 부분을 읽고 각각 역순으로 변환한다.
            uint64_t lo,hi;
            std::memcpy(&lo,src+16*i,8);
            std::memcpy(&hi,src+16*i+8,8);
            lo=reverse_bits_by_byte(lo);
            hi=reverse_bits_by_byte(hi);
            // 두 부분의 위치도 교환해야 전체 16바이트 순서가 반전된다.
            std::memcpy(dst+16*i,&hi,8);
            std::memcpy(dst+16*i+8,&lo,8);
        }
        break;
    }
}
// padding()이 허용한 폭만 전달된다. 고정 길이 memcpy는 비정렬 주소와
// 부동소수점 비트열을 그대로 지원하며 가변 길이 복사 호출을 피한다.
inline void copy_scalar(uint8_t* dst,const uint8_t* src,size_t width,bool reverse) noexcept {
    if(reverse && width!=1){
        copy_endian_array(dst,src,1,width);
        return;
    }
    switch(width){
    case 1: *dst=*src;break;
    case 2: std::memcpy(dst,src,2);break;
    case 4: std::memcpy(dst,src,4);break;
    case 8: std::memcpy(dst,src,8);break;
    case 16: std::memcpy(dst,src,16);break;
    }
}
/// @brief 사전 검증된 대용량 배열을 append한다. n=원소 수, w=폭, p=패딩, limit=상한. 할당 예외 전파.
// Keep the large scratch frame out of the hot small-array writer. This is a
// compiler hint only; semantics and portability do not depend on inlining.
#if defined(_MSC_VER)
__declspec(noinline)
#elif defined(__GNUC__) || defined(__clang__)
__attribute__((noinline))
#endif
void append_large_array(std::vector<uint8_t>& data,const uint8_t* src,size_t n,size_t w,size_t p,bool native,size_t limit){
    // 전체 필요 크기와 곱셈은 호출자가 검사한 상태이다. 여기서는 실제 할당 용량만 확인한다.
    const size_t pos=data.size(),end=pos+p+n*w;
    if(end>data.capacity()){
        const size_t cap=std::min(limit,data.max_size());
        // 상한 안에서 기하급수적 성장을 적용하여 잦은 재할당을 줄인다. 뺄셈 비교로 두 배 overflow 방지.
        const size_t growth=pos>cap-pos?cap:pos*2;
        data.reserve(std::max(end,growth));
    }
    // 정렬 패딩만 0으로 생성한다. native payload는 insert로 live 원소를 만든다.
    data.resize(pos+p,0);
    if(native){data.insert(data.end(),src,src+n*w);return;}
    // 비native 데이터는 4KiB 스택 청크로 변환하여 전체 임시 배열 할당을 피한다.
    constexpr size_t chunk_bytes=4096;
    std::array<uint8_t,chunk_bytes> chunk;
    const size_t per_chunk=chunk_bytes/w;
    for(size_t done=0;done<n;){
        // 마지막 청크가 짧더라도 완전한 원소 단위로 변환한다.
        const size_t count=std::min(per_chunk,n-done);
        copy_endian_array(chunk.data(),src+done*w,count,w);
        // 이미 확보한 용량에 변환 결과를 append한다. 원본과 대상은 비중첩이다.
        data.insert(data.end(),chunk.data(),chunk.data()+count*w);
        done+=count;
    }
}
}
/// @brief 길이 필드와 payload의 성장 할당을 한 번으로 합친다. 유효 append 트랜잭션 전용.
bool CdrBuffer::reserve_counted_growth(const void* source,size_t bytes,size_t width){
    // Caller holds a valid append transaction. Only coalesce the two
    // allocations when the aligned four-byte count would itself grow.
    size_t p=0;
    const size_t cap=std::min(limit_,data_.max_size());
    // 4바이트 길이 필드와 패딩이 상한 안에 있는지 덧셈 전에 검사한다.
    if(!padding(4,p)||pos_>cap||p>cap-pos_||4>cap-pos_-p)return false;
    const size_t header=pos_+p+4;
    // 길이 필드가 이미 들어갈 용량이면 기존 빠른 경로 유지. 빈 payload에는 추가 예약 불필요.
    if(header<=data_.capacity()||!bytes)return true;
    const size_t a=std::min(width,version_==CdrVersion::XCDR2?size_t(4):size_t(8));
    // 길이 필드 뒤의 원점 상대 정렬을 계산한다.
    const size_t gap=(size_t(0)-(header-origin_))&(a-1);
    // 전체 payload의 상한 및 alias를 재할당 전에 검사한다. bytes/width는 호출자가 검증한다.
    if(gap>cap-header||bytes>cap-header-gap||!source||aliases(source,bytes))return false;
    const size_t end=header+gap+bytes;
    const size_t growth=pos_>cap-pos_?cap:pos_*2;
    // 필요 크기 이상을 예약하되 size/cursor는 바꾸지 않는다. bad_alloc 전파.
    data_.reserve(std::max(end,growth));
    return true;
}
/// @brief 호스트 순서 배열 v의 n개 원소(폭 w 바이트)를 정렬하여 기록한다.
bool CdrBuffer::write_array(const void* v,size_t n,size_t w){
    return write_array_ordered(v,n,w,swap_needed());
}
/// @brief 명시적 reverse 정책으로 배열 기록. 성공 시 패딩+payload만큼 이동, 실패 시 false 또는 할당 예외.
bool CdrBuffer::write_array_ordered(const void* v,size_t n,size_t w,bool reverse){
    size_t p=0;
    // 차용/읽기 제한/비append 상태 및 잘못된 폭을 거부한다. 0개에도 폭 검사는 적용된다.
    if(borrowed_||!padding(w,p)||(!v&&n)||(read_depth_||payload_end_!=SIZE_MAX||!limits_.empty())||pos_!=data_.size()||pos_>limit_)return false;
    if(!n)return true;
    // 곱셈 전에 남은 바이트를 폭으로 나누어 overflow와 샘플 초과를 동시에 차단한다.
    if(p>limit_-pos_||n>(limit_-pos_-p)/w)return false;
    const size_t len=n*w;
    const auto* src=static_cast<const uint8_t*>(v);
    // 재할당 후 원본이 무효화되거나 겹쳐 복사되는 경우를 방지한다.
    if(aliases(v,len))return false;
    const bool native=!reverse||w==1;
    // No alignment gap: append directly instead of zero-initializing the
    // entire payload and immediately overwriting it. insert on byte storage
    // preserves the old sample on allocation failure; aliasing checked above.
    // native이며 패딩이 없으면 payload 전체를 zero-init 없이 insert한다.
    if(native&&p==0){
        data_.insert(data_.end(),src,src+len);
        pos_+=len;return true;
    }
    // Keep native reserved padding optimization separate from the swapped
    // path. Both small paths use a single resize; large growth delegates to
    // the existing chunk helper. This is a branch-layout experiment only.
    if(native){
        // 용량이 충분하면 패딩만 resize한 뒤 데이터를 append한다.
        if(p+len<=data_.capacity()-pos_){
            data_.resize(pos_+p,0);
            data_.insert(data_.end(),src,src+len);
        // 16KiB 이상 성장 경로는 한 번 예약하고 chunk helper로 처리한다.
        }else if(len>=16384){
            if(pos_+p+len>data_.max_size())return false;
            append_large_array(data_,src,n,w,p,true,limit_);
        }else{
            // 작은 데이터는 resize 후 memcpy하는 간단한 경로를 유지한다.
            data_.resize(pos_+p+len,0);
            std::memcpy(data_.data()+pos_+p,src,len);
        }
    }else{
        // Endian 변환이 필요하면 대용량은 청크, 소용량은 직접 변환한다.
        if(len>=16384){
            if(pos_+p+len>data_.max_size())return false;
            append_large_array(data_,src,n,w,p,false,limit_);
        }else{
            data_.resize(pos_+p+len,0);
            copy_endian_array(data_.data()+pos_+p,src,n,w);
        }
    }
    // 복사가 완료된 뒤 커서를 갱신한다. 가드가 있으면 상위 실패 시 append 범위가 복원된다.
    pos_+=p+len;return true;
}
/// @brief 와이어 배열을 호스트 순서로 읽는다. v는 n*w바이트 쓰기 가능한 독립 범위.
bool CdrBuffer::read_array(void* v,size_t n,size_t w){
    return read_array_ordered(v,n,w,swap_needed());
}
/// @brief 명시적 reverse 정책의 배열 읽기. 검사 실패 시 출력/커서 불변.
bool CdrBuffer::read_array_ordered(void* v,size_t n,size_t w,bool reverse){
    size_t p=0;
    if(!depth_valid()||!padding(w,p)||(!v&&n))return false;
    if(!n)return true;
    // 활성 read limit 안에서 패딩과 payload를 검사한다. 곱셈 전 나눗셈 검사.
    if(p>remaining()||n>(remaining()-p)/w)return false;
    if(aliases(v,n*w))return false;
    // 전체 검증이 끝난 뒤에만 출력에 복사한다.
    copy_validated_array(v,n,w,p,reverse);return true;
}
/// @brief 사전 검증된 배열 복사와 커서 이동. n>0, 유효 비중첩 범위 전용.
void CdrBuffer::copy_validated_array(void* v,size_t n,size_t w,size_t p,bool reverse) noexcept {
    const size_t len=n*w;
    const auto* src=input_data()+pos_+p;
    auto* dst=static_cast<uint8_t*>(v);
    // Endian 차이가 없으면 전체 memcpy, 차이가 있으면 원소별 변환한다.
    if(!reverse||w==1)std::memcpy(dst,src,len);
    else copy_endian_array(dst,src,n,w);
    pos_+=p+len;
}
/// @brief 용량이 충분한 byte vector에 검증된 sequence를 반영한다. 호출자가 크기/alias 검사 완료.
void CdrBuffer::publish_validated_sequence(std::vector<uint8_t>& out,size_t n,size_t w,size_t p){
    const size_t len=n*w;
    assert(n&&len<=out.capacity());
    const bool native=w==1||!swap_needed();
    // 이미 live 원소가 충분하면 크기를 줄이고 직접 덮어쓴다.
    if(len<=out.size()){
        out.resize(len);
        copy_validated_array(out.data(),n,w,p,!native);
    // native 성장 재사용은 clear+insert로 payload zero-init을 피한다.
    }else if(native){
        const auto* first=input_data()+pos_+p;
        // C++17 insert constructs live uint8_t elements; capacity suffices.
        out.clear();
        out.insert(out.end(),first,first+len);
        pos_+=p+len;
    // swapped 대용량은 재사용 용량 내 청크 변환으로 처리한다.
    }else if(len>=16384){
        out.clear();
        append_large_array(out,input_data()+pos_+p,n,w,0,false,len);
        pos_+=p+len;
    }else{
        // 작은 swapped 데이터는 live 원소를 만든 후 변환한다.
        out.resize(len);
        copy_validated_array(out.data(),n,w,p,true);
    }
}
/// @brief 빈 staging vector에 검증된 swapped sequence를 생성한다. 할당 예외는 상위 트랜잭션에 전파.
void CdrBuffer::copy_validated_swapped_sequence(std::vector<uint8_t>& out,size_t n,size_t w,size_t p){
    assert(out.empty());
    const size_t len=n*w;
    if(len>=16384){
        // Same bounded chunk conversion as the large writer, but no padding
        // in the host-order result. All size and alias checks precede this.
        append_large_array(out,input_data()+pos_+p,n,w,0,false,len);
        pos_+=p+len;
    }else{
        out.resize(len);
        copy_validated_array(out.data(),n,w,p,true);
    }
}
/// @brief 폭 w의 scalar를 정렬해 기록한다. v는 유효한 호스트 표현. 성공 시 true, 할당 예외 전파.
bool CdrBuffer::write_scalar(const void* v,size_t w){
    size_t p;
    // 읽기/차용/범위/append 조건을 검사한 뒤에만 저장소를 확장한다.
    if(borrowed_ || !v || !scalar_padding(pos_,origin_,version_,w,p) || (read_depth_||payload_end_!=SIZE_MAX||!limits_.empty()) || pos_!=data_.size() || pos_>limit_ || p>limit_-pos_ || w>limit_-pos_-p) return false;
    // Owned append excludes borrowed mode. Check the entire allocation before growth.
    if(ranges_overlap(v,w,data_.data(),data_.capacity()))return false;
    // 폭 1은 정렬 간격이 없으므로 한 번의 append로 끝낸다.
    if(w==1){
        data_.push_back(*static_cast<const uint8_t*>(v));
        ++pos_;return true;
    }
    // 패딩과 값의 live 바이트를 생성한다. 패딩은 0으로 기록한다.
    data_.resize(pos_+p+w,0);
    auto* dst=data_.data()+pos_+p;
    copy_scalar(dst,static_cast<const uint8_t*>(v),w,swap_needed());
    pos_+=p+w;return true;
}
/// @brief 폭 w의 scalar를 읽는다. 전체 검사 전에는 외부 v에 기록하지 않는다.
bool CdrBuffer::read_scalar(void* v,size_t w){
    size_t p;
    // 가드 깊이, 출력 alias, 정렬, 활성 범위 순으로 확인한다. 실패 시 출력 및 커서 보존.
    if(!depth_valid() || !v || !scalar_padding(pos_,origin_,version_,w,p))return false;
    // Borrowed input can coexist with retained owned capacity.
    if(ranges_overlap(v,w,data_.data(),data_.capacity()) ||
       (borrowed_ && ranges_overlap(v,w,borrowed_data_,borrowed_size_)))return false;
    const size_t available=remaining();
    if(p>available || w>available-p)return false;
    const auto* src=input_data()+pos_+p;
    copy_scalar(static_cast<uint8_t*>(v),src,w,swap_needed());
    pos_+=p+w;return true;
}
/// @brief 정렬 없는 n바이트를 append한다. 유효한 내부 live self-subrange도 지원한다.
bool CdrBuffer::write_bytes(const uint8_t* v,size_t n){
    if(borrowed_||(read_depth_||payload_end_!=SIZE_MAX||!limits_.empty()) || pos_!=data_.size() || pos_>limit_ || n>limit_-pos_ || (!v && n)) return false;
    if(n){
        // 소유 저장소와 겹치면 전체 원본이 live 범위인지 확인한다. 여유 capacity는 원본으로 사용할 수 없다.
        if(aliases(v,n)){
            const auto q=reinterpret_cast<uintptr_t>(v),base=reinterpret_cast<uintptr_t>(data_.data());
            if(q<base||q-base>data_.size()||n>data_.size()-(q-base))return false;
            // 재할당이 발생하더라도 상대 오프셋으로 원본을 복원할 수 있다.
            const size_t offset=q-base;
            // Resize constructs live byte objects and may relocate storage.
            // Recover the source from its offset, not the invalidated pointer.
            // The appended destination is disjoint from the old live range.
            data_.resize(pos_+n);
            // 기존 live 범위와 새 append 범위는 겹치지 않으므로 memcpy가 안전하다.
            std::memcpy(data_.data()+pos_,data_.data()+offset,n);
        }else data_.insert(data_.end(),v,v+n);
    }
    pos_+=n; return true;
}
/// @brief 정렬 없는 n바이트 읽기. 범위/alias 위반 시 false이며 커서/출력 불변.
bool CdrBuffer::read_bytes(uint8_t* v,size_t n){
    if(!depth_valid() || n>remaining() || (!v && n) || aliases(v,n)) return false;
    if(n) std::memmove(v,input_data()+pos_,n);
    pos_+=n; return true;
}
/// @brief idle일 때 원점을 현재 위치로 변경한다. 실패는 호출자에게 반환하지 않는다.
void CdrBuffer::reset_origin() noexcept {(void)try_reset_origin();}
/// @brief idle일 때만 원점을 현재 위치로 설정하고 true를 반환한다.
bool CdrBuffer::try_reset_origin() noexcept {if(!idle())return false;origin_=pos_;return true;}
/// @brief 소유 벡터 참조. 차용 시 빈 벡터이며 활성 입력과 구분한다.
const std::vector<uint8_t>& CdrBuffer::bytes() const noexcept {return data_;}
/// @brief 샘플 시작 기준 절대 커서(바이트)를 반환한다.
size_t CdrBuffer::position() const noexcept {return pos_;}
/// @brief 활성 제한 끝까지 읽을 수 있는 바이트 수를 반환한다.
size_t CdrBuffer::remaining() const noexcept {
    // 중첩 read limit가 있으면 최내측 경계를, 아니면 payload와 실제 크기의 최소값을 사용한다.
    const size_t end=limits_.empty()?std::min(input_size(),payload_end_):limits_.back().end;
    return pos_<=end?end-pos_:0;
}
/// @brief 절대 위치 p로 이동한다. 원점/읽기 경계/쓰기 append 제약을 지켜야 한다.
bool CdrBuffer::seek(size_t p) noexcept {
    const size_t end=limits_.empty()?std::min(input_size(),payload_end_):limits_.back().end;
    if(p<origin_ || p>end || (write_depth_&&p!=data_.size()) || (!limits_.empty()&&p<limits_.back().start)) return false;
    pos_=p; return true;
}
/// @brief 현재 위치에서 절대 end까지 읽기 제한을 추가한다. 실패 시 상태 유지, 할당 예외 가능.
bool CdrBuffer::push_read_limit(size_t end){
    if(!depth_valid()||limits_.size()>=max_depth_||end<pos_ || end-pos_>remaining()) return false;
    // 새 제한은 기존 활성 범위 안에 포함되어야 한다. LimitStack은 4개까지 인라인 저장한다.
    limits_.push_back({pos_,end}); return true;
}
/// @brief 현재 가드가 소유한 하한보다 깊은 제한만 제거한다.
void CdrBuffer::pop_read_limit() noexcept {if(limits_.size()>limit_floor_) limits_.pop_back();}
/// @brief 이미 생성된 4바이트 위치 p에 와이어 순서 uint32를 기록한다. 이전 트랜잭션의 바이트는 보호한다.
bool CdrBuffer::patch_u32(size_t p,uint32_t v){
    // patch_floor 이전 및 실제 live 범위 밖은 거부한다. 커서는 변경하지 않는다.
    if(borrowed_||read_depth_||payload_end_!=SIZE_MAX||p<patch_floor_||!limits_.empty() || p>data_.size() || data_.size()-p<4) return false;
    if(swap_needed())v=reverse_bits_by_byte(v);
    std::memcpy(data_.data()+p,&v,4); return true;
}
/// @brief 소유 벡터의 전체 할당 범위(capacity 포함)와의 alias 검사.
bool CdrBuffer::aliases_owned(const void* p,size_t n) const noexcept {
    return ranges_overlap(p,n,data_.data(),data_.capacity());
}
/// @brief 소유 저장소와 활성 차용 입력 양쪽에 대한 alias 검사.
bool CdrBuffer::aliases(const void* p,size_t n) const noexcept {
    return aliases_owned(p,n)||(borrowed_&&ranges_overlap(p,n,borrowed_data_,borrowed_size_));
}
/// @brief idle에서 payload 끝을 축소한다. 기존 끝을 확대하거나 커서 이전으로 이동할 수 없다.
bool CdrBuffer::set_payload_end(size_t end) noexcept {
    if(read_depth_||write_depth_||origin_depth_||!limits_.empty()||end<pos_||end>std::min(input_size(),payload_end_))return false;
    payload_end_=end;return true;
}
/// @brief shared 원소 예산과 깊이(1~128)를 설정한다. 문자열 바이트 상한은 샘플 limit.
bool CdrBuffer::configure_decode_limits(size_t elements,size_t depth) noexcept {
    if(!idle()||!depth||depth>128)return false;
    budget_.configure_shared(elements,limit_);max_depth_=depth;return true;
}
/// @brief split 작업 수/바이트/깊이 상한을 독립 설정하고 잔여량을 초기화한다.
bool CdrBuffer::configure_decode_budgets(size_t elements,size_t bytes,size_t depth) noexcept {
    if(!idle()||!depth||depth>128)return false;
    budget_.configure_split(elements,bytes);max_depth_=depth;return true;
}
/// @brief 읽기 깊이가 유효할 때 작업 수 n을 소비한다.
bool CdrBuffer::consume_elements(size_t n) noexcept {
    return depth_valid()&&budget_.consume_elements(n);
}
/// @brief 현재 정책에 따라 bulk count 또는 payload bytes를 차감한다.
bool CdrBuffer::consume_bulk_sequence(size_t count,size_t bytes) noexcept {
    return depth_valid()&&budget_.consume_bulk(count,bytes);
}
/// @brief 문자열 payload bytes를 차감한다. 부족하면 false이고 차감하지 않는다.
bool CdrBuffer::consume_string_bytes(size_t bytes) noexcept {
    return depth_valid()&&budget_.consume_bytes(bytes);
}
/// @brief 읽기 트랜잭션 생성. 커서/원점/경계/제한 깊이/잔여 예산을 snapshot한다.
CdrBuffer::ReadTransaction::ReadTransaction(CdrBuffer& b) noexcept:b_(b),pos_(b.pos_),origin_(b.origin_),payload_end_(b.payload_end_),floor_(b.limit_floor_),depth_(b.limits_.size()),origin_depth_(b.origin_depth_),read_depth_(b.read_depth_),budget_(b.budget_.snapshot()){
    // 현재 read depth를 증가시키고 기존 제한을 제거할 수 없도록 floor를 설정한다.
    ++b_.read_depth_;b_.limit_floor_=depth_;
}
/// @brief 미commit이면 스트림 snapshot을 복원한다. 외부 객체는 복원하지 않는다.
CdrBuffer::ReadTransaction::~ReadTransaction(){
    // 제한 stack을 기존 논리 깊이로 축소하며 할당하지 않는다. 예산도 복원한다.
    if(active_){b_.pos_=pos_;b_.origin_=origin_;b_.payload_end_=payload_end_;b_.limits_.resize(depth_);b_.budget_.restore(budget_);}
    // 성공/실패 모두 상위 가드의 floor와 depth를 되돌린다.
    b_.limit_floor_=floor_;--b_.read_depth_;
}
/// @brief success 및 가드 불변 조건이 충족되면 rollback을 해제한다. false이면 소멸 시 복원.
bool CdrBuffer::ReadTransaction::commit(bool success) noexcept{
    // 하위 원점/읽기 제한/트랜잭션이 모두 닫힌 경우만 commit한다.
    if(success&&active_&&b_.depth_valid()&&b_.limits_.size()==depth_&&b_.origin_depth_==origin_depth_&&b_.read_depth_==read_depth_+1){active_=false;return true;}return false;
}
/// @brief 현재 커서를 임시 원점으로 설정하고 이전 원점을 보존한다.
CdrBuffer::ScopedOrigin::ScopedOrigin(CdrBuffer& b) noexcept:b_(b),origin_(b.origin_){++b_.origin_depth_;b_.origin_=b_.pos_;}
/// @brief 가드 소멸 시 이전 원점 복원. 가드는 역순으로 소멸해야 한다.
CdrBuffer::ScopedOrigin::~ScopedOrigin(){b_.origin_=origin_;--b_.origin_depth_;}
/// @brief append 전용 쓰기 트랜잭션. 유효한 소유 버퍼 및 깊이에서만 활성화한다.
CdrBuffer::WriteTransaction::WriteTransaction(CdrBuffer& b) noexcept:b_(b),pos_(b.pos_),origin_(b.origin_),floor_(b.patch_floor_),origin_depth_(b.origin_depth_),write_depth_(b.write_depth_),active_(!b.borrowed_&&!b.read_depth_&&b.payload_end_==SIZE_MAX&&b.limits_.empty()&&b.pos_==b.data_.size()&&b.write_depth_<b.max_depth_),valid_(active_){
    // 이 트랜잭션 시작 이전 바이트를 patch할 수 없도록 하한을 설정한다.
    if(valid_){++b_.write_depth_;b_.patch_floor_=pos_;}
}
/// @brief 미commit 유효 가드는 append 범위를 제거하고 원점을 복원한다. 확보 용량은 남을 수 있다.
CdrBuffer::WriteTransaction::~WriteTransaction(){
    if(valid_){if(active_){b_.data_.resize(pos_);b_.pos_=pos_;b_.origin_=origin_;}b_.patch_floor_=floor_;--b_.write_depth_;}
}
/// @brief 생성 시 쓰기 가드 활성화에 성공했는지 반환한다.
bool CdrBuffer::WriteTransaction::valid() const noexcept{return valid_;}
/// @brief append 상태와 하위 가드 소멸이 확인되면 commit한다. 실패 시 소멸 rollback 유지.
bool CdrBuffer::WriteTransaction::commit(bool success) noexcept{
    if(success&&valid_&&active_&&b_.pos_==b_.data_.size()&&b_.origin_depth_==origin_depth_&&b_.write_depth_==write_depth_+1){active_=false;return true;}return false;
}
/// @brief 절대 end를 가진 읽기 제한 RAII. 성공 여부는 valid()로 확인하며 할당 예외 전파.
CdrBuffer::ScopedReadLimit::ScopedReadLimit(CdrBuffer& b,size_t end):b_(b),active_(b.push_read_limit(end)),depth_(b.limits_.size()),floor_(b.limit_floor_){if(active_)b_.limit_floor_=depth_;}
/// @brief 활성 제한을 제거하고 이전 floor를 복원한다. 역순 소멸 전제.
CdrBuffer::ScopedReadLimit::~ScopedReadLimit(){if(active_){b_.limits_.resize(depth_-1);b_.limit_floor_=floor_;}}
/// @brief 제한 가드 생성 성공 여부 반환.
bool CdrBuffer::ScopedReadLimit::valid() const noexcept{return active_;}
}
