#pragma once
// Transitional source compatibility only; no binary ABI guarantee.
#include <dds/serialization/SerializationPlan.h>
namespace dds::serialization {
using FinalSchema = SerializationSchema;
using FinalPlan = SerializationPlan;
template<class T> using TypedFinalPlan = TypedSerializationPlan<T>;
}
