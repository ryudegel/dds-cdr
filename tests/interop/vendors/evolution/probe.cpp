// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "../extended_sample.h"
#include "EvolutionPubSubTypes.hpp"
#include "dds/cdr/Xcdr2Codec.h"
#include <cstring>
using namespace interop;
using eprosima::fastdds::rtps::SerializedPayload_t;
using eprosima::fastdds::dds::DataRepresentationId_t;
constexpr auto v=dc::CdrVersion::XCDR2;
struct Evolution {uint32_t tag=0;std::string text;bool newer=false;bool mu=false;};
static bool put_tag_e(dc::CdrBuffer& b,void* p){return b.write_scalar(&static_cast<Evolution*>(p)->tag,4);}
static bool get_tag_e(dc::CdrBuffer& b,void* p){return b.read_scalar(&static_cast<Evolution*>(p)->tag,4);}
static bool put_text_e(dc::CdrBuffer& b,void* p){return dc::ValueCodec::write_string(b,static_cast<Evolution*>(p)->text,262144);}
static bool get_text_e(dc::CdrBuffer& b,void* p){return dc::ValueCodec::read_string(b,static_cast<Evolution*>(p)->text,262144);}
static bool append_put(dc::CdrBuffer& b,void* p){return put_tag_e(b,p)&&(!static_cast<Evolution*>(p)->newer||put_text_e(b,p));}
static bool append_get(dc::CdrBuffer& b,void* p){
    auto& x=*static_cast<Evolution*>(p);
    return get_tag_e(b,p)&&(!x.newer||!b.remaining()||get_text_e(b,p));
}
static bool mutable_put(dc::CdrBuffer& b,void* p){
    auto& x=*static_cast<Evolution*>(p);
    return (!x.newer||dc::AggregateCodec::write_mutable_member_sized(b,5,x.mu,put_text_e,p))&&dc::AggregateCodec::write_mutable_member_compact(b,0,false,4,put_tag_e,p);
}
static dc::MemberResult mutable_get(dc::CdrBuffer& b,uint32_t id,void* p){
    auto& x=*static_cast<Evolution*>(p);
    if(id==0)return get_tag_e(b,p)?dc::MemberResult::HANDLED:dc::MemberResult::ERROR;
    if(id==5&&x.newer)return get_text_e(b,p)?dc::MemberResult::HANDLED:dc::MemberResult::ERROR;
    return dc::MemberResult::UNKNOWN;
}
static std::vector<uint8_t> core_write(dc::Extensibility ext,dc::Endianness e,Evolution x){
    dc::CdrBuffer b(v,e);const auto enc=ext==dc::Extensibility::APPENDABLE?dc::Encoding::DELIMITED:dc::Encoding::PARAMETER_LIST;
    check(dc::write_encapsulation(b,enc,dc::WireContext::RTPS)&&dc::AggregateCodec::write(b,ext,ext==dc::Extensibility::APPENDABLE?append_put:mutable_put,&x),"core evolution encode");
    return b.bytes();
}
static bool core_read(dc::Extensibility ext,const std::vector<uint8_t>& wire,Evolution& x){
    if(wire.size()<4)return false;
    const auto e=wire[1]&1?dc::Endianness::LITTLE:dc::Endianness::BIG;
    const auto enc=ext==dc::Extensibility::APPENDABLE?dc::Encoding::DELIMITED:dc::Encoding::PARAMETER_LIST;
    // Generated direct serialization exposes logical body, not RTPS padding.
    dc::CdrBuffer h(v,e);if(!dc::write_encapsulation(h,enc,dc::WireContext::RTPS)||wire[0]!=h.bytes()[0]||wire[1]!=h.bytes()[1])return false;
    dc::CdrBuffer b(v,e);if(!b.borrow_input(wire.data()+4,wire.size()-4))return false;
    Evolution staged;staged.newer=x.newer;
    const uint32_t required[]={0};
    const bool ok=ext==dc::Extensibility::APPENDABLE?dc::AggregateCodec::read(b,ext,append_get,&staged):dc::AggregateCodec::read_mutable(b,mutable_get,&staged,required,1);
    if(!ok||b.remaining()!=0)return false;
    x=std::move(staged);return true;
}
template<class Pub,class T>std::vector<uint8_t> vendor_write(T& t){
    Pub pub;SerializedPayload_t p(512u*1024u);
    check(pub.serialize(&t,p,DataRepresentationId_t::XCDR2_DATA_REPRESENTATION)&&p.length>=4,"vendor evolution encode");
    return {p.data,p.data+p.length};
}
template<class Pub,class T>bool vendor_read(const std::vector<uint8_t>& w,T& out){
    Pub pub;SerializedPayload_t p(static_cast<uint32_t>(w.size()));
    std::memcpy(p.data,w.data(),w.size());p.length=static_cast<uint32_t>(w.size());
    return pub.deserialize(p,&out);
}
template<class Old,class New,class OldPub,class NewPub>void evolution(dc::Extensibility ext,const char* name,size_t n){
    Evolution source;source.tag=0x12345678u;source.text=sample(n).text;source.newer=true;
    Old old;old.tag(source.tag);New newer;newer.tag(source.tag);newer.text(source.text);
    auto old_wire=vendor_write<OldPub>(old),new_wire=vendor_write<NewPub>(newer);
    Evolution a;a.newer=true;check(core_read(ext,old_wire,a)&&a.tag==source.tag&&a.text.empty(),"vendor old -> core new");
    Evolution b;check(core_read(ext,new_wire,b)&&b.tag==source.tag&&b.text.empty(),"vendor new -> core old");
    for(auto e:{dc::Endianness::LITTLE,dc::Endianness::BIG}){
        auto old_source=source;old_source.newer=false;
        New new_out;Old old_out;
        auto cw_old=core_write(ext,e,old_source),cw_new=core_write(ext,e,source);
        check(vendor_read<NewPub>(cw_old,new_out)&&new_out.tag()==source.tag&&new_out.text().size()==0,"core old -> vendor new");
        check(vendor_read<OldPub>(cw_new,old_out)&&old_out.tag()==source.tag,"core new -> vendor old");
        // Keep decode failure transactional at adapter object boundary.
        for(size_t trim:{size_t(1),size_t(4)}){
            auto truncated=cw_new;truncated.resize(truncated.size()-trim);
            Evolution preserved;preserved.tag=99;preserved.text="sentinel";preserved.newer=true;
            check(!core_read(ext,truncated,preserved)&&preserved.tag==99&&preserved.text=="sentinel","evolution truncation");
        }
        std::cout<<"EVOLUTION PASS "<<name<<" n="<<n<<" core_order="<<(e==dc::Endianness::LITTLE?"LE":"BE")<<std::endl;
    }
}
int main(){
    for(size_t n:{size_t(0),size_t(1),size_t(7),size_t(65535),size_t(65536),size_t(65537),size_t(131073)}){
        evolution<AppendOld,AppendNew,AppendOldPubSubType,AppendNewPubSubType>(dc::Extensibility::APPENDABLE,"APPENDABLE",n);
        evolution<MutableOld,MutableNew,MutableOldPubSubType,MutableNewPubSubType>(dc::Extensibility::MUTABLE,"MUTABLE",n);
        MutableRequired req;req.tag(7);req.text(sample(n).text);
        auto raw=vendor_write<MutableRequiredPubSubType>(req);Evolution old;old.tag=99;
        // Inspect the generated wire independently before attributing a failure.
        dc::CdrBuffer body(v,raw[1]&1?dc::Endianness::LITTLE:dc::Endianness::BIG);
        check(body.borrow_input(raw.data()+4,raw.size()-4),"MU body");
        size_t end=0;check(dc::Xcdr2Codec::read_delimited(body,end)&&end==raw.size()-4,"MU delimiter");
        bool found=false,marked=false;
        while(body.position()<end){
            dc::MemberHeader h;check(dc::Xcdr2Codec::read_member_header(body,h)&&h.end<=end,"MU header");
            if(h.id==5){found=true;marked=h.must_understand;}
            check(body.seek(h.end),"MU seek");
        }
        check(found,"generated member 5");
        Evolution known;known.newer=true;
        check(core_read(dc::Extensibility::MUTABLE,raw,known)&&known.tag==7&&known.text==sample(n).text,"known generated MU value");
        const bool accepted=core_read(dc::Extensibility::MUTABLE,raw,old);
        check(marked?(!accepted&&old.tag==99):(accepted&&old.tag==7),"wire MU semantics");
        std::cout<<"EVOLUTION "<<(marked?"PASS GENERATED_MU_REJECT":"LIMITATION GENERATED_MU_NOT_SET")<<" n="<<n<<std::endl;
        for(auto e:{dc::Endianness::LITTLE,dc::Endianness::BIG}){
            Evolution source;source.tag=7;source.text=sample(n).text;source.newer=true;source.mu=true;
            auto strict=core_write(dc::Extensibility::MUTABLE,e,source);
            Evolution prior;prior.tag=99;
            check(!core_read(dc::Extensibility::MUTABLE,strict,prior)&&prior.tag==99,"core unknown MU reject");
            prior.newer=true;
            check(core_read(dc::Extensibility::MUTABLE,strict,prior)&&prior.tag==7&&prior.text==source.text,"core known MU accept");
            MutableOld vendor_old;
            const bool vendor_accept=vendor_read<MutableOldPubSubType>(strict,vendor_old);
            std::cout<<"EVOLUTION PASS CORE_MU_REJECT n="<<n<<" order="<<(e==dc::Endianness::LITTLE?"LE":"BE")<<" vendor_unknown_accept="<<vendor_accept<<std::endl;
        }
    }
}
