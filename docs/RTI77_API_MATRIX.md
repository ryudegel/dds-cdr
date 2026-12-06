# RTI Connext DDS 7.7 API compatibility inventory
Status: documentation-based partial audit only, no SDK or interop run.
Official Traditional DynamicData: https://community.rti.com/static/documentation/connext-dds/7.7.0/doc/api/connext_dds/api_cpp/structDDS__DynamicData.html
- DDS_ReturnCode_t DDS_DynamicData::to_cdr_buffer(char* buffer, unsigned int& length)
- DDS_ReturnCode_t DDS_DynamicData::to_cdr_buffer_ex(char* buffer, unsigned int& length, DDS_DataRepresentationId_t representation)
- DDS_ReturnCode_t DDS_DynamicData::from_cdr_buffer(const char* buffer, unsigned int length)
All non-const member functions; deserialize unsupported for CDR-backed DynamicData. null buffer queries needed capacity; non-null length input capacity/output actual size (may be smaller than query); insufficient capacity error. Default calls AUTO.
Official generated Traditional FooTypeSupport: https://community.rti.com/static/documentation/connext-dds/7.7.0/doc/api/connext_dds/api_cpp/structFooTypeSupport.html
- static DDS_ReturnCode_t serialize_data_to_cdr_buffer(char*, unsigned int&, const Foo*)
- static DDS_ReturnCode_t serialize_data_to_cdr_buffer_ex(char*, unsigned int&, const Foo*, DDS_DataRepresentationId_t)
- static DDS_ReturnCode_t deserialize_data_from_cdr_buffer(Foo*, const char*, unsigned int)
RTI identifies these as extensions. Default AUTO; null query, capacity check. Separate size function not listed in this reference; generator/plugin audit pending.
Official Modern page (current reports Version 7.7.0; version-specific URL could not be opened): https://community.rti.com/static/documentation/connext-dds/current/doc/api/connext_dds/api_cpp2/group__DDSTopicCdrModule.html
namespace rti::topic; each template<typename TopicType>:
- std::vector<char>& to_cdr_buffer(std::vector<char>&, const TopicType&)
- std::vector<char>& to_cdr_buffer(std::vector<char>&, const TopicType&, dds::core::policy::DataRepresentationId)
- TopicType from_cdr_buffer(const std::vector<char>&)
- void from_cdr_buffer_no_alloc(TopicType&, const std::vector<char>&)
Output resizes and returns the same vector reference. Default auto_id(). no_alloc avoids new sample, not a guarantee of zero heap allocations; rollback and reuse details require SDK testing. Supported topics include generated, built-in, DynamicData; DynamicData construction preconditions pending. Separate size helper not listed on this page. Exception types and generated overloads need confirmation.
Representation: https://community.rti.com/static/documentation/connext-dds/7.7.0/doc/api/connext_dds/api_cpp/group__DDSDataRepresentationQosModule.html
DDS_DataRepresentationId_t signed 16-bit; AUTO plain binding resolves XCDR1 when allowed representation unspecified/includes XCDR, otherwise XCDR2; FlatData XCDR2. XML unsupported. Numeric constants and Modern enum/class implementation to verify against SDK headers; distinct from RTPS encapsulation IDs.
OMG DDS-XTypes 1.3 normative source https://www.omg.org/spec/DDS-XTypes/1.3/ ; exact clause/API audit still required; do not declare all APIs nonstandard without reviewing normative sections. Common design standard-first.
Open contracts: return code and failure length/output mutation, endian/encapsulation/RTPS padding, exact size vs upper bound, exceptions, key-only/canonical, DynamicData factory, existing sample reuse, unsupported representations and allowed annotations. Do not invent RTI guarantees; stronger staging contract in own framework with explicit performance cost. Actual source compatibility requires compile unchanged call sites against RTI SDK and replacement, then matching bytes/roundtrips/vendor DDS tests. All remain unverified.
