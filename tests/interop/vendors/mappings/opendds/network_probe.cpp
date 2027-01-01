// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "extended_sample.h"
#include "../../extensions/union_codec.h"
#ifdef EXT_NETWORK_UNION
#include "ExtendedUnionTypeSupportImpl.h"
#else
#include "MappingTypeSupportImpl.h"
#endif
#include <dds/DCPS/Service_Participant.h>
#include <dds/DCPS/Recorder.h>
#include <dds/DCPS/Replayer.h>
#include <dds/DCPS/RawDataSample.h>
#include <dds/DCPS/RTPS/RtpsDiscovery.h>
#include <dds/DCPS/transport/rtps_udp/RtpsUdp.h>
#include <ace/Message_Block.h>
#include <atomic>
#include <algorithm>
#include <chrono>
#include <thread>
#include <mutex>
#include <deque>
#include <fstream>
using namespace interop;
namespace od=OpenDDS::DCPS;
using namespace std::chrono_literals;
static auto v=dc::CdrVersion::XCDR2;
constexpr auto e=dc::Endianness::LITTLE;
enum class Kind {FINAL,APPENDABLE,MUTABLE,UNION,APPEND_UNION,MUTABLE_UNION};
template<Kind K>constexpr bool is_union=K==Kind::UNION||K==Kind::APPEND_UNION||K==Kind::MUTABLE_UNION;
struct Value {Sample s;Choice c;};
template<Kind K>std::vector<Value> fixtures(){
    std::vector<Value> out;
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65535),size_t(65536),size_t(65537),size_t(131073)}){
        Value x;x.s=sample(n);x.c.disc=1;x.c.text=x.s.text;out.push_back(x);
    }
    if constexpr(is_union<K>){Value x;x.c.disc=0;x.c.number=0x87654321u;out.push_back(x);}
    return out;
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
template<Kind K>std::vector<uint8_t> encode_wire(const Value& x){
    std::vector<uint8_t> raw;
    if constexpr(K==Kind::APPEND_UNION)raw=ext_union_encode(v,e,dc::Extensibility::APPENDABLE,x.c);
    else if constexpr(K==Kind::MUTABLE_UNION)raw=ext_union_encode(v,e,dc::Extensibility::MUTABLE,x.c);
    else if constexpr(is_union<K>)raw=choice_encode(v,e,x.c);
    else raw=extended_encode(v,e,ext<K>(),x.s);
    dc::CdrBuffer b(v,e);
    check(dc::write_encapsulation(b,enc<K>(),dc::WireContext::RTPS)&&b.write_bytes(raw.data(),raw.size())&&dc::finish_rtps_encapsulation(b),"wire encode");
    return b.bytes();
}
template<Kind K>void decode_wire(const std::vector<uint8_t>& recorded,const Value& x){
    // OpenDDS Recorder exposes logical payload without RTPS alignment bytes,
    // while the encapsulation options retain the original pad count.
    // Reconstitute only that exact, bounded shape at the Recorder boundary.
    auto wire=recorded;
    if(wire.size()>=4&&wire.size()%4){
        const auto pad=static_cast<size_t>(wire[3]&3u);
        check(pad==(4-wire.size()%4)%4,"Recorder missing pad metadata");
        wire.insert(wire.end(),pad,0);
        std::cout<<"Recorder reconstructed tail="<<pad<<std::endl;
    }
    dc::Encapsulation h;
    const bool inspected=dc::inspect_encapsulation(wire.data(),wire.size(),dc::WireContext::RTPS,h,dc::RtpsOptionsPolicy::IGNORE_UNASSIGNED);
    if(!inspected||h.version!=v||h.encoding!=enc<K>()){
        std::cerr<<"OpenDDS wire header reject n="<<wire.size()<<" inspected="<<inspected<<" bytes=";
        for(size_t i=0;i<std::min(wire.size(),size_t(16));++i)std::cerr<<unsigned(wire[i])<<",";
        std::cerr<<std::endl;
        check(false,"wire header");
    }
    dc::CdrBuffer b(h.version,h.endian);
    check(b.borrow_input(wire.data(),wire.size())&&dc::read_encapsulation(b,dc::WireContext::RTPS,h,dc::RtpsOptionsPolicy::IGNORE_UNASSIGNED),"wire bind");
    const std::vector<uint8_t> raw(wire.begin()+b.position(),wire.begin()+b.position()+b.remaining());
    if constexpr(K==Kind::APPEND_UNION)ext_union_decode(h.version,h.endian,dc::Extensibility::APPENDABLE,raw,x.c);
    else if constexpr(K==Kind::MUTABLE_UNION)ext_union_decode(h.version,h.endian,dc::Extensibility::MUTABLE,raw,x.c);
    else if constexpr(is_union<K>)choice_decode(h.version,h.endian,raw,x.c);
    else extended_decode(h.version,h.endian,ext<K>(),raw,x.s,v==dc::CdrVersion::XCDR1&&K==Kind::MUTABLE?dc::Xcdr1MutableProfile::OPENDDS_LEGACY_USER_TYPE:dc::Xcdr1MutableProfile::STRICT);
}
template<Kind K,class T>void fill(T& t,const Value& x){
#ifdef MODERN_MAPPING
    if constexpr(is_union<K>){if(x.c.disc==0)t.choice().number(x.c.number);else t.choice().text(x.c.text);}
    else{t.tag(x.s.tag);t.stamp(x.s.stamp);t.text(x.s.text);}
#else
    if constexpr(is_union<K>){if(x.c.disc==0)t.choice.number(x.c.number);else t.choice.text(x.c.text.c_str());}
    else{t.tag=x.s.tag;t.stamp=x.s.stamp;t.text=x.s.text.c_str();}
#endif
}
template<Kind K,class T>bool equal_value(const T& t,const Value& x){
#ifdef MODERN_MAPPING
    if constexpr(is_union<K>)return t.choice()._d()==x.c.disc&&(x.c.disc==0?t.choice().number()==x.c.number:t.choice().text()==x.c.text);
    else return t.tag()==x.s.tag&&t.stamp()==x.s.stamp&&t.text()==x.s.text;
#else
    if constexpr(is_union<K>)return t.choice._d()==x.c.disc&&(x.c.disc==0?t.choice.number()==x.c.number:x.c.text==t.choice.text());
    else return t.tag==x.s.tag&&t.stamp==x.s.stamp&&x.s.text==t.text.in();
#endif
}
class Record final:public od::RecorderListener {
public:
    std::atomic<int> matched{0};
    std::mutex mutex;
    std::deque<std::vector<uint8_t>> samples;
    void on_recorder_matched(od::Recorder*,const DDS::SubscriptionMatchedStatus& s)override{matched=s.current_count;}
    void on_sample_data_received(od::Recorder*,const od::RawDataSample& s)override{
        std::vector<uint8_t> wire;
        for(const ACE_Message_Block* mb=s.sample_.get();mb;mb=mb->cont()){
            const auto* p=reinterpret_cast<const uint8_t*>(mb->rd_ptr());wire.insert(wire.end(),p,p+mb->length());
        }
        std::cout<<"Recorder raw length="<<wire.size()<<" cdr_encap="<<s.header_.cdr_encapsulation_<<" byte_order="<<s.sample_byte_order_<<" prefix=";
        for(size_t i=0;i<std::min(wire.size(),size_t(4));++i)std::cout<<unsigned(wire[i])<<",";
        std::cout<<std::endl;
        std::lock_guard<std::mutex> lock(mutex);samples.push_back(std::move(wire));
    }
    bool pop(std::vector<uint8_t>& out){std::lock_guard<std::mutex> lock(mutex);if(samples.empty())return false;out=std::move(samples.front());samples.pop_front();return true;}
};
class Replay final:public od::ReplayerListener{
public:
    std::atomic<int> matched{0};
    void on_replayer_matched(od::Replayer*,const DDS::PublicationMatchedStatus& s)override{matched=s.current_count;}
};
template<class F>void until(F f,const char* error){
    auto deadline=std::chrono::steady_clock::now()+30s;
    while(!f()){check(std::chrono::steady_clock::now()<deadline,error);std::this_thread::sleep_for(10ms);}
}
static void barrier(bool codec,const std::string& label){
    const std::string mine="/tmp/"+label+(codec?".codec.done":".vendor.done"),other="/tmp/"+label+(codec?".vendor.done":".codec.done");
    {std::ofstream f(mine);check(bool(f),"barrier create");f<<"ok\n";}
    until([&]{std::ifstream f(other);return bool(f);},"peer completion");
}
template<Kind K,class T,class TS,class DW,class DR>
void run(DDS::DomainParticipant_ptr p,bool codec,const std::string& label){
    DDS::TypeSupport_var ts=new TS;
    check(ts->register_type(p,"")==DDS::RETCODE_OK,"register type");
    CORBA::String_var type=ts->get_type_name();
    DDS::TopicQos tq;check(p->get_default_topic_qos(tq)==DDS::RETCODE_OK,"topic qos");
    tq.representation.value.length(1);tq.representation.value[0]=v==dc::CdrVersion::XCDR1?DDS::XCDR_DATA_REPRESENTATION:DDS::XCDR2_DATA_REPRESENTATION;
    DDS::Topic_var tx=p->create_topic(codec?"codec_to_vendor":"vendor_to_codec",type,tq,0,od::DEFAULT_STATUS_MASK);
    DDS::Topic_var rx=p->create_topic(codec?"vendor_to_codec":"codec_to_vendor",type,tq,0,od::DEFAULT_STATUS_MASK);
    check(!CORBA::is_nil(tx)&&!CORBA::is_nil(rx),"topics");
    DDS::DataWriterQos wq=TheServiceParticipant->initial_DataWriterQos();
    DDS::DataReaderQos rq=TheServiceParticipant->initial_DataReaderQos();
    wq.representation.value.length(1);wq.representation.value[0]=v==dc::CdrVersion::XCDR1?DDS::XCDR_DATA_REPRESENTATION:DDS::XCDR2_DATA_REPRESENTATION;
    rq.representation.value.length(1);rq.representation.value[0]=v==dc::CdrVersion::XCDR1?DDS::XCDR_DATA_REPRESENTATION:DDS::XCDR2_DATA_REPRESENTATION;
    wq.reliability.kind=DDS::RELIABLE_RELIABILITY_QOS;rq.reliability.kind=DDS::RELIABLE_RELIABILITY_QOS;
    wq.history.kind=DDS::KEEP_ALL_HISTORY_QOS;rq.history.kind=DDS::KEEP_ALL_HISTORY_QOS;
    const auto expected=fixtures<K>();
    if(codec){
        auto rec_listener=od::make_rch<Record>();auto rep_listener=od::make_rch<Replay>();
        od::Recorder_var rec=TheServiceParticipant->create_recorder(p,rx,TheServiceParticipant->initial_SubscriberQos(),rq,rec_listener);
        od::Replayer_var rep=TheServiceParticipant->create_replayer(p,tx,TheServiceParticipant->initial_PublisherQos(),wq,rep_listener);
        check(rec.in()!=nullptr&&rep.in()!=nullptr,"recorder/replayer");
        rec->check_encap(false);
        until([&]{return rec_listener->matched.load()==1&&rep_listener->matched.load()==1;},"raw discovery");
        for(const auto& x:expected){
            const auto wire=encode_wire<K>(x);
            od::RawDataSample sample;
            sample.sample_.reset(new ACE_Message_Block(wire.size()));
            check(sample.sample_->copy(reinterpret_cast<const char*>(wire.data()),wire.size())==0,"message block");
            sample.sample_byte_order_=true;sample.encoding_kind_=v==dc::CdrVersion::XCDR1?od::Encoding::KIND_XCDR1:od::Encoding::KIND_XCDR2;
            check(rep->write(sample)==DDS::RETCODE_OK,"replayer write");
        }
        for(const auto& x:expected){
            std::vector<uint8_t> wire;until([&]{return rec_listener->pop(wire);},"recorder take");
            decode_wire<K>(wire,x);
            std::cout<<"NETWORK PASS OpenDDS "<<label<<" vendor->dds-cdr n="<<x.s.text.size()<<" disc="<<x.c.disc<<std::endl;
        }
        barrier(codec,label);
        check(TheServiceParticipant->delete_recorder(rec)==DDS::RETCODE_OK&&TheServiceParticipant->delete_replayer(rep)==DDS::RETCODE_OK,"raw cleanup");
    }else{
        DDS::Publisher_var pub=p->create_publisher(PUBLISHER_QOS_DEFAULT,0,od::DEFAULT_STATUS_MASK);
        DDS::Subscriber_var sub=p->create_subscriber(SUBSCRIBER_QOS_DEFAULT,0,od::DEFAULT_STATUS_MASK);
        check(!CORBA::is_nil(pub)&&!CORBA::is_nil(sub),"pub/sub");
        DDS::DataWriter_var dw=pub->create_datawriter(tx,wq,0,od::DEFAULT_STATUS_MASK);
        DDS::DataReader_var dr=sub->create_datareader(rx,rq,0,od::DEFAULT_STATUS_MASK);
        typename DW::_var_type writer=DW::_narrow(dw);typename DR::_var_type reader=DR::_narrow(dr);
        check(!CORBA::is_nil(writer)&&!CORBA::is_nil(reader),"typed endpoints");
        until([&]{DDS::PublicationMatchedStatus ws;DDS::SubscriptionMatchedStatus rs;return writer->get_publication_matched_status(ws)==DDS::RETCODE_OK&&reader->get_subscription_matched_status(rs)==DDS::RETCODE_OK&&ws.current_count==1&&rs.current_count==1;},"typed discovery");
        for(const auto& x:expected){T value;fill<K>(value,x);check(writer->write(value,DDS::HANDLE_NIL)==DDS::RETCODE_OK,"typed write");}
        for(const auto& x:expected){
            T out;DDS::SampleInfo info;
            until([&]{const auto rc=reader->take_next_sample(out,info);check(rc==DDS::RETCODE_OK||rc==DDS::RETCODE_NO_DATA,"typed take");return rc==DDS::RETCODE_OK&&info.valid_data;},"typed receive");
            check(equal_value<K>(out,x),"typed field equality");
            std::cout<<"NETWORK PASS OpenDDS "<<label<<" dds-cdr->vendor n="<<x.s.text.size()<<" disc="<<x.c.disc<<std::endl;
        }
        const DDS::Duration_t timeout={10,0};check(writer->wait_for_acknowledgments(timeout)==DDS::RETCODE_OK,"typed acknowledgments");
        barrier(codec,label);
    }
}
int main(int argc,char** argv){
    DDS::DomainParticipantFactory_var factory=TheParticipantFactoryWithArgs(argc,argv);
    check(argc==3&&(std::string(argv[1])=="codec"||std::string(argv[1])=="vendor"),"usage: probe codec|vendor kind");
    const bool codec=std::string(argv[1])=="codec";const std::string kind=argv[2];
    DDS::DomainParticipant_var p=factory->create_participant(42,PARTICIPANT_QOS_DEFAULT,0,od::DEFAULT_STATUS_MASK);
    check(!CORBA::is_nil(p),"participant");
#define RUN(K,T) run<Kind::K,T,T##TypeSupportImpl,T##DataWriter,T##DataReader>(p,codec,kind)
#ifdef EXT_NETWORK_UNION
    if(kind=="APPEND_UNION"){RUN(APPEND_UNION,OAppendUnion);}
    else if(kind=="MUTABLE_UNION"){RUN(MUTABLE_UNION,OMutableUnion);}
#else
    if(kind=="MUTABLE1"){v=dc::CdrVersion::XCDR1;RUN(MUTABLE,MappingMutable);}
    else if(kind=="FINAL"){RUN(FINAL,MappingSample);}
    else if(kind=="APPENDABLE"){RUN(APPENDABLE,MappingAppend);}
    else if(kind=="MUTABLE"){RUN(MUTABLE,MappingMutable);}
    else if(kind=="UNION"){RUN(UNION,MappingUnion);}
#endif
    else check(false,"unknown kind");
    check(p->delete_contained_entities()==DDS::RETCODE_OK&&factory->delete_participant(p)==DDS::RETCODE_OK,"cleanup");
    TheServiceParticipant->shutdown();
}
