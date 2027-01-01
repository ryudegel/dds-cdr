// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include "CdrBuffer.h"
#include "CdrSizeCalculator.h"
#include <string>
#include <array>
#include <cstring>
#include <limits>
#include <optional>
namespace dds::cdr {
/// @brief CDR 기본 값과 문자열/배열/sequence 변환을 제공하는 정적 함수 집합.
/// @note 모든 bool 반환 API는 성공 여부이다. 할당 및 사용자 콜백 예외는 전파될 수 있다.
class ValueCodec {
public:
    static bool native_order(Endianness order) noexcept {
        const uint16_t one=1;
        const bool little=*reinterpret_cast<const unsigned char*>(&one)==1;
        return order==(little?Endianness::LITTLE:Endianness::BIG);
    }

    // Origin-zero, native-endian scalar body. The same calculator-derived
    // offsets drive reads and writes. No mutable cursor or caller offsets.
    template<size_t... Widths>
    class NativeLayout final {
        std::array<size_t,sizeof...(Widths)> offsets_{};
        size_t bytes_=0;
        template<class T>
        static void store(uint8_t* dst,T value) noexcept {
            if constexpr(std::is_same_v<T,bool>)*dst=value?1:0;
            else std::memcpy(dst,&value,sizeof(T));
        }
    public:
        explicit NativeLayout(CdrVersion version) {
            if(version!=CdrVersion::XCDR1 && version!=CdrVersion::XCDR2)return;
            CdrSizeCalculator calc(version,(std::numeric_limits<size_t>::max)());
            size_t i=0;
            for(auto width:std::array<size_t,sizeof...(Widths)>{Widths...}){
                if(!calc.scalar(width))return;
                offsets_[i++]=calc.size()-width;
            }
            bytes_=calc.size();
        }
        size_t size() const noexcept {return bytes_;}
        const auto& offsets() const noexcept {return offsets_;}

        // Values are captured before resizing, even for input from out.
        // vector<uint8_t>::resize has the strong guarantee. All following
        // stores are nonthrowing. Clear only padding on reused storage.
        template<class... T>
        bool write(std::vector<uint8_t>& out,size_t limit,T... values) const {
            static_assert(sizeof...(T)==sizeof...(Widths) && sizeof...(T)>0);
            static_assert(((Widths==(std::is_same_v<T,bool>?1:sizeof(T))) && ...));
            static_assert((((std::is_integral_v<T> && sizeof(T)<=8) ||
                (std::is_floating_point_v<T> && std::numeric_limits<T>::is_iec559 &&
                 (sizeof(T)==4 || sizeof(T)==8))) && ...));
            if(!bytes_ || bytes_>limit)return false;
            if(out.size()!=bytes_)out.resize(bytes_);
            auto* data=out.data();
            size_t i=0,end=0;
            const auto emit=[&](auto value,size_t width) noexcept {
                const size_t pos=offsets_[i++];
                if(pos>end)std::memset(data+end,0,pos-end);
                store(data+pos,value);
                end=pos+width;
            };
            (emit(values,Widths),...);
            return true;
        }
    };

    // Native-order scalar at a calculator-derived offset. The caller owns
    // padding and publication. Failure leaves the whole destination intact.
    template<class T>
    static bool write_native_at(uint8_t* data,size_t size,size_t offset,T value) noexcept {
        static_assert(std::is_same_v<T,bool> ||
            (std::is_integral_v<T> && (sizeof(T)==1 || sizeof(T)==2 || sizeof(T)==4 || sizeof(T)==8)) ||
            (std::is_floating_point_v<T> && std::numeric_limits<T>::is_iec559 &&
             (sizeof(T)==4 || sizeof(T)==8)), "fixed scalar required");
        if(!data || offset>=size)return false;
        if constexpr(std::is_same_v<T,bool>)data[offset]=value?1:0;
        else{
            if(sizeof(T)>size-offset)return false;
            std::memcpy(data+offset,&value,sizeof(T));
        }
        return true;
    }

    // Random access for validated native-order layouts. Offsets must come
    // from CdrSizeCalculator. No pointer to the borrowed range escapes.
    template<class T>
    static std::optional<T> read_native_at(const uint8_t* data,size_t size,size_t offset) noexcept {
        static_assert(std::is_same_v<T,bool> ||
            (std::is_integral_v<T> && (sizeof(T)==1 || sizeof(T)==2 || sizeof(T)==4 || sizeof(T)==8)) ||
            (std::is_floating_point_v<T> && std::numeric_limits<T>::is_iec559 &&
             (sizeof(T)==4 || sizeof(T)==8)), "fixed scalar required");
        if(!data || offset>=size)return std::nullopt;
        if constexpr(std::is_same_v<T,bool>){
            if(data[offset]>1)return std::nullopt;
            return data[offset]!=0;
        }else{
            if(sizeof(T)>size-offset)return std::nullopt;
            T value;
            std::memcpy(&value,data+offset,sizeof(T));
            return value;
        }
    }
    // Canonical IEEE binary128 bits, most significant byte first.
    /// @brief 호스트 long double과 무관한 16바이트 MSB-first IEEE binary128 비트 표현.
    using Float128=std::array<uint8_t,16>;
    /// @brief 실제 alias 타입 처리 함수. ctx는 호출자가 관리하며 읽기 콜백 출력은 staging을 사용한다.
    using AliasBody=bool (*)(CdrBuffer&,void*);
    /// @brief b에 canonical binary128 한 값을 기록한다.
    static bool write_float128(CdrBuffer&,const Float128&);
    /// @brief b에서 canonical binary128 한 값을 읽는다. 실패 시 기존 값 유지.
    static bool read_float128(CdrBuffer&,Float128&);
    // Arrays of canonical MSB-first IEEE binary128 values; no length prefix.
    // Same alignment and alias/bounds contract as the primitive array engine.
    /// @brief count개 binary128 기록. 입력은 독립 유효 범위이며 prefix가 없다.
    static bool write_float128_array(CdrBuffer&,const Float128*,size_t count);
    /// @brief count개 binary128 읽기. 출력은 쓰기 가능한 독립 범위여야 한다.
    static bool read_float128_array(CdrBuffer&,Float128*,size_t count);
    /// @brief bit_bound 1~32에 해당하는 signed 저장 폭으로 enum을 기록한다.
    static bool write_enum(CdrBuffer&,int32_t,unsigned bit_bound);
    /// @brief enum을 읽어 int32_t로 확장한다. 열거자 존재 여부는 호출자가 검사한다.
    static bool read_enum(CdrBuffer&,int32_t&,unsigned bit_bound);
    // Encode rejects out-of-bound API values; decode ignores unused wire bits.
    /// @brief bit_bound 1~64 안의 비트만 허용하여 기록한다.
    static bool write_bitmask(CdrBuffer&,uint64_t,unsigned bit_bound);
    /// @brief 선택 폭으로 읽고 미사용 상위 비트를 마스킹한다.
    static bool read_bitmask(CdrBuffer&,uint64_t&,unsigned bit_bound);
    /// @brief alias 실제 타입 쓰기 콜백을 트랜잭션으로 감싼다.
    static bool write_alias(CdrBuffer&,AliasBody,void*);
    /// @brief alias 실제 타입 읽기 콜백을 실행한다. 외부 출력 rollback은 콜백 책임이다.
    static bool read_alias(CdrBuffer&,AliasBody,void*);
    /// @brief bool을 0/1 한 바이트로 기록한다.
    static bool write_bool(CdrBuffer&,bool);
    /// @brief 0/1만 허용하여 bool을 읽는다. 실패 시 출력 보존.
    static bool read_bool(CdrBuffer&,bool&);
    // Standard string codecs expect valid UTF-8/UTF-16; Basic assumes it, Strict checks it.
    // Adapters receiving untrusted input must select Strict before decoding. Narrow bound is
    // bytes, wide bound is UTF-16 code units (adapter owns IDL bound policy).
    // Wide strings reject leading FEFF/FFFE and trailing NUL as wire markers;
    // interior NUL/FEFF are data. Narrow strings reject embedded NUL.
    /// @brief UTF-16 기록. bound는 코드 단위, 와이어 길이는 바이트이며 종결 NUL 미포함.
    static bool write_wstring(CdrBuffer&,const std::u16string&,size_t bound);
    /// @brief UTF-16 읽기. marker/범위/예산을 검증하고 Strict에서 서러게이트를 검사한다.
    static bool read_wstring(CdrBuffer&,std::u16string&,size_t bound);
    /// @brief UTF-8 기록. bound는 종결 NUL 제외 바이트 수이다.
    static bool write_string(CdrBuffer&,const std::string&,size_t bound);
    /// @brief UTF-8 읽기. bound/종결 NUL/예산 검증, Strict에서 인코딩 검증. 실패 시 출력 보존.
    static bool read_string(CdrBuffer&,std::string&,size_t bound);
    // Explicit legacy XCDR1/Classic CDR octet-string compatibility.
    // Byte bound, required final NUL, no embedded NUL; no transcoding.
    // Not an OMG XTypes UTF-8 codec. XCDR2 rejects this opt-in.
    // Basic standard strings still require valid UTF-8 by caller contract.
    /// @brief XCDR1 전용 레거시 octet 문자열 기록. Unicode 검사를 우회할 용도가 아니다.
    static bool write_raw_string(CdrBuffer&,const std::string&,size_t bound);
    /// @brief XCDR1 전용 레거시 octet 문자열 읽기. XCDR2에서 false.
    static bool read_raw_string(CdrBuffer&,std::string&,size_t bound);
    // Raw primitive array/sequence elements are host-endian byte representations,
    // including width=16. Use the typed Float128 APIs for canonical MSB-first bits.
    /// @brief count개 host-order 원소 기록. width는 1/2/4/8/16바이트, 길이 필드 없음.
    static bool write_primitive_array(CdrBuffer&,const void*,size_t count,size_t width);
    /// @brief 동일 폭의 배열을 독립 출력 범위로 읽는다. count*width바이트 필요.
    static bool read_primitive_array(CdrBuffer&,void*,size_t count,size_t width);
    /// @brief uint32 count prefix가 있는 배열 기록. bound는 원소 수이며 전체 범위를 먼저 검사한다.
    static bool write_primitive_sequence(CdrBuffer&,const void*,size_t count,size_t width,size_t bound);
    // Reuse destination capacity after complete validation; growth is staged.
    // Failure leaves destination unchanged. Outer transaction rollback does not
    // undo publication to caller-owned output; use decode_atomic staging.
    /// @brief primitive sequence를 host-order byte vector로 읽는다. bound는 원소 수, 실패 시 출력 유지.
    static bool read_primitive_sequence(CdrBuffer&,std::vector<uint8_t>&,size_t width,size_t bound);
private:
    /// @brief 표준 및 레거시 narrow writer 공통 내부 구현. utf8은 Unicode 검사 활성화 여부.
    static bool write_string_impl(CdrBuffer&,const std::string&,size_t,bool utf8);
    /// @brief 표준 및 레거시 narrow reader 공통 내부 구현. 예산/구조 검사는 항상 적용한다.
    static bool read_string_impl(CdrBuffer&,std::string&,size_t,bool utf8);
};
}
