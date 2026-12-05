#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/ValueCodec.h"
#include <utility>
#include "dds/cdr/detail/MutableMemberTracker.h"
#include "dds/cdr/detail/Xcdr1Compat.h"
#include <optional>
#include <limits>
namespace dds::cdr {
namespace {
bool valid_extensibility(Extensibility e) noexcept {
    return e==Extensibility::FINAL||e==Extensibility::APPENDABLE||e==Extensibility::MUTABLE;
}
}
bool AggregateCodec::write(CdrBuffer& b,Extensibility e,BodyCodec fn,void* ctx){
    CdrBuffer::WriteTransaction tx(b);
    if(!fn||!tx.valid()||!valid_extensibility(e))return false;
    if(b.version()!=CdrVersion::XCDR2||e==Extensibility::FINAL)return tx.commit(fn(b,ctx));
    size_t marker=0;
    return tx.commit(Xcdr2Codec::begin_delimited(b,marker)&&fn(b,ctx)&&Xcdr2Codec::end_delimited(b,marker));
}
bool AggregateCodec::read(CdrBuffer& b,Extensibility e,BodyCodec fn,void* ctx){
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    
    return tx.commit([&]()->bool{
    if(!fn||!valid_extensibility(e))return false;
    if(b.version()!=CdrVersion::XCDR2||e==Extensibility::FINAL)return fn(b,ctx);
    size_t end=0;
    if(!Xcdr2Codec::read_delimited_body(b,end))return false;
    CdrBuffer::ScopedReadLimit guard(b,end);
    if(!guard.valid()||!fn(b,ctx))return false;
    return e==Extensibility::APPENDABLE?b.seek(end):b.position()==end;
    }());
}
bool AggregateCodec::union_body(CdrBuffer& b,BodyCodec discriminator,BodyCodec branch,void* ctx){
    return discriminator&&branch&&discriminator(b,ctx)&&branch(b,ctx);
}
bool AggregateCodec::write_union_body(CdrBuffer& b,BodyCodec disc,BodyCodec branch,void* ctx){
    CdrBuffer::WriteTransaction tx(b);
    return tx.valid()&&tx.commit(union_body(b,disc,branch,ctx));
}
bool AggregateCodec::read_union_body(CdrBuffer& b,BodyCodec disc,BodyCodec branch,void* ctx){
    CdrBuffer::ReadTransaction tx(b);
    return b.depth_valid()&&tx.commit(union_body(b,disc,branch,ctx));
}
bool AggregateCodec::write_selected_union(CdrBuffer& b,BranchSelector select,void* ctx){
    CdrBuffer::WriteTransaction tx(b);
    return tx.valid()&&tx.commit(selected_union(b,select,ctx));
}
bool AggregateCodec::read_selected_union(CdrBuffer& b,BranchSelector select,void* ctx){
    CdrBuffer::ReadTransaction tx(b);
    return b.depth_valid()&&tx.commit(selected_union(b,select,ctx));
}
bool AggregateCodec::write_optional(CdrBuffer& b,bool present,BodyCodec fn,void* ctx){
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    return tx.commit([&]()->bool{
    return b.version()==CdrVersion::XCDR2&&(!present||fn)&&ValueCodec::write_bool(b,present)&&(!present||fn(b,ctx));
    }());
}
bool AggregateCodec::read_optional(CdrBuffer& b,bool& present,BodyCodec fn,void* ctx){
    if(b.aliases(&present,sizeof(present)))return false;
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    
    bool p=false;
    if(b.version()!=CdrVersion::XCDR2||!ValueCodec::read_bool(b,p)||(p&&(!fn||!fn(b,ctx)))||!tx.commit(true))return false;
    present=p;return true;
}
bool AggregateCodec::read_mutable(CdrBuffer& b,MemberReader fn,void* ctx,const uint32_t* required,size_t required_count){
    return read_mutable(b,fn,ctx,required,required_count,Xcdr1MutableProfile::STRICT);
}
bool AggregateCodec::read_mutable(CdrBuffer& b,MemberReader fn,void* ctx,const uint32_t* required,size_t required_count,Xcdr1MutableProfile profile){
    Xcdr1CompatOptions options;
    switch(profile){
    case Xcdr1MutableProfile::STRICT:break;
    case Xcdr1MutableProfile::OPENDDS_LEGACY_USER_TYPE:options.header=Xcdr1ParameterProfile::OPENDDS_LEGACY_USER_TYPE;break;
    case Xcdr1MutableProfile::PADDED_LENGTH:options.allow_padded_length=true;break;
    default:return false;
    }
    return read_mutable_with_options(b,fn,ctx,required,required_count,options);
}
bool AggregateCodec::read_mutable_with_options(CdrBuffer& b,MemberReader fn,void* ctx,const uint32_t* required,size_t required_count,Xcdr1CompatOptions options){
    if(!fn||(!required&&required_count)||!detail::valid_compat(b.version(),options))return false;
    struct State {MemberReader fn;void* ctx;const uint32_t* required;size_t count;Xcdr1CompatOptions options;};
    auto body=[](CdrBuffer& buf,void* opaque)->bool{
        auto& state=*static_cast<State*>(opaque);
        const bool v2=buf.version()==CdrVersion::XCDR2;
        detail::MutableMemberTracker members;
        auto complete=[&](){return members.complete(state.required,state.count);};
        while(!v2||buf.remaining()){
            uint32_t id=0;bool mu=false;size_t end=0;
            if(v2){MemberHeader h;if(!Xcdr2Codec::read_member_header(buf,h))return false;id=h.id;mu=h.must_understand;end=h.end;}
            else{ParameterHeader h;if(!Xcdr1Codec::read_parameter_header(buf,h,state.options.header))return false;if(h.sentinel)return complete();id=h.id;mu=h.must_understand;end=h.end;}
            if(!buf.consume_elements(1))return false;
            auto* handled=members.insert(id);
            if(!handled)return false;
            CdrBuffer::ScopedReadLimit guard(buf,end);
            std::optional<CdrBuffer::ScopedOrigin> origin;
            if(!v2)origin.emplace(buf);
            if(!guard.valid())return false;
            const size_t start=buf.position();
            const auto result=state.fn(buf,id,state.ctx);
            if(result==MemberResult::ERROR)return false;
            if(result==MemberResult::UNKNOWN){if(mu||buf.position()!=start)return false;}
            else {
                if(result!=MemberResult::HANDLED&&result!=MemberResult::HANDLED_APPENDABLE)return false;
                const auto tail=result==MemberResult::HANDLED_APPENDABLE?Xcdr1MemberTail::APPENDABLE:Xcdr1MemberTail::EXACT;
                if(!detail::finish_known_member(buf,start,end,tail,state.options))return false;
                *handled=true;
            }
            if(!buf.seek(end))return false;
        }
        return complete();
    };
    State state{fn,ctx,required,required_count,options};
    return read(b,Extensibility::MUTABLE,body,&state);
}
bool AggregateCodec::selected_union(CdrBuffer& b,BranchSelector select,void* ctx){
    BodyCodec branch=nullptr;
    return select&&select(b,ctx,branch)&&(!branch||branch(b,ctx));
}
bool AggregateCodec::read_optional_xcdr1(CdrBuffer& b,uint32_t id,bool& present,BodyCodec fn,void* ctx){
    return read_optional_xcdr1(b,id,present,fn,ctx,Xcdr1MemberTail::EXACT);
}
bool AggregateCodec::read_optional_xcdr1(CdrBuffer& b,uint32_t id,bool& present,BodyCodec fn,void* ctx,Xcdr1MemberTail tail){
    return read_optional_xcdr1(b,id,present,fn,ctx,tail,{});
}
bool AggregateCodec::read_optional_xcdr1(CdrBuffer& b,uint32_t id,bool& present,BodyCodec fn,void* ctx,Xcdr1MemberTail tail,Xcdr1CompatOptions options){
    if(b.version()!=CdrVersion::XCDR1||!detail::valid_compat(b.version(),options)||
       !detail::valid_tail(tail)||b.aliases(&present,sizeof(present)))return false;
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    
    bool p=false;
    const bool ok=[&]()->bool{
        ParameterHeader h;
        if(!Xcdr1Codec::read_parameter_header(b,h,options.header)||h.sentinel||h.id!=id)return false;
        const size_t start=b.position();
        if(h.end==start)return true;
        CdrBuffer::ScopedReadLimit guard(b,h.end);
        CdrBuffer::ScopedOrigin origin(b);
        if(!guard.valid()||!fn||!fn(b,ctx))return false;
        if(!detail::finish_known_member(b,start,h.end,tail,options))return false;
        p=true;return true;
    }();
    if(!tx.commit(ok))return false;
    present=p;return true;
}
bool AggregateCodec::write_optional_xcdr1(CdrBuffer& b,uint32_t id,bool present,uint32_t length,BodyCodec fn,void* ctx){
    return write_optional_xcdr1(b,id,present,length,fn,ctx,false);
}
bool AggregateCodec::write_optional_xcdr1(CdrBuffer& b,uint32_t id,bool present,uint32_t length,BodyCodec fn,void* ctx,bool mu){
    if(b.version()!=CdrVersion::XCDR1||(present&&(!fn||!length)))return false;
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid()||!Xcdr1Codec::write_parameter_header(b,id,mu,present?length:0))return false;
    const size_t start=b.position();
    const bool ok=[&]{CdrBuffer::ScopedOrigin origin(b);return !present||(fn(b,ctx)&&b.position()-start==length);}();
    return tx.commit(ok);
}
bool AggregateCodec::write_mutable_member(CdrBuffer& b,uint32_t id,bool mu,uint32_t length,BodyCodec fn,void* ctx){
    return write_mutable_member_impl(b,id,mu,length,fn,ctx,false);
}
bool AggregateCodec::write_mutable_member_compact(CdrBuffer& b,uint32_t id,bool mu,uint32_t length,BodyCodec fn,void* ctx){
    return write_mutable_member_impl(b,id,mu,length,fn,ctx,true);
}
bool AggregateCodec::write_mutable_member_impl(CdrBuffer& b,uint32_t id,bool mu,uint32_t length,BodyCodec fn,void* ctx,bool compact){
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid()||!fn)return false;
    const bool v1=b.version()==CdrVersion::XCDR1;
    if(v1?!Xcdr1Codec::write_parameter_header(b,id,mu,length):!Xcdr2Codec::write_member_header(b,id,mu,compact?Xcdr2Codec::compact_length_code(length):uint8_t(4),length))return false;
    const size_t start=b.position();
    const bool ok=[&]{
        std::optional<CdrBuffer::ScopedOrigin> origin;
        if(v1)origin.emplace(b);
        return fn(b,ctx)&&b.position()-start==length;
    }();
    return tx.commit(ok);
}
bool AggregateCodec::write_mutable_member_sized(CdrBuffer& b,uint32_t id,bool mu,BodyCodec fn,void* ctx){
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid()||!fn||id>=0x0fffffffu)return false;
    const bool v1=b.version()==CdrVersion::XCDR1;
    // Reserve the final header form from the outset. No insertion or
    // relocation of serialized payload, even when the length exceeds 64 KiB.
    if(v1){
        const uint32_t extended=b.endianness()==Endianness::LITTLE?0x00087f01u:0x7f010008u;
        const uint32_t member=id|(mu?0x40000000u:0u);
        const uint32_t zero=0;
        if(!b.write_scalar(&extended,4)||!b.write_scalar(&member,4)||!b.write_scalar(&zero,4))return false;
    }else if(!Xcdr2Codec::write_member_header(b,id,mu,4,0))return false;
    const size_t start=b.position();
    const bool ok=[&]{
        std::optional<CdrBuffer::ScopedOrigin> origin;
        if(v1)origin.emplace(b);
        return fn(b,ctx);
    }();
    if(!ok||b.position()<start)return false;
    const size_t length=b.position()-start;
    if(length>std::numeric_limits<uint32_t>::max())return false;
    return tx.commit(b.patch_u32(start-4,static_cast<uint32_t>(length)));
}
bool AggregateCodec::write_mutable_member_reused_length(CdrBuffer& b,uint32_t id,bool mu,uint8_t lc,BodyCodec fn,void* ctx){
    if(b.version()!=CdrVersion::XCDR2||lc<5||lc>7||!fn)return false;
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid()||!Xcdr2Codec::write_member_header(b,id,mu,lc))return false;
    const size_t start=b.position();
    if(!fn(b,ctx)||b.position()<start||b.position()-start<4)return false;
    const auto* p=b.bytes().data()+start;
    uint32_t count=0;
    for(unsigned i=0;i<4;++i){
        const unsigned shift=8u*(b.endianness()==Endianness::LITTLE?i:3u-i);
        count|=static_cast<uint32_t>(p[i])<<shift;
    }
    const size_t width=lc==5?1u:lc==6?4u:8u;
    const size_t payload=b.position()-start-4;
    // Division first: avoid multiplication overflow on 32-bit targets.
    return tx.commit(payload%width==0&&payload/width==count);
}
bool AggregateCodec::write_mutable_union(CdrBuffer& b,BodyCodec disc,uint32_t dl,UnionSelector select,uint32_t bl,void* ctx){
    return write_mutable_union(b,disc,dl,select,bl,ctx,false);
}
bool AggregateCodec::write_mutable_union(CdrBuffer& b,BodyCodec disc,uint32_t dl,UnionSelector select,uint32_t bl,void* ctx,bool mu){
    if(!disc||!select)return false;
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    size_t marker=0;
    const bool v2=b.version()==CdrVersion::XCDR2;
    if(v2&&!Xcdr2Codec::begin_delimited(b,marker))return false;
    if(!write_mutable_member(b,0,true,dl,disc,ctx))return false;
    uint32_t id=0;BodyCodec branch=nullptr;
    if(!select(ctx,id,branch)||(branch&&(!id||!write_mutable_member(b,id,mu,bl,branch,ctx))))return false;
    return tx.commit(v2?Xcdr2Codec::end_delimited(b,marker):Xcdr1Codec::write_sentinel(b));
}
bool AggregateCodec::write_mutable_union_sized(CdrBuffer& b,BodyCodec disc,uint32_t dl,UnionSelector select,void* ctx,bool mu){
    if(!disc||!select)return false;
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    size_t marker=0;
    const bool v2=b.version()==CdrVersion::XCDR2;
    if(v2&&!Xcdr2Codec::begin_delimited(b,marker))return false;
    if(!write_mutable_member_compact(b,0,true,dl,disc,ctx))return false;
    uint32_t id=0;BodyCodec branch=nullptr;
    if(!select(ctx,id,branch)||(branch&&(!id||!write_mutable_member_sized(b,id,mu,branch,ctx))))return false;
    return tx.commit(v2?Xcdr2Codec::end_delimited(b,marker):Xcdr1Codec::write_sentinel(b));
}

}
