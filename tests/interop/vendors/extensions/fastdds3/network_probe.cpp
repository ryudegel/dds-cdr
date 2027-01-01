// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "../../extended_sample.h"
#include "../union_codec.h"
#ifdef LEGACY_MUTABLE
#include "AdvancedPubSubTypes.hpp"
#else
#include "ExtendedUnionPubSubTypes.hpp"
#endif
#include <fastdds/dds/domain/DomainParticipantFactory.hpp>
#include <fastdds/dds/domain/DomainParticipant.hpp>
#include <fastdds/dds/publisher/Publisher.hpp>
#include <fastdds/dds/publisher/DataWriter.hpp>
#include <fastdds/dds/subscriber/Subscriber.hpp>
#include <fastdds/dds/subscriber/DataReader.hpp>
#include <fastdds/dds/subscriber/SampleInfo.hpp>
#include <fastdds/dds/topic/TypeSupport.hpp>
#include <fastdds/rtps/transport/UDPv4TransportDescriptor.hpp>
#include <atomic>
#include <chrono>
#include <cstring>
#include <thread>
#include <algorithm>
using namespace interop;
using namespace eprosima::fastdds::dds;
using eprosima::fastdds::rtps::SerializedPayload_t;
using namespace std::chrono_literals;
#ifdef LEGACY_MUTABLE
constexpr auto v=dc::CdrVersion::XCDR1;
constexpr auto wire_repr=DataRepresentationId_t::XCDR_DATA_REPRESENTATION;
#else
constexpr auto v=dc::CdrVersion::XCDR2;
constexpr auto wire_repr=DataRepresentationId_t::XCDR2_DATA_REPRESENTATION;
#endif
enum class Kind{FINAL,APPENDABLE,MUTABLE,OPTIONAL,UNION,APPEND_UNION,MUTABLE_UNION};
template<Kind K>constexpr bool is_union=K==Kind::UNION||K==Kind::APPEND_UNION||K==Kind::MUTABLE_UNION;
struct Fixture {Sample s;OptionalSample o;Choice c;};
template<Kind K>std::vector<Fixture> fixtures(){
    std::vector<Fixture> a;
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65535),size_t(65536),size_t(65537),size_t(131073)}){
        Fixture x;x.s=sample(n);x.o.text=x.s.text;x.c.text=x.s.text;x.c.disc=1;
        a.push_back(x);if constexpr(K==Kind::OPTIONAL){x.o.present=true;a.push_back(x);}
    }
    if constexpr(is_union<K>){Fixture x;x.c.disc=0;x.c.number=0x87654321u;a.push_back(x);}
    return a;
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
template<Kind K,class T>void fill(T& t,const Fixture& x){
    if constexpr(K==Kind::OPTIONAL){t.tag(x.o.tag);t.text(x.o.text);if(x.o.present)t.opt(x.o.opt);}
    else if constexpr(is_union<K>){if(x.c.disc==0)t.choice().number(x.c.number);else t.choice().text(x.c.text);}
    else{t.tag(x.s.tag);t.stamp(x.s.stamp);t.text(x.s.text);}
}
template<Kind K,class T>Fixture extract(const T& t){
    Fixture x;
    if constexpr(K==Kind::OPTIONAL){x.o.tag=t.tag();x.o.text=t.text();x.o.present=t.opt().has_value();if(x.o.present)x.o.opt=t.opt().value();}
    else if constexpr(is_union<K>){x.c.disc=t.choice()._d();if(x.c.disc==0)x.c.number=t.choice().number();else if(x.c.disc==1)x.c.text=t.choice().text();}
    else{x.s.tag=t.tag();x.s.stamp=t.stamp();x.s.text=t.text();}
    return x;
}
template<Kind K>bool equal_fixture(const Fixture& a,const Fixture& b){
    if constexpr(K==Kind::OPTIONAL)return a.o.tag==b.o.tag&&a.o.text==b.o.text&&a.o.present==b.o.present&&(!a.o.present||a.o.opt==b.o.opt);
    else if constexpr(is_union<K>)return a.c.disc==b.c.disc&&(a.c.disc==0?a.c.number==b.c.number:a.c.disc==1&&a.c.text==b.c.text);
    else return equal(a.s,b.s);
}
template<Kind K,class T>std::vector<uint8_t> encode_wire(const T& t){
    auto x=extract<K>(t);constexpr auto e=dc::Endianness::LITTLE;
    dc::CdrBuffer b(v,e);std::vector<uint8_t> raw;
    if constexpr(K==Kind::OPTIONAL)raw=optional_encode(v,e,x.o);
    else if constexpr(K==Kind::APPEND_UNION)raw=ext_union_encode(v,e,dc::Extensibility::APPENDABLE,x.c);
    else if constexpr(K==Kind::MUTABLE_UNION)raw=ext_union_encode(v,e,dc::Extensibility::MUTABLE,x.c);
    else if constexpr(is_union<K>)raw=choice_encode(v,e,x.c);
    else raw=extended_encode(v,e,ext<K>(),x.s);
    check(dc::write_encapsulation(b,enc<K>(),dc::WireContext::RTPS)&&b.write_bytes(raw.data(),raw.size())&&dc::finish_rtps_encapsulation(b),"frame encode");
    return b.bytes();
}
template<Kind K,class T>bool decode_wire(SerializedPayload_t& p,T& out){
    dc::Encapsulation h;
    if(!dc::inspect_encapsulation(p.data,p.length,dc::WireContext::RTPS,h,dc::RtpsOptionsPolicy::IGNORE_UNASSIGNED)||h.version!=v||h.encoding!=enc<K>())return false;
    dc::CdrBuffer b(h.version,h.endian);Fixture x;
    if(!b.borrow_input(p.data,p.length)||!dc::read_encapsulation(b,dc::WireContext::RTPS,h,dc::RtpsOptionsPolicy::IGNORE_UNASSIGNED))return false;
    bool ok=false;
    if constexpr(K==Kind::OPTIONAL)ok=dc::AggregateCodec::read(b,ext<K>(),optional_get,&x.o);
    else if constexpr(K==Kind::APPEND_UNION)ok=dc::AggregateCodec::read(b,dc::Extensibility::APPENDABLE,choice_get,&x.c)&&(x.c.disc==0||x.c.disc==1);
    else if constexpr(K==Kind::MUTABLE_UNION)ok=dc::AggregateCodec::read_mutable_union(b,get_disc,select_union_get,&x.c);
    else if constexpr(is_union<K>)ok=dc::AggregateCodec::read(b,ext<K>(),choice_get,&x.c)&&(x.c.disc==0||x.c.disc==1);
    else if constexpr(K==Kind::MUTABLE){const uint32_t ids[]={0,1,2};ok=dc::AggregateCodec::read_mutable(b,get_member,&x.s,ids,3);}
    else ok=dc::AggregateCodec::read(b,ext<K>(),get,&x.s);
    if(!ok)return false;
    if(b.remaining()){
        const size_t tail=b.remaining();
        if(h.padding!=0||tail>3||p.length%4!=0||tail!=(4-b.position()%4)%4)return false;
        uint8_t bytes[3]={};if(!b.read_bytes(bytes,tail)||std::any_of(bytes,bytes+tail,[](uint8_t a){return a!=0;}))return false;
        std::cout<<"Fast DDS 3 legacy zero tail="<<tail<<std::endl;
    }
    T staging;fill<K>(staging,x);out=std::move(staging);return true;
}
template<Kind K,class Pub,class T>class Codec final:public Pub{
public:
    std::atomic<unsigned> writes{0},reads{0};
    bool serialize(const void* const data,SerializedPayload_t& payload,DataRepresentationId_t repr)override{
        if(repr!=wire_repr)return false;
        const auto wire=encode_wire<K>(*static_cast<const T*>(data));
        if(wire.size()>payload.max_size)return false;
        std::memcpy(payload.data,wire.data(),wire.size());payload.length=static_cast<uint32_t>(wire.size());payload.encapsulation=1;++writes;return true;
    }
    bool deserialize(SerializedPayload_t& payload,void* data)override{
        if(!decode_wire<K>(payload,*static_cast<T*>(data))){std::cerr<<"Fast DDS 3 codec reject length="<<payload.length<<std::endl;return false;}
        ++reads;return true;
    }
    uint32_t calculate_serialized_size(const void* const data,DataRepresentationId_t repr)override{
        if(repr!=wire_repr)return 0;
        return static_cast<uint32_t>(encode_wire<K>(*static_cast<const T*>(data)).size());
    }
};
template<Kind K,class Pub,class T>void run(bool custom,const std::string& label){
    DomainParticipantQos pq;pq.transport().use_builtin_transports=false;
    auto udp=std::make_shared<eprosima::fastdds::rtps::UDPv4TransportDescriptor>();
    udp->interfaceWhiteList.emplace_back("127.0.0.1");pq.transport().user_transports.push_back(udp);
    auto* factory=DomainParticipantFactory::get_instance();
    auto* participant=factory->create_participant(42,pq);check(participant!=nullptr,"participant");
    auto* codec=custom?new Codec<K,Pub,T>:nullptr;
    TypeSupport type(custom?static_cast<TopicDataType*>(codec):static_cast<TopicDataType*>(new Pub));
    check(type.register_type(participant)==RETCODE_OK,"register");
    auto* tx=participant->create_topic(custom?"codec_to_vendor":"vendor_to_codec",type.get_type_name(),TOPIC_QOS_DEFAULT);
    auto* rx=participant->create_topic(custom?"vendor_to_codec":"codec_to_vendor",type.get_type_name(),TOPIC_QOS_DEFAULT);
    check(tx&&rx,"topics");auto* pub=participant->create_publisher(PUBLISHER_QOS_DEFAULT);auto* sub=participant->create_subscriber(SUBSCRIBER_QOS_DEFAULT);check(pub&&sub,"pub/sub");
    DataWriterQos wq;DataReaderQos rq;wq.representation().m_value={wire_repr};rq.representation().m_value={wire_repr};
    wq.reliability().kind=RELIABLE_RELIABILITY_QOS;rq.reliability().kind=RELIABLE_RELIABILITY_QOS;
    wq.history().kind=KEEP_ALL_HISTORY_QOS;rq.history().kind=KEEP_ALL_HISTORY_QOS;
    wq.data_sharing().off();rq.data_sharing().off();
    wq.endpoint().history_memory_policy=eprosima::fastdds::rtps::PREALLOCATED_WITH_REALLOC_MEMORY_MODE;
    rq.endpoint().history_memory_policy=eprosima::fastdds::rtps::PREALLOCATED_WITH_REALLOC_MEMORY_MODE;
    auto* writer=pub->create_datawriter(tx,wq);auto* reader=sub->create_datareader(rx,rq);check(writer&&reader,"endpoints");
    auto deadline=std::chrono::steady_clock::now()+30s;
    while(true){
        PublicationMatchedStatus ws;SubscriptionMatchedStatus rs;
        check(writer->get_publication_matched_status(ws)==RETCODE_OK&&reader->get_subscription_matched_status(rs)==RETCODE_OK,"matching status");
        if(ws.current_count==1&&rs.current_count==1)break;
        check(std::chrono::steady_clock::now()<deadline,"discovery timeout");std::this_thread::sleep_for(10ms);
    }
    const auto expected=fixtures<K>();
    for(const auto& x:expected){T t;fill<K>(t,x);check(writer->write(&t)==RETCODE_OK,"write");}
    std::vector<bool> seen(expected.size(),false);unsigned reordered=0;
    for(size_t i=0;i<expected.size();++i){
        deadline=std::chrono::steady_clock::now()+30s;T t;SampleInfo info;
        while(true){const auto rc=reader->take_next_sample(&t,&info);if(rc==RETCODE_OK&&info.valid_data)break;
            check(rc==RETCODE_OK||rc==RETCODE_NO_DATA,"take");check(std::chrono::steady_clock::now()<deadline,"receive timeout");std::this_thread::sleep_for(10ms);}
        const auto x=extract<K>(t);const auto it=std::find_if(expected.begin(),expected.end(),[&](const Fixture& a){return equal_fixture<K>(a,x);});
        check(it!=expected.end(),"field equality");const size_t index=static_cast<size_t>(it-expected.begin());check(!seen[index],"duplicate");seen[index]=true;reordered+=i!=index;
        std::cout<<"NETWORK PASS Fast DDS 3 "<<label<<" "<<(custom?"vendor->dds-cdr":"dds-cdr->vendor")<<" fixture="<<index<<std::endl;
    }
    check(writer->wait_for_acknowledgments(Duration_t(15,0))==RETCODE_OK,"ack");
    if(codec){check(codec->writes.load()>=expected.size()&&codec->reads.load()>=expected.size(),"callbacks");std::cout<<"codec writes="<<codec->writes<<" reads="<<codec->reads<<std::endl;}
    std::cout<<"reordered="<<reordered<<std::endl;
    check(participant->delete_contained_entities()==RETCODE_OK,"cleanup");check(factory->delete_participant(participant)==RETCODE_OK,"participant cleanup");
}
int main(int argc,char** argv){
    check(argc==3&&(std::string(argv[1])=="codec"||std::string(argv[1])=="vendor"),"usage: codec|vendor kind");
    const bool c=std::string(argv[1])=="codec";const std::string k=argv[2];
#define RUN(K,T) run<Kind::K,T##PubSubType,T>(c,k)
#ifdef LEGACY_MUTABLE
    if(k=="MUTABLE1"){RUN(MUTABLE,F3Mutable);}
#else
    if(k=="APPEND_UNION"){RUN(APPEND_UNION,FAppendUnion);}
    else if(k=="MUTABLE_UNION"){RUN(MUTABLE_UNION,FMutableUnion);}
#endif
    else check(false,"kind");
}
