// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once

// 빌드 대상이 이미 지원하는 기능만 사용한다. 순수 C++17에서는 전용 헤더도 요구하지 않는다.
#if !defined(DDS_CDR_PORTABLE_ONLY) || !DDS_CDR_PORTABLE_ONLY
#  if (defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)) && __has_include(<emmintrin.h>)
#    define DDS_CDR_DETAIL_USE_SSE2 1
#  endif
#  if defined(_MSC_VER) && __has_include(<intrin.h>)
#    define DDS_CDR_DETAIL_MSVC_SWAP 1
#  elif defined(__GNUC__) || defined(__clang__)
#    define DDS_CDR_DETAIL_BUILTIN_SWAP 1
#  endif
#endif
