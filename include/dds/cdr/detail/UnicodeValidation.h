// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
#include "Optimizations.h"

// 기존 SSE2 진입점은 유지한다. 순수 C++17 구현은 별도 이름 공간에 두어
// 서로 다른 설정으로 컴파일된 번역 단위의 inline 정의가 충돌하지 않게 한다.
#if defined(DDS_CDR_DETAIL_USE_SSE2)
#include "UnicodeSse2.h"
#else
#include "UnicodePortable.h"
namespace dds::cdr::detail {
using unicode_portable::valid_utf8_string;
using unicode_portable::valid_utf16_string;
using unicode_portable::valid_utf16_wire;
}
#endif
