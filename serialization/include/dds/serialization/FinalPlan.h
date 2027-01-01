// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#pragma once
// Transitional source compatibility only; no binary ABI guarantee.
#include <dds/serialization/SerializationPlan.h>
namespace dds::serialization {
using FinalSchema = SerializationSchema;
using FinalPlan = SerializationPlan;
template<class T> using TypedFinalPlan = TypedSerializationPlan<T>;
}
