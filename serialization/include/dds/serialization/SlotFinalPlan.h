#pragma once
// Transitional source compatibility only; no binary ABI guarantee.
#include <dds/serialization/FinalPlan.h>
#include <dds/serialization/SlotSerializationPlan.h>
namespace dds::serialization {
using SlotFinalPlan = SlotSerializationPlan;
}
