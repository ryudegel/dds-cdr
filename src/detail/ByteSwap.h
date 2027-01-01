// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include <cstdint>

#include "dds/cdr/detail/Optimizations.h"
#if defined(DDS_CDR_DETAIL_MSVC_SWAP)
#include <intrin.h>
#endif

namespace dds::cdr::detail {
#if defined(DDS_CDR_DETAIL_MSVC_SWAP)
inline uint16_t byte_swap(uint16_t v) noexcept { return _byteswap_ushort(v); }
inline uint32_t byte_swap(uint32_t v) noexcept { return _byteswap_ulong(v); }
inline uint64_t byte_swap(uint64_t v) noexcept { return _byteswap_uint64(v); }
#else
inline uint16_t byte_swap(uint16_t v) noexcept {
    return static_cast<uint16_t>((v>>8)|(v<<8));
}
#if defined(DDS_CDR_DETAIL_BUILTIN_SWAP)
inline uint32_t byte_swap(uint32_t v) noexcept { return __builtin_bswap32(v); }
inline uint64_t byte_swap(uint64_t v) noexcept { return __builtin_bswap64(v); }
#else
inline uint32_t byte_swap(uint32_t v) noexcept {
    return (v>>24)|((v>>8)&0x0000ff00u)|((v<<8)&0x00ff0000u)|(v<<24);
}
inline uint64_t byte_swap(uint64_t v) noexcept {
    // 두 32비트 절반을 각각 변환한 후 위치를 교환한다.
    return (uint64_t{byte_swap(static_cast<uint32_t>(v))}<<32)
         | byte_swap(static_cast<uint32_t>(v>>32));
}
#endif
#endif
}
