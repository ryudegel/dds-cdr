#pragma once
#include "PrimitiveLayout.h"
#include "CDynamicInstance.h"
#include "dds/cdr/Encapsulation.h"
#include <memory>

namespace dds::cdr::dss_adapter {
// Experimental local bridge. The caller must independently establish FINAL
// extensibility: the current DSS TypeDescriptor cannot represent that metadata.
// Registry and frozen descriptor must outlive the plan and all instances.
// Instances, registry and buffers must not be concurrently mutated.
class FinalAdapter {
public:
    static std::unique_ptr<FinalAdapter> compile_final(
        const DSS::CTypeRegistry&,const std::string&,size_t max_sample=64u*1024u*1024u);
    bool serialize(const DSS::CDynamicInstance&,CdrVersion,Endianness,
                   std::vector<uint8_t>& output,bool rtps_padding=false) const;
    // The input must be independent of destination and remain immutable.
    // Publish staged instance only after strict framing and complete decode.
    bool deserialize(const uint8_t*,size_t,DSS::CDynamicInstance&) const;
private:
    FinalAdapter()=default;
    struct Field {
        std::string name;
        DSS::FieldKind kind=DSS::FieldKind::UNKNOWN;
        PrimitiveLayout layout{};
        bool collection=false;
        size_t string_bound=0;
    };
    const DSS::CTypeRegistry* registry_=nullptr;
    const DSS::TypeDescriptor* schema_=nullptr;
    size_t max_sample_=0;
    std::vector<Field> fields_;
};
}
