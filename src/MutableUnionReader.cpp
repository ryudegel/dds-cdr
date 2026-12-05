#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/detail/Xcdr1Compat.h"
#include <array>
#include <optional>
#include <unordered_map>

namespace dds::cdr {
namespace {
struct MemberRange {
    uint32_t id;
    bool must_understand;
    size_t start,end;
};

// Typical unions have only two members. Keep the common case inline;
// allocate a hash table only when the inline capacity is exceeded.
class MemberIndex {
    static constexpr size_t inline_capacity=8;
    std::array<MemberRange,inline_capacity> local_{};
    size_t used_=0;
    std::optional<std::unordered_map<uint32_t,MemberRange>> extra_;
public:
    const MemberRange* find(uint32_t id) const {
        for(size_t i=0;i<used_;++i)if(local_[i].id==id)return &local_[i];
        if(extra_){
            const auto it=extra_->find(id);
            if(it!=extra_->end())return &it->second;
        }
        return nullptr;
    }
    bool insert(MemberRange member){
        if(find(member.id))return false;
        if(used_<inline_capacity)local_[used_++]=member;
        else {
            if(!extra_)extra_.emplace();
            extra_->emplace(member.id,member);
        }
        return true;
    }
};

bool decode_member(CdrBuffer& b,const MemberRange& member,BodyCodec codec,void* ctx,Xcdr1MemberTail tail,Xcdr1CompatOptions options){
    if(!b.seek(member.start))return false;
    CdrBuffer::ScopedReadLimit limit(b,member.end);
    if(!limit.valid())return false;
    std::optional<CdrBuffer::ScopedOrigin> origin;
    if(b.version()==CdrVersion::XCDR1)origin.emplace(b);
    return codec(b,ctx)&&detail::finish_known_member(b,member.start,member.end,tail,options);
}
struct UnionReadState {
    BodyCodec discriminator;
    AggregateCodec::UnionSelector select;
    void* context;
    MutableUnionReadOptions options;
    Xcdr1CompatOptions compat;
    bool branch_present=false;
};
bool read_union_body_indexed(CdrBuffer& b,void* opaque){
    auto& state=*static_cast<UnionReadState*>(opaque);
    const bool v2=b.version()==CdrVersion::XCDR2;
    MemberIndex members;
    size_t required_branch_members=0;
    // Scan all headers exactly once. Member data is skipped, not copied.
    while(!v2||b.remaining()){
        MemberRange member{};
        if(v2){
            MemberHeader h;
            if(!Xcdr2Codec::read_member_header(b,h))return false;
            member={h.id,h.must_understand,b.position(),h.end};
        }else{
            ParameterHeader h;
            if(!Xcdr1Codec::read_parameter_header(b,h,state.compat.header))return false;
            if(h.sentinel)break;
            member={h.id,h.must_understand,b.position(),h.end};
        }
        if(!b.consume_elements(1)||!members.insert(member)||!b.seek(member.end))return false;
        if(member.id!=0&&member.must_understand&&++required_branch_members>1)return false;
    }
    const size_t finish=b.position();
    const auto* disc=members.find(0);
    if(!disc||!decode_member(b,*disc,state.discriminator,state.context,Xcdr1MemberTail::EXACT,state.compat))return false;
    uint32_t id=0;
    BodyCodec branch=nullptr;
    if(!state.select(state.context,id,branch)||(branch&&id==0))return false;
    const auto* selected=branch?members.find(id):nullptr;
    if(branch&&!selected&&!state.options.allow_missing_selected)return false;
    // The discriminator and the selected branch are the only understood members.
    if(required_branch_members!=(selected&&selected->must_understand?size_t(1):size_t(0)))return false;
    if(selected&&!decode_member(b,*selected,branch,state.context,state.options.selected_tail,state.compat))return false;
    if(!b.seek(finish))return false;
    state.branch_present=selected!=nullptr;
    return true;
}
}
bool AggregateCodec::read_mutable_union(CdrBuffer& b,BodyCodec discriminator,UnionSelector select,void* ctx){
    bool branch_present=false;
    return read_mutable_union(b,discriminator,select,ctx,{},branch_present);
}
bool AggregateCodec::read_mutable_union(CdrBuffer& b,BodyCodec discriminator,UnionSelector select,void* ctx,
                                         MutableUnionReadOptions options,bool& branch_present){
    return read_mutable_union(b,discriminator,select,ctx,options,branch_present,{});
}
bool AggregateCodec::read_mutable_union(CdrBuffer& b,BodyCodec discriminator,UnionSelector select,void* ctx,
                                         MutableUnionReadOptions options,bool& branch_present,Xcdr1CompatOptions compat){
    if(!discriminator||!select||!detail::valid_compat(b.version(),compat)||
       !detail::valid_tail(options.selected_tail)||b.aliases(&branch_present,sizeof(branch_present)))return false;
    UnionReadState state{discriminator,select,ctx,options,compat,false};
    // Aggregate::read provides the transaction and the XCDR2 DHEADER boundary.
    if(!read(b,Extensibility::MUTABLE,read_union_body_indexed,&state))return false;
    branch_present=state.branch_present;
    return true;
}
}
