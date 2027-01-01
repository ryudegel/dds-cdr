// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "extended_sample.h"
#include "../../extensions/union_codec.h"
#include <dds/dds.h>
#include <dds/ddsi/ddsi_serdata.h>
#include <chrono>
#include <thread>
#ifdef CPP_MAPPING
#include <dds/dds.hpp>
#ifdef EXT_NETWORK_UNION
#include "AppendOnlyExtendedCpp.hpp"
using AppendUnion=CppAppendUnion;
#else
#include "MappingCpp.hpp"
using Final=MappingCpp;using Append=MappingCppAppend;using Mutable=MappingCppMutable;using Opt=MappingCppOptional;using Union=MappingCppUnion;
#endif
#else
#ifdef EXT_NETWORK_UNION
#include "AppendOnlyExtendedC.h"
using AppendUnion=CAppendUnion;
#else
#include "MappingC.h"
using Final=MappingC;using Append=MappingCAppend;using Mutable=MappingCMutable;using Opt=MappingCOptional;using Union=MappingCUnion;
#endif
#endif
using namespace interop;
using namespace std::chrono_literals;
enum class Kind{FINAL,APPENDABLE,MUTABLE,OPTIONAL,UNION,APPEND_UNION};
template<Kind K>constexpr bool is_union=K==Kind::UNION||K==Kind::APPEND_UNION;
static auto v=dc::CdrVersion::XCDR2;
constexpr auto e=dc::Endianness::LITTLE;
struct Value {Sample s;OptionalSample o;Choice c;};
template<Kind K>std::vector<Value> values(){
    std::vector<Value> result;
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65535),size_t(65536),size_t(65537),size_t(131073)}){
        Value x;x.s=sample(n);x.o.text=x.s.text;x.c.text=x.s.text;x.c.disc=1;result.push_back(x);
        if constexpr(K==Kind::OPTIONAL){x.o.present=true;result.push_back(x);}
    }
    if constexpr(is_union<K>){Value x;x.c.disc=0;x.c.number=0x87654321u;result.push_back(x);}
    return result;
}
template<Kind K>constexpr dc::Extensibility ext(){
    if constexpr(K==Kind::APPENDABLE)return dc::Extensibility::APPENDABLE;
    if constexpr(K==Kind::MUTABLE)return dc::Extensibility::MUTABLE;
    return dc::Extensibility::FINAL;
}
template<Kind K>constexpr dc::Encoding enc(){
    if constexpr(K==Kind::APPENDABLE)return dc::Encoding::DELIMITED;
    if constexpr(K==Kind::MUTABLE)return dc::Encoding::PARAMETER_LIST;
    return dc::Encoding::PLAIN;
}
template<Kind K>std::vector<uint8_t> wire_encode(const Value& x){
    std::vector<uint8_t> body;
    if constexpr(K==Kind::OPTIONAL)body=optional_encode(v,e,x.o);
    else if constexpr(K==Kind::APPEND_UNION)body=ext_union_encode(v,e,dc::Extensibility::APPENDABLE,x.c);
    else if constexpr(is_union<K>)body=choice_encode(v,e,x.c);
    else body=extended_encode(v,e,ext<K>(),x.s);
    dc::CdrBuffer b(v,e);
    check(dc::write_encapsulation(b,enc<K>(),dc::WireContext::RTPS)&&b.write_bytes(body.data(),body.size())&&dc::finish_rtps_encapsulation(b),"frame encode");
    return b.bytes();
}
template<Kind K>void wire_decode(const std::vector<uint8_t>& wire,const Value& x){
    dc::Encapsulation h;
    check(dc::inspect_encapsulation(wire.data(),wire.size(),dc::WireContext::RTPS,h)&&h.version==v&&h.encoding==enc<K>(),"network header");
    dc::CdrBuffer b(h.version,h.endian);
    check(b.borrow_input(wire.data(),wire.size())&&dc::read_encapsulation(b,dc::WireContext::RTPS,h),"network bind");
    const std::vector<uint8_t> body(wire.begin()+b.position(),wire.begin()+b.position()+b.remaining());
    if constexpr(K==Kind::OPTIONAL)optional_decode(h.version,h.endian,body,x.o);
    else if constexpr(K==Kind::APPEND_UNION)ext_union_decode(h.version,h.endian,dc::Extensibility::APPENDABLE,body,x.c);
    else if constexpr(is_union<K>)choice_decode(h.version,h.endian,body,x.c);
    else extended_decode(h.version,h.endian,ext<K>(),body,x.s,v==dc::CdrVersion::XCDR1&&K==Kind::MUTABLE?dc::Xcdr1MutableProfile::PADDED_LENGTH:dc::Xcdr1MutableProfile::STRICT);
}
template<Kind K,class T>void fill(T& t,Value& x){
#ifdef CPP_MAPPING
    if constexpr(K==Kind::OPTIONAL){t.tag(x.o.tag);t.text(x.o.text);if(x.o.present)t.opt()=x.o.opt;}
    else if constexpr(is_union<K>){if(x.c.disc==0)t.choice().number(x.c.number);else t.choice().text(x.c.text);}
    else{t.tag(x.s.tag);t.stamp(x.s.stamp);t.text(x.s.text);}
#else
    if constexpr(K==Kind::OPTIONAL){t.tag=x.o.tag;t.text=x.o.text.data();t.opt=x.o.present?&x.o.opt:nullptr;}
    else if constexpr(is_union<K>){t.choice._d=x.c.disc;if(x.c.disc==0)t.choice._u.number=x.c.number;else t.choice._u.text=x.c.text.data();}
    else{t.tag=x.s.tag;t.stamp=x.s.stamp;t.text=x.s.text.data();}
#endif
}
template<Kind K,class T>bool verify(const T& t,const Value& x){
#ifdef CPP_MAPPING
    if constexpr(K==Kind::OPTIONAL)return t.tag()==x.o.tag&&t.text()==x.o.text&&bool(t.opt())==x.o.present&&(!x.o.present||*t.opt()==x.o.opt);
    else if constexpr(is_union<K>)return t.choice()._d()==x.c.disc&&(x.c.disc==0?t.choice().number()==x.c.number:t.choice().text()==x.c.text);
    else return t.tag()==x.s.tag&&t.stamp()==x.s.stamp&&t.text()==x.s.text;
#else
    if constexpr(K==Kind::OPTIONAL)return t.tag==x.o.tag&&t.text&&x.o.text==t.text&&bool(t.opt)==x.o.present&&(!x.o.present||*t.opt==x.o.opt);
    else if constexpr(is_union<K>)return t.choice._d==x.c.disc&&(x.c.disc==0?t.choice._u.number==x.c.number:t.choice._u.text&&x.c.text==t.choice._u.text);
    else return t.tag==x.s.tag&&t.stamp==x.s.stamp&&t.text&&x.s.text==t.text;
#endif
}
static void match(dds_entity_t writer,dds_entity_t reader){
    auto deadline=std::chrono::steady_clock::now()+20s;
    while(true){
        dds_publication_matched_status_t ws{};dds_subscription_matched_status_t rs{};
        check(dds_get_publication_matched_status(writer,&ws)==0&&dds_get_subscription_matched_status(reader,&rs)==0,"match status");
        if(ws.current_count==1&&rs.current_count==1)return;
        check(std::chrono::steady_clock::now()<deadline,"match timeout");std::this_thread::sleep_for(10ms);
    }
}
static void raw_write(dds_entity_t writer,std::vector<uint8_t> wire){
    const ddsi_sertype* type=nullptr;
    check(dds_get_entity_sertype(writer,&type)==0&&type,"writer sertype");
    ddsrt_iovec_t iov{};iov.iov_base=wire.data();iov.iov_len=static_cast<decltype(iov.iov_len)>(wire.size());
    auto* sd=ddsi_serdata_from_ser_iov(type,SDK_DATA,1,&iov,wire.size());
    check(sd!=nullptr,"serialized data creation");
    check(dds_writecdr(writer,sd)==0,"dds_writecdr");
}
static std::vector<uint8_t> raw_take(dds_entity_t reader){
    auto deadline=std::chrono::steady_clock::now()+20s;
    for(;;){
        ddsi_serdata* sd=nullptr;dds_sample_info_t info{};
        const auto n=dds_takecdr(reader,&sd,1,&info,DDS_ANY_STATE);check(n>=0,"dds_takecdr");
        if(n==1){
            check(sd!=nullptr,"raw sample pointer");std::vector<uint8_t> wire;
            if(info.valid_data){wire.resize(ddsi_serdata_size(sd));ddsi_serdata_to_ser(sd,0,wire.size(),wire.data());}
            ddsi_serdata_unref(sd);if(info.valid_data)return wire;
        }
        check(std::chrono::steady_clock::now()<deadline,"raw take timeout");std::this_thread::sleep_for(10ms);
    }
}
template<Kind K,class T>void run(bool custom,const std::string& label
#ifndef CPP_MAPPING
    ,const dds_topic_descriptor_t& desc
#endif
){
    const std::string tx=custom?"codec_to_vendor":"vendor_to_codec",rx=custom?"vendor_to_codec":"codec_to_vendor";
#ifdef CPP_MAPPING
    dds::domain::DomainParticipant participant(42);
    dds::topic::Topic<T> tx_topic(participant,tx),rx_topic(participant,rx);
    dds::pub::Publisher pub(participant);dds::sub::Subscriber sub(participant);
    using namespace dds::core::policy;
    const DataRepresentation repr(DataRepresentationIdSeq{v==dc::CdrVersion::XCDR1?DataRepresentationId::XCDR1:DataRepresentationId::XCDR2});
    auto wq=pub.default_datawriter_qos();wq<<Reliability::Reliable()<<History::KeepAll()<<repr;
    auto rq=sub.default_datareader_qos();rq<<Reliability::Reliable()<<History::KeepAll()<<repr;
    dds::pub::DataWriter<T> typed_writer(pub,tx_topic,wq);dds::sub::DataReader<T> typed_reader(sub,rx_topic,rq);
    const auto writer=typed_writer.delegate()->get_ddsc_entity(),reader=typed_reader.delegate()->get_ddsc_entity();
#else
    const auto participant=dds_create_participant(42,nullptr,nullptr);check(participant>0,"participant");
    const auto tx_topic=dds_create_topic(participant,&desc,tx.c_str(),nullptr,nullptr),rx_topic=dds_create_topic(participant,&desc,rx.c_str(),nullptr,nullptr);
    check(tx_topic>0&&rx_topic>0,"topics");
    auto* qos=dds_create_qos();check(qos!=nullptr,"qos");
    dds_qset_reliability(qos,DDS_RELIABILITY_RELIABLE,DDS_SECS(5));dds_qset_history(qos,DDS_HISTORY_KEEP_ALL,0);
    const dds_data_representation_id_t repr=v==dc::CdrVersion::XCDR1?DDS_DATA_REPRESENTATION_XCDR1:DDS_DATA_REPRESENTATION_XCDR2;dds_qset_data_representation(qos,1,&repr);
    const auto writer=dds_create_writer(participant,tx_topic,qos,nullptr),reader=dds_create_reader(participant,rx_topic,qos,nullptr);
    dds_delete_qos(qos);check(writer>0&&reader>0,"endpoints");
#endif
    match(writer,reader);auto expected=values<K>();
    for(auto& x:expected){
        if(custom)raw_write(writer,wire_encode<K>(x));
        else{
            T t{};fill<K>(t,x);
#ifdef CPP_MAPPING
            typed_writer.write(t);
#else
            check(dds_write(writer,&t)==0,"typed write");
#endif
        }
    }
    for(const auto& x:expected){
        if(custom)wire_decode<K>(raw_take(reader),x);
        else{
            auto deadline=std::chrono::steady_clock::now()+20s;
            for(;;){
#ifdef CPP_MAPPING
                auto samples=typed_reader.select().max_samples(1).take();
                if(samples.length()&&samples.begin()->info().valid()){check(verify<K>(samples.begin()->data(),x),"typed sample equality");break;}
#else
                void* ptr=nullptr;dds_sample_info_t info{};
                const auto n=dds_take(reader,&ptr,&info,1,1);check(n>=0,"typed take");
                if(n==1){const bool valid=info.valid_data;const bool ok=!valid||verify<K>(*static_cast<T*>(ptr),x);check(dds_return_loan(reader,&ptr,1)==0&&ok,"typed sample equality");if(valid)break;}
#endif
                check(std::chrono::steady_clock::now()<deadline,"typed receive timeout");std::this_thread::sleep_for(10ms);
            }
        }
        std::cout<<"NETWORK PASS Cyclone "<<
#ifdef CPP_MAPPING
        "ISO C++ "
#else
        "C "
#endif
        <<label<<" "<<(custom?"vendor->dds-cdr":"dds-cdr->vendor")<<" n="<<x.s.text.size()<<" optional="<<x.o.present<<" disc="<<x.c.disc<<std::endl;
    }
    check(dds_wait_for_acks(writer,DDS_SECS(10))==0,"ack");
#ifndef CPP_MAPPING
    check(dds_delete(participant)==0,"cleanup");
#endif
}
int main(int argc,char** argv){
    check(argc==3&&(std::string(argv[1])=="codec"||std::string(argv[1])=="vendor"),"usage: probe codec|vendor kind");
    const bool custom=std::string(argv[1])=="codec";const std::string kind=argv[2];
#ifdef CPP_MAPPING
#define RUN(K,T,D) run<Kind::K,T>(custom,kind)
#else
#define RUN(K,T,D) run<Kind::K,T>(custom,kind,D)
#endif
#ifdef EXT_NETWORK_UNION
    if(kind=="APPEND_UNION"){RUN(APPEND_UNION,AppendUnion,CAppendUnion_desc);}
#else
    if(kind=="MUTABLE1"){v=dc::CdrVersion::XCDR1;RUN(MUTABLE,Mutable,MappingCMutable_desc);}
    else if(kind=="FINAL"){RUN(FINAL,Final,MappingC_desc);}
    else if(kind=="APPENDABLE"){RUN(APPENDABLE,Append,MappingCAppend_desc);}
    else if(kind=="MUTABLE"){RUN(MUTABLE,Mutable,MappingCMutable_desc);}
    else if(kind=="OPTIONAL"){RUN(OPTIONAL,Opt,MappingCOptional_desc);}
    else if(kind=="UNION"){RUN(UNION,Union,MappingCUnion_desc);}
#endif
    else check(false,"unknown kind");
}
