// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include <dds/serialization/SerializationPlan.h>
#include <cstring>
#include <limits>

namespace dds::serialization {
namespace detail {
template<class T> constexpr Kind primitive_kind() {
    if constexpr (std::is_same_v<T,int8_t>) return Kind::I8;
    else if constexpr (std::is_same_v<T,uint8_t>) return Kind::U8;
    else if constexpr (std::is_same_v<T,char>) return Kind::Char8;
    else if constexpr (std::is_same_v<T,int16_t>) return Kind::I16;
    else if constexpr (std::is_same_v<T,uint16_t>) return Kind::U16;
    else if constexpr (std::is_same_v<T,int32_t>) return Kind::I32;
    else if constexpr (std::is_same_v<T,uint32_t>) return Kind::U32;
    else if constexpr (std::is_same_v<T,int64_t>) return Kind::I64;
    else if constexpr (std::is_same_v<T,uint64_t>) return Kind::U64;
    else if constexpr (std::is_same_v<T,float>) return Kind::F32;
    else if constexpr (std::is_same_v<T,double>) return Kind::F64;
    else if constexpr (std::is_same_v<T,char16_t>) return Kind::Char16;
    else static_assert(!std::is_same_v<T,T>, "unsupported bulk primitive element");
}
}
// Borrowed contiguous views. Rebind after container resize/move; no ownership.
// char represents Char8; uint8_t represents U8/octet.
class PrimitiveReadView {
public:
    template<class T,size_t N> static PrimitiveReadView array(const std::array<T,N>& v) {
        return {detail::primitive_kind<T>(),false,v.data(),N};
    }
    template<class T,size_t N> static PrimitiveReadView array(const T (&v)[N]) {
        return {detail::primitive_kind<T>(),false,v,N};
    }
    template<class T> static PrimitiveReadView array(const std::vector<T>& v) {
        return {detail::primitive_kind<T>(),false,v.data(),v.size()};
    }
    template<class T> static PrimitiveReadView sequence(const std::vector<T>& v) {
        return {detail::primitive_kind<T>(),true,v.data(),v.size()};
    }
    Kind element() const noexcept { return element_; }
    bool is_sequence() const noexcept { return sequence_; }
    const void* data() const noexcept { return data_; }
    size_t count() const noexcept { return count_; }
private:
    PrimitiveReadView(Kind k,bool seq,const void* p,size_t n):element_(k),sequence_(seq),data_(p),count_(n) {}
    Kind element_; bool sequence_; const void* data_; size_t count_;
};
class PrimitiveWriteView {
public:
    template<class T,size_t N> static PrimitiveWriteView array(std::array<T,N>& v) {
        return {detail::primitive_kind<T>(),v.data(),N,nullptr,nullptr};
    }
    template<class T,size_t N> static PrimitiveWriteView array(T (&v)[N]) {
        return {detail::primitive_kind<T>(),v,N,nullptr,nullptr};
    }
    template<class T> static PrimitiveWriteView array(std::vector<T>& v) {
        return {detail::primitive_kind<T>(),v.data(),v.size(),nullptr,nullptr};
    }
    template<class T> static PrimitiveWriteView sequence(std::vector<T>& v) {
        return {detail::primitive_kind<T>(),&v,0,&publish<T>,&aliases<T>};
    }
    Kind element() const noexcept { return element_; }
    bool is_sequence() const noexcept { return publish_ != nullptr; }
    void* array_data() const noexcept { return is_sequence()?nullptr:target_; }
    size_t count() const noexcept { return count_; }
    // Only a sequence<uint8_t> can use the core byte-vector destination directly.
    Octets* octet_sequence() const noexcept {
        return is_sequence() && element_ == Kind::U8 ? static_cast<Octets*>(target_) : nullptr;
    }
    bool publish_bytes(const Octets& bytes) const { return publish_ && publish_(target_,bytes); }
    bool aliases_input(const cdr::CdrBuffer& b) const noexcept { return aliases_ && aliases_(target_,b); }
private:
    using Publish=bool (*)(void*,const Octets&);
    using Aliases=bool (*)(void*,const cdr::CdrBuffer&) noexcept;
    PrimitiveWriteView(Kind k,void* p,size_t n,Publish pub,Aliases alias):element_(k),target_(p),count_(n),publish_(pub),aliases_(alias) {}
    template<class T> static bool publish(void* p,const Octets& bytes) {
        if (bytes.size()%sizeof(T)) return false;
        auto& v=*static_cast<std::vector<T>*>(p);
        const size_t n=bytes.size()/sizeof(T);
        if(n>v.max_size()) return false;
        v.resize(n);
        if(!bytes.empty()) std::memcpy(v.data(),bytes.data(),bytes.size());
        return true;
    }
    template<class T> static bool aliases(void* p,const cdr::CdrBuffer& b) noexcept {
        const auto& v=*static_cast<const std::vector<T>*>(p);
        // The framework always borrows the complete input. Check overlap
        // against that range before resizing or publishing the typed vector.
        if(!b.is_borrowed() || v.capacity()>std::numeric_limits<size_t>::max()/sizeof(T)) return true;
        const auto overlaps=[&](const void* data,size_t bytes) {
            if(!data || !bytes || !b.input_data() || !b.input_size()) return false;
            const auto a=reinterpret_cast<std::uintptr_t>(data), in=reinterpret_cast<std::uintptr_t>(b.input_data());
            return a<=in ? in-a<bytes : a-in<b.input_size();
        };
        return overlaps(p,sizeof(v)) || overlaps(v.data(),v.capacity()*sizeof(T));
    }
    Kind element_; void* target_; size_t count_; Publish publish_; Aliases aliases_;
};
}
