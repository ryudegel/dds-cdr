// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "../union_codec.h"
#if defined(APPEND_ONLY)
#include "AppendOnlyExtendedC.h"
#elif defined(EXT_UNION)
#include "ExtendedC.h"
#else
#include "MappingC.h"
#endif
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

    if(std::string(label)=="MUTABLE1"){
        std::cout<<"MUTABLE1 vendor_size="<<vendor.size()<<" ours_size="<<ours.size()<<" vendor_prefix=";
        for(size_t i=0;i<vendor.size()&&i<64;++i)std::cout<<unsigned(vendor[i])<<",";
        std::cout<<" ours_prefix=";for(size_t i=0;i<ours.size()&&i<64;++i)std::cout<<unsigned(ours[i])<<",";
        std::cout<<std::endl;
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
    cross(label,td,value,v,e,extended_encode(v,e,ext,s),[&](const auto& w){extended_decode(v,e,ext,w,s,v==dc::CdrVersion::XCDR1&&ext==dc::Extensibility::MUTABLE?dc::Xcdr1MutableProfile::PADDED_LENGTH:dc::Xcdr1MutableProfile::STRICT);},[&](const T& out){return out.tag==s.tag&&out.stamp==s.stamp&&out.text&&s.text==out.text;});
}

#ifdef EXT_UNION
template<class T>void union_case(const char* mode,const dds_topic_descriptor_t& desc,dc::CdrVersion v,dc::Endianness e,dc::Extensibility ext,Choice c){
    T value{};value.choice._d=c.disc;
    if(c.disc==0)value.choice._u.number=c.number;else value.choice._u.text=c.text.data();
    cross(mode,desc,value,v,e,ext_union_encode(v,e,ext,c),[&](const auto& w){ext_union_decode(v,e,ext,w,c);},[&](const T& out){return out.choice._d==c.disc&&(c.disc==0?out.choice._u.number==c.number:out.choice._u.text&&c.text==out.choice._u.text);});
}
#endif
int main(int argc,char** argv){
    check(argc==2,"mode required");const std::string mode=argv[1];
    for(auto e:{dc::Endianness::LITTLE,dc::Endianness::BIG})
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65535),size_t(65536),size_t(65537),size_t(131073)}){
        auto s=sample(n);std::cout<<"TRY Cyclone C "<<mode<<" n="<<n<<std::endl;
#ifdef EXT_UNION
        const auto v=dc::CdrVersion::XCDR2;
        for(int d:{0,1}){Choice c;c.disc=d;c.text=s.text;
            if(mode=="APPEND_UNION")union_case<CAppendUnion>(mode.c_str(),CAppendUnion_desc,v,e,dc::Extensibility::APPENDABLE,c);
#ifndef APPEND_ONLY
            else if(mode=="MUTABLE_UNION")union_case<CMutableUnion>(mode.c_str(),CMutableUnion_desc,v,e,dc::Extensibility::MUTABLE,c);
#endif
            else check(false,"union mode");
        }
#else
        const auto v=dc::CdrVersion::XCDR1;
        if(mode=="MUTABLE1")structure<MappingCMutable>(mode.c_str(),MappingCMutable_desc,v,e,dc::Extensibility::MUTABLE,s);
        else if(mode=="OPTIONAL1")for(bool present:{false,true}){
            OptionalSample o;o.present=present;o.text=s.text;MappingCOptional value{};
            value.tag=o.tag;value.opt=present?&o.opt:nullptr;value.text=o.text.data();
            cross(mode.c_str(),MappingCOptional_desc,value,v,e,optional_encode(v,e,o),[&](const auto& w){optional_decode(v,e,w,o);},[&](const MappingCOptional& out){return out.tag==o.tag&&bool(out.opt)==present&&(!present||*out.opt==o.opt)&&out.text&&o.text==out.text;});
        }else check(false,"legacy mode");
#endif
    }
}
