#include "dds/cdr/CdrBuffer.h"
#include "dds/cdr/CdrSizeCalculator.h"
#include "dds/cdr/Encapsulation.h"
using namespace dds::cdr;
static_assert(sizeof(CdrBuffer)>0 && sizeof(CdrBuffer::ReadTransaction)>0 && sizeof(CdrBuffer::WriteTransaction)>0 && sizeof(CdrBuffer::ScopedOrigin)>0 && sizeof(CdrSizeCalculator)>0 && sizeof(Encapsulation)>0);
