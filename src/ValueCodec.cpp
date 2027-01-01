// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/detail/UnicodeValidation.h"
#include <limits>
#include <cstring>
#include <algorithm>
namespace dds::cdr {
namespace {
/// @brief 지원 원소 폭(바이트)을 검사한다. 1/2/4/8/16만 허용한다.
bool valid_width(size_t w){return w==1||w==2||w==4||w==8||w==16;}
/// @brief n개 원소의 전체 크기 곱셈이 size_t 범위인지 검사한다. 폭 검사를 먼저 하여 0으로 나누지 않는다.
bool valid_count(size_t n,size_t w){return valid_width(w)&&n<=std::numeric_limits<size_t>::max()/w;}
}
/// @brief bool을 호스트 표현과 무관하게 정확히 0 또는 1의 한 바이트로 기록한다.
bool ValueCodec::write_bool(CdrBuffer& b,bool v){const uint8_t x=v?1:0;return b.write_scalar(&x,1);}
/// @brief 0/1만 bool로 읽는다. 실패 시 출력 v와 스트림을 보존한다.
bool ValueCodec::read_bool(CdrBuffer& b,bool& v){
    // 출력이 활성 입력 또는 소유 저장소와 겹치지 않아야 한다.
    if(b.aliases(&v,sizeof(v)))return false;
    // 잘못된 bool 값도 읽기 위치를 되돌릴 수 있게 가드를 생성한다.
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    uint8_t x=0;
    // 임시 값 검증 및 커밋이 성공한 뒤에만 외부 bool을 변경한다.
    if(!b.read_scalar(&x,1)||x>1||!tx.commit(true))return false;
    v=x!=0;return true;
}
/// @brief 표준 UTF-8 문자열을 기록한다. bound는 NUL을 제외한 바이트 수이다.
bool ValueCodec::write_string(CdrBuffer& b,const std::string& s,size_t bound){
    // Basic은 인코딩 유효성을 호출자가 보장하고 Strict는 직접 검사한다.
    return write_string_impl(b,s,bound,b.string_validation()==StringValidation::Strict);
}
/// @brief XCDR1 전용 레거시 octet 문자열을 기록한다. Unicode 변환은 하지 않는다.
bool ValueCodec::write_raw_string(CdrBuffer& b,const std::string& s,size_t bound){
    return b.version()==CdrVersion::XCDR1&&write_string_impl(b,s,bound,false);
}
/// @brief 공통 narrow writer. utf8은 인코딩 검사 여부이며 구조 검사는 항상 적용한다.
bool ValueCodec::write_string_impl(CdrBuffer& b,const std::string& s,size_t bound,bool utf8){
    // 길이 필드와 본문 전체를 하나의 쓰기 Transaction으로 묶는다.
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    return tx.commit([&]()->bool{
    // bound와 uint32 길이 범위, 내장 NUL 또는 UTF-8 유효성을 할당 전에 검사한다.
    if(s.size()>bound||s.size()>=std::numeric_limits<uint32_t>::max()||(utf8?!detail::valid_utf8_string(s.data(),s.size()):std::memchr(s.data(),0,s.size())!=nullptr))return false;
    // 와이어 길이는 마지막 NUL을 포함한다. 앞선 상한 검사로 덧셈과 축소 변환이 안전하다.
    const uint32_t n=static_cast<uint32_t>(s.size()+1);
    // 길이 필드도 성장해야 할 때만 전체 길이 및 payload의 단일 예약을 시도한다.
    if(b.data_.capacity()-b.pos_<7&&!b.reserve_counted_growth(s.c_str(),n,1))return false;
    // 정렬된 4바이트 길이와 종결 NUL을 포함한 문자열 바이트를 순서대로 기록한다.
    return b.write_scalar(&n,4)&&b.write_bytes(reinterpret_cast<const uint8_t*>(s.c_str()),n);
    }());
}
/// @brief 표준 UTF-8 문자열을 읽는다. 실패 시 s를 유지한다. bound 단위는 바이트이다.
bool ValueCodec::read_string(CdrBuffer& b,std::string& s,size_t bound){
    return read_string_impl(b,s,bound,b.string_validation()==StringValidation::Strict);
}
/// @brief XCDR1 레거시 octet 문자열 읽기. Strict라도 Unicode 검사는 생략하는 별도 API이다.
bool ValueCodec::read_raw_string(CdrBuffer& b,std::string& s,size_t bound){
    return b.version()==CdrVersion::XCDR1&&read_string_impl(b,s,bound,false);
}
/// @brief 공통 narrow reader. 인코딩 검사 옵션과 관계없이 길이/종결자/예산을 검증한다.
bool ValueCodec::read_string_impl(CdrBuffer& b,std::string& s,size_t bound,bool utf8){
    // 객체 자체와 capacity+1의 전체 저장 영역 alias 및 길이 overflow를 검사한다.
    if(b.aliases(&s,sizeof(s))||s.capacity()==std::numeric_limits<size_t>::max()||b.aliases(s.data(),s.capacity()+1))return false;
    // 실패나 할당 예외 시 길이 필드 읽기와 예산 차감을 복원한다.
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    uint32_t n=0;
    // 길이 0은 불허한다. 종결자를 제외한 bound, 읽기 범위 및 NUL 포함 바이트 예산을 검사한다.
    if(!b.read_scalar(&n,4)||!n||n-1>bound||n>b.remaining()||!b.consume_string_bytes(n))return false;
    // 검증된 입력의 현재 위치를 char 바이트 표현으로 참조한다.
    const char* p=reinterpret_cast<const char*>(b.input_data()+b.position());
    // 마지막 NUL 및 본문 인코딩/내장 NUL 검사 완료 전에는 출력을 수정하지 않는다.
    if(p[n-1]!='\0'||(utf8?!detail::valid_utf8_string(p,n-1):std::memchr(p,0,n-1)!=nullptr))return false;
    // 기존 capacity가 충분하면 임시 문자열 대신 재사용한다.
    if(n-1<=s.capacity()){
        // Fully validated, independent input. Seek before publication; no
        // callbacks or scope changes remain, so commit cannot fail.
        // basic_string::assign has a strong exception guarantee; if it
        // throws, the active transaction restores cursor and budget.
        // 커서 이동 실패 가능성을 출력 갱신 전에 제거한다.
        if(!b.seek(b.position()+n))return false;
        // 할당 예외에 대비해 Transaction이 활성인 상태에서 assign을 수행한다.
        s.assign(p,n-1);
        return tx.commit(true);
    }
    // 성장 시 독립 임시 객체를 먼저 완성하여 기존 출력을 유지한다.
    std::string tmp(p,n-1);
    // 커서와 예산을 확정한 후 noexcept swap으로 결과를 공개한다.
    if(!b.seek(b.position()+n)||!tx.commit(true))return false;
    s.swap(tmp);return true;
}
/// @brief 길이 필드 없는 primitive 배열을 기록한다. n은 원소 수, w는 바이트 폭이다.
bool ValueCodec::write_primitive_array(CdrBuffer& b,const void* v,size_t n,size_t w){
    // 곱셈 overflow, 지원 폭 및 NULL 입력을 검사한다. 빈 배열은 NULL 허용이다.
    if(!valid_count(n,w)||(!v&&n))return false;
    return b.write_array(v,n,w);
}
/// @brief primitive 배열을 읽는다. v는 n*w바이트의 독립 쓰기 가능 범위여야 한다.
bool ValueCodec::read_primitive_array(CdrBuffer& b,void* v,size_t n,size_t w){
    // 최소 필요 길이를 검사하고 실제 정렬과 alias 검사는 배열 엔진에 위임한다.
    if(!valid_count(n,w)||(!v&&n)||n*w>b.remaining())return false;
    return b.read_array(v,n,w);
}
/// @brief 원소 수가 앞에 붙는 primitive sequence를 기록한다. bound는 원소 수이다.
bool ValueCodec::write_primitive_sequence(CdrBuffer& b,const void* v,size_t n,size_t w,size_t bound){
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    return tx.commit([&]()->bool{
    // 전체 source 범위와 count의 uint32 상한을 예약 및 쓰기 전에 검사한다.
    if(!valid_count(n,w)||n>bound||n>std::numeric_limits<uint32_t>::max()||(!v&&n)||b.aliases(v,n*w))return false;
    const uint32_t count=static_cast<uint32_t>(n);
    // count와 payload가 두 번 할당되지 않도록 성장 조건에서 선예약한다.
    if(b.data_.capacity()-b.pos_<7&&!b.reserve_counted_growth(v,n*w,w))return false;
    return b.write_scalar(&count,4)&&write_primitive_array(b,v,n,w);
    }());
}
/// @brief primitive sequence를 호스트 순서의 바이트 벡터로 읽는다. 실패 시 출력과 예산을 보존한다.
bool ValueCodec::read_primitive_sequence(CdrBuffer& b,std::vector<uint8_t>& v,size_t w,size_t bound){
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    // Publishing by swap must not free or modify the active borrowed sample.
    // 출력 벡터 또는 그 capacity 영역이 활성 입력을 소유하면 swap/resize로 무효화될 수 있으므로 거부한다.
    if(b.aliases(&v,sizeof(v))||b.aliases(v.data(),v.capacity()))return false;
    uint32_t n=0;
    // 와이어 count, 원소 폭, bound 및 곱셈을 검증한다.
    if(!valid_width(w)||!b.read_scalar(&n,4)||n>bound||!valid_count(n,w))return false;
    const size_t len=static_cast<size_t>(n)*w;
    size_t pad=0;
    // A zero-count array has no alignment gap. Otherwise validate the entire
    // aligned wire range before budget charging or allocating a destination.
    // 빈 배열에는 패딩이 없다. 나머지는 뺄셈 형태의 검사로 범위 overflow를 방지한다.
    if(n&&(!b.padding(w,pad)||pad>b.remaining()||len>b.remaining()-pad))return false;
    // 현재 split/shared 정책에 맞게 원소 수 또는 payload 바이트 예산을 소비한다.
    if(!b.consume_bulk_sequence(n,len))return false;
    // Commit before publishing to a non-aliasing destination. Reused
    // storage never grows beyond capacity; uint8_t operations cannot throw.
    // capacity 내 재사용은 uint8_t 연산이 예외를 던지지 않으므로 커밋 후 공개해도 안전하다.
    if(len<=v.capacity()){
        if(!tx.commit(true))return false;
        if(!n){v.clear();return true;}
        // 검증된 범위를 복사하며 필요 시 원소별 Endian 변환을 하고 커서를 진행한다.
        b.publish_validated_sequence(v,n,w,pad);
        return true;
    }
    // Growth retains staging, so allocation failure preserves destination
    // and rolls back cursor/budget. Native input needs no zero-filled vector.
    // 호스트 순서와 같거나 1바이트 원소라면 입력 범위 생성으로 별도 초기화를 피한다.
    if(w==1||!b.swap_needed()){
        const auto* first=b.input_data()+b.position()+pad;
        // 성장 할당이 실패해도 외부 벡터는 아직 바뀌지 않았다.
        std::vector<uint8_t> tmp(first,first+len);
        if(!b.seek(b.position()+pad+len)||!tx.commit(true))return false;
        v.swap(tmp);return true;
    }
    // Swapped growth: reuse the already validated range rather than repeat
    // the array checks, and avoid a zero-filled large staging allocation.
    std::vector<uint8_t> tmp;
    // 반대 Endian은 검증된 원소 범위를 staging 벡터로 변환한다.
    b.copy_validated_swapped_sequence(tmp,n,w,pad);
    if(!tx.commit(true))return false;
    v.swap(tmp);return true;
}
/// @brief UTF-16 문자열을 기록한다. bound는 코드 단위 수, 와이어 길이는 바이트 수이다.
bool ValueCodec::write_wstring(CdrBuffer& b,const std::u16string& s,size_t bound){
    CdrBuffer::WriteTransaction tx(b);
    // Transaction 유효성, 코드 단위 bound, 2배 길이 상한 및 marker/인코딩을 함께 검사한다.
    if(!tx.valid()||s.size()>bound||s.size()>std::numeric_limits<uint32_t>::max()/2u||!detail::valid_utf16_string(s,b.string_validation()==StringValidation::Strict))return false;
    // 와이어에는 BOM이나 종결 NUL을 추가하지 않는다. 길이는 2*코드 단위 수이다.
    const uint32_t n=static_cast<uint32_t>(s.size()*2u);
    if(b.data_.capacity()-b.pos_<7&&!b.reserve_counted_growth(s.data(),n,2))return false;
    // 길이와 정렬된 2바이트 배열을 기록하고 전체 성공을 커밋한다.
    return tx.commit(b.write_scalar(&n,4)&&b.write_array(s.data(),s.size(),2));
}
/// @brief UTF-16 문자열을 읽는다. 실패 시 s를 보존하고 성장 할당 예외는 전파한다.
bool ValueCodec::read_wstring(CdrBuffer& b,std::u16string& s,size_t bound){
    // 객체 및 종결자 포함 capacity 전체 alias와 크기 산술 안전성을 검사한다.
    if(b.aliases(&s,sizeof(s))||s.capacity()>=std::numeric_limits<size_t>::max()/sizeof(char16_t)||
       b.aliases(s.data(),(s.capacity()+1)*sizeof(char16_t)))return false;
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    uint32_t n=0;
    // 홀수 바이트 길이는 거부한다. bound는 n/2 코드 단위로 비교하고 예산은 n바이트로 소비한다.
    if(!b.read_scalar(&n,4)||n%2||n/2>bound||n>b.remaining()||!b.consume_string_bytes(n))return false;
    const size_t count=n/2;
    // 빈 wide 문자열은 길이 0을 허용한다. 성공 확정 후 기존 문자열을 비운다.
    if(!count){if(!tx.commit(true))return false;s.clear();return true;}
    size_t pad=0;
    // 실제 정렬 후 payload 범위 전체가 읽기 경계 안에 있어야 한다.
    if(!b.padding(2,pad)||pad>b.remaining()||n>b.remaining()-pad)return false;
    // Reject malformed wire data before allocating or publishing, even when
    // the caller's destination has insufficient capacity. The input remains
    // immutable for the entire read; no typed view of wire bytes is formed.
    const auto* first=b.input_data()+b.position()+pad;
    // 와이어를 typed char16_t 포인터로 읽지 않고 바이트 단위 검증한다. 잘못된 입력에는 할당하지 않는다.
    if(!detail::valid_utf16_wire(first,count,b.endianness()==Endianness::LITTLE,b.string_validation()==StringValidation::Strict))return false;
    // 충분한 capacity에서는 기존 문자열을 재사용한다.
    if(count<=s.capacity()){
        // Resize has strong exception guarantee; the only subsequent
        // operations are a validated copy and transaction commit.
        // C++17에서 생성된 char16_t 원소에만 복사할 수 있도록 resize한다.
        s.resize(count);
        // 이미 검증한 와이어 범위를 호스트 순서로 복사한다. 이후 가드 상태는 변경되지 않는다.
        b.copy_validated_array(s.data(),count,2,pad,b.swap_needed());
        return tx.commit(true);
    }
    // 성장은 실제 char16_t 객체를 가진 임시 문자열에서 수행한다. 직접 wire 캐스팅은 하지 않는다.
    std::u16string tmp(count,u'\0');
    b.copy_validated_array(tmp.data(),count,2,pad,b.swap_needed());
    // 커밋이 성공하면 swap으로 새 값을 공개한다.
    if(!tx.commit(true))return false;
    s.swap(tmp);return true;
}
// binary128 표현에 추가 패딩이 없음을 컴파일 시 확인한다.
static_assert(sizeof(ValueCodec::Float128)==16,"Float128 requires contiguous 16-byte representation");
/// @brief canonical MSB-first IEEE binary128 비트 16바이트를 기록한다. 수치 변환은 하지 않는다.
bool ValueCodec::write_float128(CdrBuffer& b,const Float128& bits){
    return write_float128_array(b,&bits,1);
}
/// @brief 와이어 binary128을 canonical 비트 배열로 읽는다. 실패 시 출력 유지.
bool ValueCodec::read_float128(CdrBuffer& b,Float128& bits){
    return read_float128_array(b,&bits,1);
}
/// @brief 길이 없는 canonical binary128 배열을 기록한다. count는 값 개수이다.
bool ValueCodec::write_float128_array(CdrBuffer& b,const Float128* bits,size_t count){
    // Canonical memory is always big-endian, independent of host CPU.
    // 메모리 표현은 항상 BE이므로 CPU Endian이 아니라 와이어 LE일 때만 뒤집는다.
    return b.write_array_ordered(bits,count,16,b.endianness()==Endianness::LITTLE);
}
/// @brief 길이 없는 binary128 배열 읽기. bits는 count개 독립 출력 원소여야 한다.
bool ValueCodec::read_float128_array(CdrBuffer& b,Float128* bits,size_t count){
    return b.read_array_ordered(bits,count,16,b.endianness()==Endianness::LITTLE);
}
/// @brief enum 값을 bit_bound에 따른 1/2/4바이트 signed 정수로 기록한다.
bool ValueCodec::write_enum(CdrBuffer& b,int32_t v,unsigned bits){
    // bit_bound는 1~32. 개별 enum 상수 유효성은 스키마 어댑터가 판단한다.
    if(!bits||bits>32)return false;
    // 선택한 signed 저장 폭 범위를 검사한 후 축소 변환한다. bit_bound 자체로 값을 마스킹하지 않는다.
    if(bits<=8){if(v<-128||v>127)return false;const auto x=static_cast<int8_t>(v);return b.write_scalar(&x,1);}
    if(bits<=16){if(v<-32768||v>32767)return false;const auto x=static_cast<int16_t>(v);return b.write_scalar(&x,2);}
    return b.write_scalar(&v,4);
}
/// @brief enum 저장 폭으로 읽고 int32_t로 부호 확장한다. 스키마 열거자 검사는 하지 않는다.
bool ValueCodec::read_enum(CdrBuffer& b,int32_t& v,unsigned bits){
    // 폭 및 출력 alias 검사를 읽기 전에 완료한다.
    if(!bits||bits>32||b.aliases(&v,sizeof(v)))return false;
    if(bits<=8){int8_t x=0;if(!b.read_scalar(&x,1))return false;v=x;return true;}
    if(bits<=16){int16_t x=0;if(!b.read_scalar(&x,2))return false;v=x;return true;}
    return b.read_scalar(&v,4);
}
/// @brief bitmask를 1/2/4/8바이트 unsigned 값으로 기록한다. 선언 범위 밖의 비트는 거부한다.
bool ValueCodec::write_bitmask(CdrBuffer& b,uint64_t v,unsigned bits){
    // 64비트 shift는 정의되지 않으므로 bits<64에서만 상위 비트 검사를 수행한다.
    if(!bits||bits>64||(bits<64&&(v>>bits)))return false;
    if(bits<=8){const auto x=static_cast<uint8_t>(v);return b.write_scalar(&x,1);}
    if(bits<=16){const auto x=static_cast<uint16_t>(v);return b.write_scalar(&x,2);}
    if(bits<=32){const auto x=static_cast<uint32_t>(v);return b.write_scalar(&x,4);}
    return b.write_scalar(&v,8);
}
/// @brief bitmask를 읽고 미사용 상위 비트를 제거한다. 실패 시 v 보존.
bool ValueCodec::read_bitmask(CdrBuffer& b,uint64_t& v,unsigned bits){
    if(!bits||bits>64||b.aliases(&v,sizeof(v)))return false;
    // 임시 값 x로 읽으며 스트림 복원용 가드를 유지한다.
    CdrBuffer::ReadTransaction tx(b);if(!b.depth_valid())return false;uint64_t x=0;
    if(bits<=8){uint8_t t=0;if(!b.read_scalar(&t,1))return false;x=t;}
    else if(bits<=16){uint16_t t=0;if(!b.read_scalar(&t,2))return false;x=t;}
    else if(bits<=32){uint32_t t=0;if(!b.read_scalar(&t,4))return false;x=t;}
    else if(!b.read_scalar(&x,8))return false;
    // DDS-XTypes 1.3 Table 33: unused wire bits have unspecified state.
    // Table 33의 미사용 비트는 unspecified이므로 디코딩 시 오류가 아니라 마스킹한다.
    if(bits<64)x&=(uint64_t{1}<<bits)-1;
    // 검증된 결과를 커밋한 뒤 출력에 대입한다.
    if(!tx.commit(true))return false;
    v=x;return true;
}
/// @brief alias의 실제 타입 쓰기를 콜백으로 실행한다. ctx의 수명은 호출자 책임이다.
bool ValueCodec::write_alias(CdrBuffer& b,AliasBody fn,void* ctx){
    // 별도 alias 헤더 없이 내부 타입을 기록하며 실패 시 전체 쓰기를 복원한다.
    CdrBuffer::WriteTransaction tx(b);return tx.valid()&&fn&&tx.commit(fn(b,ctx));
}
/// @brief alias 실제 타입 읽기를 콜백에 위임한다. 외부 상태는 콜백 또는 staging이 관리한다.
bool ValueCodec::read_alias(CdrBuffer& b,AliasBody fn,void* ctx){
    // NULL 콜백과 읽기 깊이를 검사하고 false/예외 시 스트림을 복원한다.
    CdrBuffer::ReadTransaction tx(b);return b.depth_valid()&&fn&&tx.commit(fn(b,ctx));
}
}
