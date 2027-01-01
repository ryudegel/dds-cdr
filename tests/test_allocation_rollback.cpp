// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr1Codec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <cstdlib>
#include <new>
#include <iostream>
#include <algorithm>
#include <stdexcept>
using namespace dds::cdr;
// Single-threaded test only. No allocation instrumentation in the engine.
namespace {
bool armed=false; size_t attempts=0,fail_at=0;
void begin(size_t fail=0){attempts=0;fail_at=fail;armed=true;}
size_t end(){armed=false;return attempts;}
void check(bool ok){if(!ok)std::abort();}
}
// 시험 전용 간접 호출로 대체 delete의 free가 호출자에 인라인되는 것을 막는다.
namespace { void (*volatile release_memory)(void*) = std::free; }
void* operator new(size_t n){
    if(armed&&++attempts==fail_at)throw std::bad_alloc();
    if(void* p=std::malloc(n?n:1))return p;
    throw std::bad_alloc();
}
void* operator new[](size_t n){return ::operator new(n);}
void operator delete(void* p) noexcept {release_memory(p);}
void operator delete[](void* p) noexcept {release_memory(p);}
void operator delete(void* p,size_t) noexcept {release_memory(p);}
void operator delete[](void* p,size_t) noexcept {release_memory(p);}
namespace {
size_t injected=0, zero_alloc=0;
template<class F> void expect_alloc_failure(F f,size_t index){
    begin(index);bool caught=false;
    try{(void)f();}catch(const std::bad_alloc&){caught=true;}catch(...){end();throw;}
    const auto n=end();check(caught&&n==index);++injected;
}
template<class F> void expect_no_alloc(F f,bool expected){
    begin(1);bool result=false;bool caught=false;
    try{result=f();}catch(const std::bad_alloc&){caught=true;}catch(...){end();throw;}
    const auto n=end();check(!caught&&n==0&&result==expected);++zero_alloc;
}
void word(std::vector<uint8_t>& out,uint32_t x,unsigned w,Endianness e){for(unsigned i=0;i<w;++i)out.push_back(static_cast<uint8_t>(x>>(8*(e==Endianness::LITTLE?i:w-1-i))));}
// Exercise hash overflow via public aggregate readers; callbacks write only
// into the staging state. Failure may alter staging, never the destination.
struct Published {size_t calls=0;bool present=false;};
bool put_short(CdrBuffer& b,void*){return ValueCodec::write_string(b,"A",1);}
bool get_short(CdrBuffer& b,void* p){
    std::string s;
    if(!ValueCodec::read_string(b,s,1)||s!="A")return false;
    ++static_cast<Published*>(p)->calls;return true;
}
MemberResult get_member(CdrBuffer& b,uint32_t,void* p){return get_short(b,p)?MemberResult::HANDLED:MemberResult::ERROR;}
bool select_branch(void*,uint32_t& id,BodyCodec& fn){id=1;fn=get_short;return true;}
size_t hash_failures=0,hash_cases=0;
void hash_overflow(CdrVersion v,Endianness e){
    for(bool is_union:{false,true})for(size_t extra:{size_t(1),size_t(33)})
    for(bool borrowed:{false,true}){
        const size_t n=(is_union?8:32)+extra;
        CdrBuffer writer(v,e);size_t marker=0;
        if(v==CdrVersion::XCDR2)check(Xcdr2Codec::begin_delimited(writer,marker));
        // Both union selector and discriminator deliberately fall in overflow.
        std::vector<uint32_t> required;
        for(size_t j=0;j<n;++j){
            const auto id=static_cast<uint32_t>(n-1-j+(is_union?0:1));
            required.push_back(id);
            check(AggregateCodec::write_mutable_member(writer,id,false,6,put_short,nullptr));
        }
        check(v==CdrVersion::XCDR2?Xcdr2Codec::end_delimited(writer,marker):Xcdr1Codec::write_sentinel(writer));
        const auto raw=writer.bytes();
        CdrBuffer b(v,e);
        auto init=[&](){check(borrowed?b.borrow_input(raw.data(),raw.size()):b.load(raw.data(),raw.size()));check(b.set_string_validation(StringValidation::Strict)&&b.configure_decode_budgets(n,is_union?4:2*n,16));};
        Published dst{999,true};
        auto get=[&](){return b.decode_atomic(dst,[&](CdrBuffer& x,Published& stage){
            if(is_union)return AggregateCodec::read_mutable_union(x,get_short,select_branch,&stage,{},stage.present);
            return AggregateCodec::read_mutable(x,get_member,&stage,required.data(),required.size());
        });};
        auto complete=[&](){check(dst.calls==(is_union?2:n)&&dst.present==is_union&&b.idle()&&b.remaining()==0&&!b.consume_elements(1));};
        init();begin();check(get());const auto allocations=end();check(allocations>0);complete();
        for(size_t k=1;k<=allocations;++k){
            init();dst={999,true};const auto* ptr=b.input_data();
            expect_alloc_failure(get,k);++hash_failures;
            check(dst.calls==999&&dst.present&&b.idle()&&b.position()==0&&b.remaining()==raw.size()&&b.input_data()==ptr);
            check(get());complete(); // retry without resetting either budget
        }
        ++hash_cases;
    }
}

}
int main(){
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto e:{Endianness::LITTLE,Endianness::BIG}){
        hash_overflow(v,e);
        constexpr size_t n=65539;
        CdrBuffer b(v,e);
        const std::string narrow(n,'A');
        const std::u16string wide(n,u'\ud55c');
        std::vector<uint8_t> values(n*8);for(size_t i=0;i<values.size();++i)values[i]=static_cast<uint8_t>(i%251);
        for(auto policy:{StringValidation::Basic,StringValidation::Strict}){
            check(b.reset_output()&&b.set_string_validation(policy));
            // Writer growth: inject every actual allocation in a nested write.
            for(int kind=0;kind<3;++kind){
                auto put=[&](){return kind==0?ValueCodec::write_string(b,narrow,n):kind==1?ValueCodec::write_wstring(b,wide,n):ValueCodec::write_primitive_sequence(b,values.data(),n,8,n);};
                auto init=[&](){check(b.release_storage());const uint8_t marker=0x5a;check(b.write_bytes(&marker,1));};
                init();begin();check(put());const auto allocations=end();const auto golden=b.bytes();check(allocations>0);
                for(size_t k=1;k<=allocations;++k){
                    init();expect_alloc_failure(put,k);check(b.idle()&&b.position()==1&&b.bytes().size()==1&&b.bytes()[0]==0x5a);
                    check(put()&&b.bytes()==golden);
                }
                init();check(b.reserve_output(golden.size()));expect_no_alloc(put,true);check(b.bytes()==golden);
                // Fresh read allocation failure must restore budget and cursor;
                // retry without reload proves that the exact budget was restored.
                check(b.borrow_input(golden.data(),golden.size())&&b.seek(1));
                const size_t budget=kind==0?n+1:kind==1?n*2:n*8;
                check(b.configure_decode_budgets(0,budget,128));
                std::string s="old";std::u16string w=u"old";std::vector<uint8_t> a{1,2,3};
                auto get=[&](){return kind==0?ValueCodec::read_string(b,s,n):kind==1?ValueCodec::read_wstring(b,w,n):ValueCodec::read_primitive_sequence(b,a,8,n);};
                expect_alloc_failure(get,1);check(b.idle()&&b.position()==1&&s=="old"&&w==u"old"&&a.size()==3&&a[0]==1);
                check(get()&&b.remaining()==0);check(kind==0?s==narrow:kind==1?w==wide:a==values);
                check(b.borrow_input(golden.data(),golden.size())&&b.seek(1));
                s.clear();w.clear();a.clear();expect_no_alloc(get,true);check(kind==0?s==narrow:kind==1?w==wide:a==values);
            }
            // Validated live self-subrange: no scratch allocation when reserved,
            // only one allocation when growing. No use of stale source pointer.
            std::vector<uint8_t> original(131073);for(size_t i=0;i<original.size();++i)original[i]=static_cast<uint8_t>(i%251);
            const size_t offset=3,len=original.size()-offset;
            auto expected=original;expected.insert(expected.end(),original.begin()+offset,original.end());
            check(b.release_storage()&&b.load(original.data(),original.size())&&b.seek(original.size()));
            expect_alloc_failure([&](){return b.write_bytes(b.bytes().data()+offset,len);},1);
            check(b.bytes()==original&&b.position()==original.size());
            begin();check(b.write_bytes(b.bytes().data()+offset,len));check(end()==1&&b.bytes()==expected);
            check(b.load(original.data(),original.size())&&b.seek(original.size())&&b.reserve_output(expected.size()));
            expect_no_alloc([&](){return b.write_bytes(b.bytes().data()+offset,len);},true);check(b.bytes()==expected);
            check(b.load(original.data(),original.size())&&b.seek(original.size()));
            {CdrBuffer::WriteTransaction tx(b);check(tx.valid());expect_no_alloc([&](){return b.write_bytes(b.bytes().data()+offset,len);},true);}
            check(b.bytes()==original&&b.position()==original.size());
            check(!b.write_bytes(b.bytes().data()+offset,len+1)&&b.bytes()==original);
            // Wide strings: malformed data with a fresh destination must fail
            // before any allocation, not throw bad_alloc. Test both policies.
            for(int malformed=0;malformed<3;++malformed){
                if(malformed==2&&policy==StringValidation::Basic)continue;
                std::vector<uint8_t> raw;word(raw,static_cast<uint32_t>(n*2),4,e);
                for(size_t i=0;i<n;++i)word(raw,(malformed==0&&i==0)?0xfeff:(malformed==1&&i==n-1)?0:(malformed==2&&i==n-1)?0xd800:0xac00,2,e);
                check(b.borrow_input(raw.data(),raw.size())&&b.configure_decode_budgets(0,n*2,128));
                std::u16string out=u"old";const auto* ptr=out.data();const auto cap=out.capacity();
                expect_no_alloc([&](){return ValueCodec::read_wstring(b,out,n);},false);
                check(b.idle()&&b.position()==0&&out==u"old"&&out.data()==ptr&&out.capacity()==cap);
                // Budget was restored: a direct consume via the public
                // bulk-sequence decoder is tested by the allocation retry
                // above; for malformed data preserve cursor and destination.
                check(b.reset_output());
            }
        }
        // Counted growth, including XCDR1 width-8 alignment relative to a
        // nested origin. Golden bytes computed independently; test exact
        // limit, one-byte-short limit, failure injection and outer rollback.
        for(auto policy:{StringValidation::Basic,StringValidation::Strict})
        for(size_t prefix=0;prefix<8;++prefix)for(int kind=0;kind<5;++kind){
            const std::string text(63,'A');const std::u16string wide_text(33,u'\ud55c');
            const size_t width=kind==3?8:kind==2?2:1;
            const size_t count=kind==4?0:17;
            const size_t origin=prefix/2;
            std::vector<uint8_t> golden(prefix,0x5a);
            while((golden.size()-origin)%4)golden.push_back(0);
            word(golden,kind==0?64:kind==1?66:static_cast<uint32_t>(count),4,e);
            const uint16_t one=1;const bool host_le=*reinterpret_cast<const uint8_t*>(&one)==1;
            if(kind==0){golden.insert(golden.end(),text.begin(),text.end());golden.push_back(0);}
            else if(kind==1){for(auto c:wide_text)word(golden,c,2,e);}
            else if(count){
                const size_t align=std::min(width,v==CdrVersion::XCDR1?size_t(8):size_t(4));
                while((golden.size()-origin)%align)golden.push_back(0);
                for(size_t i=0;i<count;++i)for(size_t j=0;j<width;++j)golden.push_back(values[i*width+(host_le==(e==Endianness::LITTLE)?j:width-1-j)]);
            }
            auto prepare=[&](CdrBuffer& x){
                check(x.set_string_validation(policy));
                std::vector<uint8_t> pre(prefix,0x5a);
                check(x.write_bytes(pre.data(),origin)&&x.try_reset_origin()&&x.write_bytes(pre.data(),prefix-origin));
            };
            auto put=[&](CdrBuffer& x){return kind==0?ValueCodec::write_string(x,text,text.size()):kind==1?ValueCodec::write_wstring(x,wide_text,wide_text.size()):ValueCodec::write_primitive_sequence(x,values.data(),count,width,count);};
            CdrBuffer x(v,e,golden.size());prepare(x);
            begin();check(put(x));const auto alloc=end();check(alloc<=1&&x.bytes()==golden);
            if(alloc){CdrBuffer fail(v,e,golden.size());prepare(fail);const auto old=fail.bytes();expect_alloc_failure([&](){return put(fail);},1);check(fail.idle()&&fail.position()==prefix&&fail.bytes()==old);check(put(fail)&&fail.bytes()==golden);}
            CdrBuffer short_buffer(v,e,golden.size()-1);prepare(short_buffer);const auto old=short_buffer.bytes();
            check(!put(short_buffer)&&short_buffer.idle()&&short_buffer.bytes()==old&&short_buffer.position()==prefix);
            CdrBuffer outer(v,e,golden.size());prepare(outer);const auto before=outer.bytes();
            {CdrBuffer::WriteTransaction tx(outer);check(tx.valid()&&put(outer)&&outer.bytes()==golden);}
            check(outer.idle()&&outer.position()==prefix&&outer.bytes()==before);
            check(put(outer)&&outer.bytes()==golden);
        }
        // load growth must preserve the active sample and state even on STLs
        // whose vector::assign destroys the old allocation before allocating.
        for(bool borrowed:{false,true}){
            const std::vector<uint8_t> initial{1,2,3,4,5,6,7,8};
            check(b.release_storage());
            check(borrowed?b.borrow_input(initial.data(),initial.size()):b.load(initial.data(),initial.size()));
            check(b.set_string_validation(StringValidation::Strict)&&b.configure_decode_budgets(3,8,128));
            check(b.seek(3)&&b.try_reset_origin()&&b.set_payload_end(6)&&b.consume_elements(2));
            const auto* ptr=b.input_data();const auto cap=b.bytes().capacity();
            expect_alloc_failure([&](){return b.load(values.data(),values.size());},1);
            check(b.idle()&&b.is_borrowed()==borrowed&&b.input_data()==ptr&&b.input_size()==8&&b.bytes().capacity()==cap);
            check(std::equal(initial.begin(),initial.end(),b.input_data())&&b.position()==3&&b.remaining()==3);
            check(b.string_validation()==StringValidation::Strict&&!b.consume_elements(2)&&b.consume_elements(1));
            check(b.load(values.data(),values.size())&&!b.is_borrowed()&&b.bytes()==values&&b.position()==0&&b.remaining()==values.size());
            expect_no_alloc([&](){return b.load(initial.data(),initial.size());},true);
            check(b.bytes()==initial&&b.position()==0&&b.consume_elements(3));
        }
        // Overflow read-limit stack allocation: outer read transaction must
        // restore all logical state after an exception in the fifth push.
        check(b.release_storage()&&b.load(values.data(),values.size()));
        expect_alloc_failure([&](){CdrBuffer::ReadTransaction tx(b);for(int i=0;i<5;++i)check(b.push_read_limit(values.size()));return tx.commit(true);},1);
        check(b.idle()&&b.position()==0&&b.remaining()==values.size());
    }
    std::cout<<"PASS injected allocation failures="<<injected<<" zero-allocation checks="<<zero_alloc<<" hash-overflow cases="<<hash_cases<<" hash allocation failures="<<hash_failures<<'\n';
}
