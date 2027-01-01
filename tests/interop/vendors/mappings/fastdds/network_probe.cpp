// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "extended_sample.h"
#include "MappingPubSubTypes.h"
#include <fastdds/dds/domain/DomainParticipantFactory.hpp>
#include <fastdds/dds/domain/DomainParticipant.hpp>
#include <fastdds/dds/publisher/Publisher.hpp>
#include <fastdds/dds/publisher/DataWriter.hpp>
#include <fastdds/dds/subscriber/Subscriber.hpp>
#include <fastdds/dds/subscriber/DataReader.hpp>
#include <fastdds/dds/subscriber/SampleInfo.hpp>
#include <fastdds/dds/topic/TypeSupport.hpp>
#include <fastdds/rtps/transport/UDPv4TransportDescriptor.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstring>
#include <thread>
using namespace interop;
using namespace eprosima::fastdds::dds;
using eprosima::fastrtps::rtps::SerializedPayload_t;
using namespace std::chrono_literals;
using RC=eprosima::fastrtps::types::ReturnCode_t;
static Choice get_choice(const MappingUnion& value){
    Choice s;s.disc=value.choice()._d();
    if(s.disc==0)s.number=value.choice().number();else s.text=value.choice().text();
    return s;
}
static void set_choice(MappingUnion& value,const Choice& s){
    if(s.disc==0)value.choice().number(s.number);else value.choice().text(s.text);
}
class CodecType final: public MappingUnionPubSubType {
public:
    std::atomic<unsigned> writes{0},reads{0};
    bool serialize(void* data,SerializedPayload_t* payload) override {
        auto s=get_choice(*static_cast<MappingUnion*>(data));
        if(s.disc!=0&&s.disc!=1)return false;
        const auto wire=choice_encode(dc::CdrVersion::XCDR1,dc::Endianness::LITTLE,s,true);
        if(wire.size()>payload->max_size)return false;
        std::memcpy(payload->data,wire.data(),wire.size());payload->length=static_cast<uint32_t>(wire.size());payload->encapsulation=1;
        ++writes;return true;
    }
    bool deserialize(SerializedPayload_t* payload,void* data) override {
        if(payload->length<4){std::cerr<<"codec reject short payload"<<std::endl;return false;}
        dc::Encapsulation h;
        if(!dc::inspect_encapsulation(payload->data,payload->length,dc::WireContext::RTPS,h,dc::RtpsOptionsPolicy::IGNORE_UNASSIGNED)||h.version!=dc::CdrVersion::XCDR1||h.encoding!=dc::Encoding::PLAIN){std::cerr<<"codec reject encapsulation length="<<payload->length<<std::endl;return false;}
        dc::CdrBuffer b(h.version,h.endian);Choice s;
        if(!b.borrow_input(payload->data,payload->length)||!dc::read_encapsulation(b,dc::WireContext::RTPS,h,dc::RtpsOptionsPolicy::IGNORE_UNASSIGNED)||!dc::AggregateCodec::read(b,dc::Extensibility::FINAL,choice_get,&s)||(s.disc!=0&&s.disc!=1)){std::cerr<<"codec reject decode length="<<payload->length<<" position="<<b.position()<<" remaining="<<b.remaining()<<" disc="<<s.disc<<std::endl;return false;}
        // Fast DDS 2.11 RTPS may include zero tail alignment without setting
        // encapsulation padding options. Scope this policy to this adapter;
        // standalone codec readers still require exact consumption.
        if(b.remaining()){
            const size_t tail=b.remaining();
            if(h.padding!=0||tail>3||payload->length%4!=0||tail!=(4-b.position()%4)%4)return false;
            uint8_t padding[3]={};
            if(!b.read_bytes(padding,tail)||b.remaining()!=0||std::any_of(padding,padding+tail,[](uint8_t x){return x!=0;})){
                std::cerr<<"codec reject nonzero RTPS alignment"<<std::endl;return false;
            }
            std::cout<<"RTPS legacy zero tail="<<tail<<std::endl;
        }
        set_choice(*static_cast<MappingUnion*>(data),s);
        ++reads;return true;
    }
};
int main(int argc,char** argv){
    check(argc==2&&(std::string(argv[1])=="codec"||std::string(argv[1])=="vendor"),"usage: fast-network codec|vendor");
    const bool custom=std::string(argv[1])=="codec";
    DomainParticipantQos pq;
    pq.transport().use_builtin_transports=false;
    auto udp=std::make_shared<eprosima::fastdds::rtps::UDPv4TransportDescriptor>();
    udp->interfaceWhiteList.emplace_back("127.0.0.1");
    pq.transport().user_transports.push_back(udp);
    auto* factory=DomainParticipantFactory::get_instance();
    auto* participant=factory->create_participant(42,pq);check(participant!=nullptr,"participant");
    auto* codec=custom?new CodecType:nullptr;
    TypeSupport type(custom?static_cast<TopicDataType*>(codec):static_cast<TopicDataType*>(new MappingUnionPubSubType));
    check(type.register_type(participant)==RC::RETCODE_OK,"register");
    auto* tx=participant->create_topic(custom?"codec_to_vendor":"vendor_to_codec",type.get_type_name(),TOPIC_QOS_DEFAULT);
    auto* rx=participant->create_topic(custom?"vendor_to_codec":"codec_to_vendor",type.get_type_name(),TOPIC_QOS_DEFAULT);
    check(tx&&rx,"topics");
    auto* pub=participant->create_publisher(PUBLISHER_QOS_DEFAULT);
    auto* sub=participant->create_subscriber(SUBSCRIBER_QOS_DEFAULT);check(pub&&sub,"pub/sub");
    DataWriterQos wq;DataReaderQos rq;
    wq.reliability().kind=RELIABLE_RELIABILITY_QOS;rq.reliability().kind=RELIABLE_RELIABILITY_QOS;
    wq.history().kind=KEEP_ALL_HISTORY_QOS;rq.history().kind=KEEP_ALL_HISTORY_QOS;
    wq.data_sharing().off();rq.data_sharing().off();
    wq.endpoint().history_memory_policy=eprosima::fastrtps::rtps::PREALLOCATED_WITH_REALLOC_MEMORY_MODE;
    rq.endpoint().history_memory_policy=eprosima::fastrtps::rtps::PREALLOCATED_WITH_REALLOC_MEMORY_MODE;
    auto* writer=pub->create_datawriter(tx,wq);auto* reader=sub->create_datareader(rx,rq);
    check(writer&&reader,"writer/reader");
    auto deadline=std::chrono::steady_clock::now()+30s;
    while(true){
        PublicationMatchedStatus ws;SubscriptionMatchedStatus rs;
        check(writer->get_publication_matched_status(ws)==RC::RETCODE_OK&&reader->get_subscription_matched_status(rs)==RC::RETCODE_OK,"matching status");
        if(ws.current_count==1&&rs.current_count==1)break;
        check(std::chrono::steady_clock::now()<deadline,"DDS discovery timeout");
        std::this_thread::sleep_for(20ms);
    }
    std::vector<Choice> expected;
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65535),size_t(65536),size_t(65537),size_t(131073)}){
        Choice s;s.disc=1;s.text=sample(n).text;expected.push_back(s);
    }
    Choice numeric;numeric.number=0x98765432u;expected.push_back(numeric);
    for(const auto& s:expected){MappingUnion value;set_choice(value,s);check(writer->write(&value),"DDS write");}
    std::vector<bool> seen(expected.size(),false);
    unsigned reordered=0;
    for(size_t i=0;i<expected.size();++i){
        deadline=std::chrono::steady_clock::now()+30s;
        MappingUnion received;SampleInfo info;
        while(true){
            auto rc=reader->take_next_sample(&received,&info);
            if(rc==RC::RETCODE_OK&&info.valid_data)break;
            check(rc==RC::RETCODE_OK||rc==RC::RETCODE_NO_DATA,"DDS take");
            check(std::chrono::steady_clock::now()<deadline,"DDS receive timeout");
            std::this_thread::sleep_for(10ms);
        }
        const auto got=get_choice(received);
        const auto it=std::find_if(expected.begin(),expected.end(),[&](const Choice& s){return got.disc==s.disc&&(s.disc==0?got.number==s.number:got.text==s.text);});
        if(it==expected.end()){std::cerr<<"DDS unexpected value: disc="<<got.disc<<" n="<<got.text.size()<<" number="<<got.number<<std::endl;check(false,"DDS field equality");}
        const size_t index=static_cast<size_t>(it-expected.begin());
        check(!seen[index],"DDS duplicate");seen[index]=true;
        reordered+=index!=i;
        std::cout<<"NETWORK PASS Fast DDS "<<(custom?"vendor->dds-cdr":"dds-cdr->vendor")<<" disc="<<got.disc<<" n="<<got.text.size()<<" receive_index="<<i<<" send_index="<<index<<std::endl;
    }
    std::cout<<"DDS reordered="<<reordered<<std::endl;
    check(writer->wait_for_acknowledgments(eprosima::fastrtps::Duration_t(15,0))==RC::RETCODE_OK,"DDS acknowledgment");
    if(codec){check(codec->writes.load()>=expected.size()&&codec->reads.load()>=expected.size(),"codec callbacks used");std::cout<<"codec writes="<<codec->writes<<" reads="<<codec->reads<<std::endl;}
    check(participant->delete_contained_entities()==RC::RETCODE_OK,"DDS cleanup");
    check(factory->delete_participant(participant)==RC::RETCODE_OK,"participant cleanup");
}
