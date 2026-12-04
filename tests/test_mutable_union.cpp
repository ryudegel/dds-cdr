#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <cstdlib>
#include <stdexcept>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
struct State {size_t disc_calls=0,branch_calls=0;bool no_branch=false,fail=false,throws=false;};
static bool put32(CdrBuffer& b,void*){uint32_t x=7;return b.write_scalar(&x,4);}
static bool put64(CdrBuffer& b,void*){uint64_t x=0x123456789abcdef0ULL;return b.write_scalar(&x,8);}
static bool disc(CdrBuffer& b,void* p){++static_cast<State*>(p)->disc_calls;uint32_t x=0;return b.read_scalar(&x,4)&&x==7;}
static bool branch(CdrBuffer& b,void* p){
    auto& s=*static_cast<State*>(p);++s.branch_calls;
    uint64_t x=0;if(!b.read_scalar(&x,8)||x!=0x123456789abcdef0ULL)return false;
    if(s.throws)throw std::runtime_error("test");
    return !s.fail;
}
static bool select(void* p,uint32_t& id,BodyCodec& fn){id=5;fn=static_cast<State*>(p)->no_branch?nullptr:branch;return true;}
static bool select_write(void*,uint32_t& id,BodyCodec& fn){id=5;fn=put64;return true;}
// Independent widths/flags/lengths from XTypes 1.3 rules (22), (24), (27), (28).
static void golden(CdrVersion v,Endianness e){
    const bool le=e==Endianness::LITTLE;
    const bool v2=v==CdrVersion::XCDR2;
    const std::vector<uint8_t> raw=v2
        ? (le?std::vector<uint8_t>{28,0,0,0, 0,0,0,0xc0, 4,0,0,0, 7,0,0,0, 5,0,0,0x40, 8,0,0,0, 0xf0,0xde,0xbc,0x9a,0x78,0x56,0x34,0x12}
             :std::vector<uint8_t>{0,0,0,28, 0xc0,0,0,0, 0,0,0,4, 0,0,0,7, 0x40,0,0,5, 0,0,0,8, 0x12,0x34,0x56,0x78,0x9a,0xbc,0xde,0xf0})
        : (le?std::vector<uint8_t>{0,0x40,4,0, 7,0,0,0, 5,0,8,0, 0xf0,0xde,0xbc,0x9a,0x78,0x56,0x34,0x12, 2,0x7f,0,0}
             :std::vector<uint8_t>{0x40,0,0,4, 0,0,0,7, 0,5,0,8, 0x12,0x34,0x56,0x78,0x9a,0xbc,0xde,0xf0, 0x7f,2,0,0});
    CdrBuffer b(v,e);
    check(AggregateCodec::write_mutable_union(b,put32,4,select_write,8,nullptr)&&b.bytes()==raw);
    check(b.borrow_input(raw.data(),raw.size()));
    State state;
    check(AggregateCodec::read_mutable_union(b,disc,select,&state)
          &&b.remaining()==0&&state.disc_calls==1&&state.branch_calls==1);
}
struct Spec {uint32_t id;bool mu;};
static std::vector<uint8_t> make(CdrVersion v,Endianness e,const std::vector<Spec>& specs){
    CdrBuffer b(v,e);size_t marker=0;
    if(v==CdrVersion::XCDR2)check(Xcdr2Codec::begin_delimited(b,marker));
    for(const auto& s:specs)check(AggregateCodec::write_mutable_member(b,s.id,s.mu,s.id==5?8:4,s.id==5?put64:put32,nullptr));
    if(v==CdrVersion::XCDR2)check(Xcdr2Codec::end_delimited(b,marker));else check(Xcdr1Codec::write_sentinel(b));
    return b.bytes();
}
int main(){
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        golden(v,e);
        CdrBuffer b(v,e);
        for(const auto& specs:std::vector<std::vector<Spec>>{{{0,true},{5,true}},{{5,true},{0,true}},{{9,false},{5,false},{0,true}}}){
            auto raw=make(v,e,specs);
            const size_t finish=raw.size();raw.push_back(42);
            check(b.borrow_input(raw.data(),raw.size()));
            check(b.configure_decode_limits(specs.size(),128));
            State s;
            check(AggregateCodec::read_mutable_union(b,disc,select,&s)&&s.disc_calls==1&&s.branch_calls==1&&b.position()==finish&&!b.consume_elements(1));
            uint8_t tail=0;check(b.read_bytes(&tail,1)&&tail==42);
            check(b.borrow_input(raw.data(),finish)&&b.configure_decode_limits(specs.size()-1,128));
            s={};check(!AggregateCodec::read_mutable_union(b,disc,select,&s)&&b.position()==0&&s.disc_calls==0);
            check(b.consume_elements(specs.size()-1));
            for(size_t n=0;n<finish;++n){
                check(b.borrow_input(raw.data(),n)&&b.configure_decode_limits(specs.size(),128));
                s={};check(!AggregateCodec::read_mutable_union(b,disc,select,&s)&&b.position()==0);
            }
            check(b.borrow_input(raw.data(),finish));s={};s.fail=true;
            check(!AggregateCodec::read_mutable_union(b,disc,select,&s)&&b.position()==0);
            s={};s.throws=true;bool caught=false;
            try{AggregateCodec::read_mutable_union(b,disc,select,&s);}catch(const std::runtime_error&){caught=true;}
            check(caught&&b.position()==0&&b.consume_elements(specs.size()));
            check(b.reset_output()); // detach before raw is destroyed
        }
        for(const auto& specs:std::vector<std::vector<Spec>>{{{0,true},{5,false},{9,true}},{{5,false}},{{0,true}},{{0,true},{5,false},{5,false}},{{0,true},{0,false},{5,false}}}){
            const auto raw=make(v,e,specs);check(b.borrow_input(raw.data(),raw.size())&&b.configure_decode_limits(128,128));
            State s;check(!AggregateCodec::read_mutable_union(b,disc,select,&s)&&b.position()==0);
            check(b.reset_output());
        }
        // No active branch is legal; an unknown MU member still fails.
        for(bool mu:{false,true}){
            const auto raw=make(v,e,{{0,true},{9,mu}});
            check(b.borrow_input(raw.data(),raw.size())&&b.configure_decode_limits(2,128));
            State s;s.no_branch=true;
            check(AggregateCodec::read_mutable_union(b,disc,select,&s)==!mu&&s.branch_calls==0);
            check(b.reset_output());
        }
        // Force overflow lookup and duplicate checks in both directions.
        std::vector<Spec> many;
        for(uint32_t id=10;id<26;++id)many.push_back({id,false});
        many.push_back({5,true});many.push_back({0,true});
        for(uint32_t duplicate:{0xffffffffu,10u,25u}){
            auto specs=many;if(duplicate!=0xffffffffu)specs.push_back({duplicate,false});
            const auto raw=make(v,e,specs);check(b.borrow_input(raw.data(),raw.size())&&b.configure_decode_limits(specs.size(),128));
            State s;check(AggregateCodec::read_mutable_union(b,disc,select,&s)==(duplicate==0xffffffffu));
            if(duplicate!=0xffffffffu)check(b.position()==0&&s.disc_calls==0);
            else check(b.remaining()==0&&s.disc_calls==1&&s.branch_calls==1);
            check(b.reset_output());
        }
    }
}
