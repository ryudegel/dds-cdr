#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/ValueCodec.h"
#include <utility>
#include <unordered_set>
#include <optional>
namespace dds::cdr {
bool AggregateCodec::write(CdrBuffer& b,Extensibility e,BodyCodec fn,void* ctx){
    CdrBuffer::WriteTransaction tx(b);
    if(!fn||!tx.valid())return false;
    if(b.version()!=CdrVersion::XCDR2||e==Extensibility::FINAL)return tx.commit(fn(b,ctx));
    size_t marker=0;
    return tx.commit(Xcdr2Codec::begin_delimited(b,marker)&&fn(b,ctx)&&Xcdr2Codec::end_delimited(b,marker));
}
bool AggregateCodec::read(CdrBuffer& b,Extensibility e,BodyCodec fn,void* ctx){
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    
    return tx.commit([&]()->bool{
    if(!fn)return false;
    if(b.version()!=CdrVersion::XCDR2||e==Extensibility::FINAL)return fn(b,ctx);
    size_t end=0;
    if(!Xcdr2Codec::read_delimited(b,end))return false;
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
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    
    bool p=false;
    if(b.version()!=CdrVersion::XCDR2||!ValueCodec::read_bool(b,p)||(p&&(!fn||!fn(b,ctx)))||!tx.commit(true))return false;
    present=p;return true;
}
bool AggregateCodec::read_mutable(CdrBuffer& b,MemberReader fn,void* ctx,const uint32_t* required,size_t required_count){
    if(!fn||(!required&&required_count))return false;
    struct State {MemberReader fn;void* ctx;const uint32_t* required;size_t count;};
    auto body=[](CdrBuffer& buf,void* opaque)->bool{
        auto& state=*static_cast<State*>(opaque);
        const bool v2=buf.version()==CdrVersion::XCDR2;
        std::unordered_set<uint32_t> seen;
        std::unordered_set<uint32_t> handled;
        auto complete=[&](){for(size_t i=0;i<state.count;++i)if(!handled.count(state.required[i]))return false;return true;};
        while(!v2||buf.remaining()){
            uint32_t id=0;bool mu=false;size_t end=0;
            if(v2){MemberHeader h;if(!Xcdr2Codec::read_member_header(buf,h))return false;id=h.id;mu=h.must_understand;end=h.end;}
            else{ParameterHeader h;if(!Xcdr1Codec::read_parameter_header(buf,h))return false;if(h.sentinel)return complete();id=h.id;mu=h.must_understand;end=h.end;}
            if(!buf.consume_elements(1)||!seen.insert(id).second)return false;
            CdrBuffer::ScopedReadLimit guard(buf,end);
            std::optional<CdrBuffer::ScopedOrigin> origin;
            if(!v2)origin.emplace(buf);
            if(!guard.valid())return false;
            const size_t start=buf.position();
            const auto result=state.fn(buf,id,state.ctx);
            if(result==MemberResult::ERROR)return false;
            if(result==MemberResult::UNKNOWN){if(mu||buf.position()!=start)return false;}
            else {if(buf.position()!=end)return false;handled.insert(id);}
            if(!buf.seek(end))return false;
        }
        return complete();
    };
    State state{fn,ctx,required,required_count};
    return read(b,Extensibility::MUTABLE,body,&state);
}
bool AggregateCodec::selected_union(CdrBuffer& b,BranchSelector select,void* ctx){
    BodyCodec branch=nullptr;
    return select&&select(b,ctx,branch)&&(!branch||branch(b,ctx));
}
bool AggregateCodec::read_optional_xcdr1(CdrBuffer& b,uint32_t id,bool& present,BodyCodec fn,void* ctx){
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    
    bool p=false;
    const bool ok=[&]()->bool{
        ParameterHeader h;
        if(b.version()!=CdrVersion::XCDR1||!Xcdr1Codec::read_parameter_header(b,h)||h.sentinel||h.id!=id)return false;
        if(h.end==b.position())return true;
        CdrBuffer::ScopedReadLimit guard(b,h.end);
        CdrBuffer::ScopedOrigin origin(b);
        if(!guard.valid()||!fn||!fn(b,ctx)||b.position()!=h.end)return false;
        p=true;return true;
    }();
    if(!tx.commit(ok))return false;
    present=p;return true;
}
bool AggregateCodec::write_optional_xcdr1(CdrBuffer& b,uint32_t id,bool present,uint32_t length,BodyCodec fn,void* ctx){
    if(b.version()!=CdrVersion::XCDR1||(present&&(!fn||!length)))return false;
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid()||!Xcdr1Codec::write_parameter_header(b,id,false,present?length:0))return false;
    const size_t start=b.position();
    const bool ok=[&]{CdrBuffer::ScopedOrigin origin(b);return !present||(fn(b,ctx)&&b.position()-start==length);}();
    return tx.commit(ok);
}
bool AggregateCodec::write_mutable_member(CdrBuffer& b,uint32_t id,bool mu,uint32_t length,BodyCodec fn,void* ctx){
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid()||!fn)return false;
    const bool v1=b.version()==CdrVersion::XCDR1;
    if(v1?!Xcdr1Codec::write_parameter_header(b,id,mu,length):!Xcdr2Codec::write_member_header(b,id,mu,4,length))return false;
    const size_t start=b.position();
    const bool ok=[&]{
        std::optional<CdrBuffer::ScopedOrigin> origin;
        if(v1)origin.emplace(b);
        return fn(b,ctx)&&b.position()-start==length;
    }();
    return tx.commit(ok);
}
bool AggregateCodec::write_mutable_union(CdrBuffer& b,BodyCodec disc,uint32_t dl,UnionSelector select,uint32_t bl,void* ctx){
    if(!disc||!select)return false;
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    size_t marker=0;
    const bool v2=b.version()==CdrVersion::XCDR2;
    if(v2&&!Xcdr2Codec::begin_delimited(b,marker))return false;
    if(!write_mutable_member(b,0,true,dl,disc,ctx))return false;
    uint32_t id=0;BodyCodec branch=nullptr;
    if(!select(ctx,id,branch)||(branch&&(!id||!write_mutable_member(b,id,false,bl,branch,ctx))))return false;
    return tx.commit(v2?Xcdr2Codec::end_delimited(b,marker):Xcdr1Codec::write_sentinel(b));
}
bool AggregateCodec::read_mutable_union(CdrBuffer& b,BodyCodec discriminator,UnionSelector select,void* ctx){
    if(!discriminator||!select)return false;
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    struct State{BodyCodec disc;UnionSelector select;void* ctx;bool got_disc=false;uint32_t id=0;BodyCodec branch=nullptr;};
    State state{discriminator,select,ctx};
    const size_t start=b.position();
    auto first=[](CdrBuffer& buf,uint32_t id,void* opaque){
        auto& s=*static_cast<State*>(opaque);
        if(id!=0){return buf.seek(buf.position()+buf.remaining())?MemberResult::HANDLED:MemberResult::ERROR;}
        if(!s.disc(buf,s.ctx)||!s.select(s.ctx,s.id,s.branch)||(s.branch&&s.id==0))return MemberResult::ERROR;
        s.got_disc=true;return MemberResult::HANDLED;
    };
    const uint32_t required=0;
    if(!read_mutable(b,first,&state,&required,1)||!state.got_disc||!b.seek(start))return false;
    auto second=[](CdrBuffer& buf,uint32_t id,void* opaque){
        auto& s=*static_cast<State*>(opaque);
        if(id==0)return buf.seek(buf.position()+buf.remaining())?MemberResult::HANDLED:MemberResult::ERROR;
        if(!s.branch||id!=s.id)return MemberResult::UNKNOWN;
        return s.branch(buf,s.ctx)?MemberResult::HANDLED:MemberResult::ERROR;
    };
    const uint32_t ids[]={0,state.id};
    return tx.commit(read_mutable(b,second,&state,ids,state.branch?2u:1u));
}
}
