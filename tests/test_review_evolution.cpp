#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <cstdlib>
using namespace dds::cdr;
namespace {
void check(bool ok){if(!ok)std::abort();}
struct State { unsigned tags=0; unsigned branches=0; };
bool put_pair(CdrBuffer& b,void*){const uint32_t a=11,c=22;return b.write_scalar(&a,4)&&b.write_scalar(&c,4);}
bool put_tag(CdrBuffer& b,void*){const uint32_t x=7;return b.write_scalar(&x,4);}
bool get_first(CdrBuffer& b,void*){uint32_t x=0;return b.read_scalar(&x,4)&&x==11;}
bool get_tag(CdrBuffer& b,void* p){++static_cast<State*>(p)->tags;uint32_t x=0;return b.read_scalar(&x,4)&&x==7;}
bool get_branch(CdrBuffer& b,void* p){++static_cast<State*>(p)->branches;return get_first(b,nullptr);}
bool select(void*,uint32_t& id,BodyCodec& fn){id=5;fn=get_branch;return true;}
MemberResult exact(CdrBuffer& b,uint32_t id,void*){return id==1&&get_first(b,nullptr)?MemberResult::HANDLED:MemberResult::ERROR;}
MemberResult evolve(CdrBuffer& b,uint32_t id,void*){return id==1&&get_first(b,nullptr)?MemberResult::HANDLED_APPENDABLE:MemberResult::ERROR;}
void end_union(CdrBuffer& b,size_t marker){
    check(b.version()==CdrVersion::XCDR1?Xcdr1Codec::write_sentinel(b):Xcdr2Codec::end_delimited(b,marker));
}
}
int main(){
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        const bool le=e==Endianness::LITTLE;
        CdrBuffer b(CdrVersion::XCDR1,e);
        check(AggregateCodec::write_mutable_member(b,1,false,8,put_pair,nullptr)&&Xcdr1Codec::write_sentinel(b));
        const auto mutable_sample=b.bytes();
        check(b.load(mutable_sample.data(),mutable_sample.size()));
        check(!AggregateCodec::read_mutable(b,exact,nullptr)&&b.position()==0);
        check(AggregateCodec::read_mutable(b,evolve,nullptr)&&b.remaining()==0);
        for(uint32_t id:{uint32_t(3),uint32_t(0x12345)}){
            check(b.reset_output());
            check(AggregateCodec::write_optional_xcdr1(b,id,true,8,put_pair,nullptr,true));
            const auto sample=b.bytes();
            if(id==3)check(sample[le?1u:0u]==0x40u);
            else{check(sample[le?0u:1u]==0x01u);check(sample[le?7u:4u]==0x40u);}
            check(b.load(sample.data(),sample.size()));
            ParameterHeader ph;
            check(Xcdr1Codec::read_parameter_header(b,ph)&&ph.id==id&&ph.must_understand&&ph.end==sample.size());
            check(b.seek(0));
            bool present=false;
            check(!AggregateCodec::read_optional_xcdr1(b,id,present,get_first,nullptr)&&!present&&b.position()==0);
            check(AggregateCodec::read_optional_xcdr1(b,id,present,get_first,nullptr,Xcdr1MemberTail::APPENDABLE)
                  &&present&&b.remaining()==0);
        }
        for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2}){
            CdrBuffer u(v,e);size_t marker=0;
            if(v==CdrVersion::XCDR2)check(Xcdr2Codec::begin_delimited(u,marker));
            check(AggregateCodec::write_mutable_member(u,0,true,4,put_tag,nullptr));
            end_union(u,marker);
            const auto emitted=u.bytes();
            check(u.load(emitted.data(),emitted.size()));
            State state;
            bool branch_present=true;
            check(!AggregateCodec::read_mutable_union(u,get_tag,select,&state,{},branch_present)
                  &&branch_present&&u.position()==0);
            check(AggregateCodec::read_mutable_union(u,get_tag,select,&state,{Xcdr1MemberTail::EXACT,true},branch_present)
                  &&!branch_present&&state.branches==0&&u.remaining()==0);
            check(u.reset_output());
            if(v==CdrVersion::XCDR2)check(Xcdr2Codec::begin_delimited(u,marker));
            check(AggregateCodec::write_mutable_member(u,0,true,4,put_tag,nullptr));
            check(AggregateCodec::write_mutable_member(u,5,true,8,put_pair,nullptr));
            end_union(u,marker);
            const auto extended=u.bytes();
            check(u.load(extended.data(),extended.size()));
            state={};branch_present=false;
            const bool expected=v==CdrVersion::XCDR1;
            check(AggregateCodec::read_mutable_union(u,get_tag,select,&state,{Xcdr1MemberTail::APPENDABLE,false},branch_present)==expected);
            check(branch_present==expected&&u.position()==(expected?extended.size():0u));
            check(u.reset_output());
            if(v==CdrVersion::XCDR2)check(Xcdr2Codec::begin_delimited(u,marker));
            check(AggregateCodec::write_mutable_member(u,0,true,4,put_tag,nullptr));
            check(AggregateCodec::write_mutable_member(u,5,true,4,put_tag,nullptr));
            check(AggregateCodec::write_mutable_member(u,6,true,4,put_tag,nullptr));
            end_union(u,marker);
            const auto conflicting=u.bytes();
            check(u.load(conflicting.data(),conflicting.size()));
            state={};branch_present=false;
            check(!AggregateCodec::read_mutable_union(u,get_tag,select,&state,{},branch_present)
                  &&state.tags==0&&state.branches==0&&!branch_present&&u.position()==0);
        }
    }
}
