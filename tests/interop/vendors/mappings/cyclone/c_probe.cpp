#include "sample.h"
#include "MappingC.h"
#include <dds/cdr/dds_cdrstream.h>
using namespace interop;
int main(){
    const dds_cdrstream_allocator_t alloc={std::malloc,std::realloc,std::free};
    dds_cdrstream_desc desc{};
    dds_cdrstream_desc_init(&desc,&alloc,MappingC_desc.m_size,MappingC_desc.m_align,MappingC_desc.m_flagset,MappingC_desc.m_ops,MappingC_desc.m_keys,MappingC_desc.m_nkeys);
    const uint16_t one=1;const bool host_le=*reinterpret_cast<const uint8_t*>(&one)==1;
    for(auto v:{dc::CdrVersion::XCDR1,dc::CdrVersion::XCDR2})
    for(auto e:{dc::Endianness::LITTLE,dc::Endianness::BIG})
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65537),size_t(131073)}){
        auto s=sample(n);MappingC value{};value.tag=s.tag;value.stamp=s.stamp;value.text=s.text.data();
        const uint32_t version=v==dc::CdrVersion::XCDR1?1:2;
        std::vector<uint8_t> vendor;
        if(e==dc::Endianness::LITTLE){
            dds_ostreamLE_t os{};dds_ostreamLE_init(&os,&alloc,0,version);
            check(dds_stream_write_sampleLE(&os,&alloc,&value,&desc),"Cyclone C LE write");
            vendor.assign(os.x.m_buffer,os.x.m_buffer+os.x.m_index);dds_ostreamLE_fini(&os,&alloc);
        }else{
            dds_ostreamBE_t os{};dds_ostreamBE_init(&os,&alloc,0,version);
            check(dds_stream_write_sampleBE(&os,&alloc,&value,&desc),"Cyclone C BE write");
            vendor.assign(os.x.m_buffer,os.x.m_buffer+os.x.m_index);dds_ostreamBE_fini(&os,&alloc);
        }
        decode(v,e,dc::Extensibility::FINAL,vendor,s,false);
        const auto ours=encode(v,e,dc::Extensibility::FINAL,s,false);
        auto normalized=ours;uint32_t actual=0;
        check(dds_stream_normalize(normalized.data(),static_cast<uint32_t>(normalized.size()),host_le!=(e==dc::Endianness::LITTLE),version,&desc,false,&actual)&&actual==normalized.size(),"Cyclone normalize");
        dds_istream_t is{};dds_istream_init(&is,actual,normalized.data(),version);
        MappingC out{};dds_stream_read_sample(&is,&out,&alloc,&desc);
        check(out.tag==s.tag&&out.stamp==s.stamp&&out.text&&s.text==out.text&&is.m_index==actual,"Cyclone C equality");
        dds_stream_free_sample(&out,&alloc,MappingC_desc.m_ops);dds_istream_fini(&is);
        std::cout<<"Cyclone C mapping XCDR"<<version<<" "<<(e==dc::Endianness::LITTLE?"LE":"BE")<<" n="<<n<<" exact="<<(ours==vendor)<<std::endl;
    }
    dds_cdrstream_desc_fini(&desc,&alloc);
    std::cout<<"20 generated Cyclone C cases passed"<<std::endl;
}
