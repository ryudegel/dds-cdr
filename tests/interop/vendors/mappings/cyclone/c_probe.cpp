// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "extended_sample.h"
#include "MappingC.h"
#include <dds/cdr/dds_cdrstream.h>
using namespace interop;

template<class T,class Decode,class Verify>
void cross(const char* label,const dds_topic_descriptor_t& td,T& value,dc::CdrVersion v,dc::Endianness e,const std::vector<uint8_t>& ours,Decode decode_ours,Verify verify){
    const dds_cdrstream_allocator_t alloc={std::malloc,std::realloc,std::free};
    dds_cdrstream_desc desc{};
    dds_cdrstream_desc_init(&desc,&alloc,td.m_size,td.m_align,td.m_flagset,td.m_ops,td.m_keys,td.m_nkeys);
    const uint16_t one=1;const bool host_le=*reinterpret_cast<const uint8_t*>(&one)==1;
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
    decode_ours(vendor);
    auto normalized=ours;uint32_t actual=0;
    check(dds_stream_normalize(normalized.data(),static_cast<uint32_t>(normalized.size()),host_le!=(e==dc::Endianness::LITTLE),version,&desc,false,&actual)&&actual==normalized.size(),"Cyclone normalize");
    dds_istream_t is{};dds_istream_init(&is,actual,normalized.data(),version);
    T out{};dds_stream_read_sample(&is,&out,&alloc,&desc);
    check(verify(out)&&is.m_index==actual,"Cyclone C equality");
    dds_stream_free_sample(&out,&alloc,td.m_ops);dds_istream_fini(&is);dds_cdrstream_desc_fini(&desc,&alloc);
    std::cout<<"SERIALIZATION PASS Cyclone C "<<label<<" XCDR"<<version<<" "<<(e==dc::Endianness::LITTLE?"LE":"BE")<<" bytes="<<ours.size()<<" exact="<<(ours==vendor)<<std::endl;
}
template<class T>void structure(const char* label,const dds_topic_descriptor_t& td,dc::CdrVersion v,dc::Endianness e,dc::Extensibility ext,Sample s){
    T value{};value.tag=s.tag;value.stamp=s.stamp;value.text=s.text.data();
    cross(label,td,value,v,e,extended_encode(v,e,ext,s),[&](const auto& w){extended_decode(v,e,ext,w,s);},[&](const T& out){return out.tag==s.tag&&out.stamp==s.stamp&&out.text&&s.text==out.text;});
}
int main(){
    for(auto e:{dc::Endianness::LITTLE,dc::Endianness::BIG})
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65535),size_t(65536),size_t(65537),size_t(131073)}){
        auto s=sample(n);const auto v2=dc::CdrVersion::XCDR2;
        for(auto v:{dc::CdrVersion::XCDR1,v2}){
            structure<MappingC>("FINAL",MappingC_desc,v,e,dc::Extensibility::FINAL,s);
            structure<MappingCAppend>("APPENDABLE",MappingCAppend_desc,v,e,dc::Extensibility::APPENDABLE,s);
            for(int d:{0,1}){
                Choice c;c.disc=d;c.text=s.text;MappingCUnion value{};value.choice._d=d;
                if(d==0)value.choice._u.number=c.number;else value.choice._u.text=c.text.data();
                cross("UNION",MappingCUnion_desc,value,v,e,choice_encode(v,e,c),[&](const auto& w){choice_decode(v,e,w,c);},[&](const MappingCUnion& out){return out.choice._d==d&&(d==0?out.choice._u.number==c.number:out.choice._u.text&&c.text==out.choice._u.text);});
            }
            if(v==v2)for(bool present:{false,true}){
                OptionalSample o;o.present=present;o.text=s.text;MappingCOptional value{};
                value.tag=o.tag;value.opt=present?&o.opt:nullptr;value.text=o.text.data();
                cross("OPTIONAL",MappingCOptional_desc,value,v,e,optional_encode(v,e,o),[&](const auto& w){optional_decode(v,e,w,o);},[&](const MappingCOptional& out){return out.tag==o.tag&&bool(out.opt)==present&&(!present||*out.opt==o.opt)&&out.text&&o.text==out.text;});
            }
        }
        structure<MappingCMutable>("MUTABLE",MappingCMutable_desc,v2,e,dc::Extensibility::MUTABLE,s);
    }
}
