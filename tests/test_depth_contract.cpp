// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/CollectionCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <cstdlib>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
struct Depth {size_t levels;bool collection;};
static bool put(CdrBuffer&,void*);
static bool get(CdrBuffer&,void*);
static bool put_element(CdrBuffer& b,size_t,void* ctx){return put(b,ctx);}
static bool get_element(CdrBuffer& b,size_t,void* ctx){return get(b,ctx);}
static bool put(CdrBuffer& b,void* opaque){
    const auto& state=*static_cast<Depth*>(opaque);
    if(!state.levels){const uint32_t x=7;return b.write_scalar(&x,4);}
    Depth child{state.levels-1,state.collection};
    if(state.collection)return CollectionCodec::write(b,CollectionKind::SEQUENCE,false,1,1,put_element,&child);
    return AggregateCodec::write(b,Extensibility::APPENDABLE,put,&child);
}
static bool get(CdrBuffer& b,void* opaque){
    const auto& state=*static_cast<Depth*>(opaque);
    if(!state.levels){uint32_t x=0;return b.read_scalar(&x,4)&&x==7;}
    Depth child{state.levels-1,state.collection};
    if(state.collection){
        size_t count=99;
        return CollectionCodec::read(b,CollectionKind::SEQUENCE,false,0,1,get_element,&child,count)&&count==1;
    }
    return AggregateCodec::read(b,Extensibility::APPENDABLE,get,&child);
}
int main(){
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto e:{Endianness::LITTLE,Endianness::BIG})
    for(bool collection:{false,true})
    for(size_t depth:{size_t(1),size_t(2),size_t(4),size_t(8),size_t(16)}){
        Depth state{depth,collection};
        CdrBuffer b(v,e);
        check(b.configure_decode_limits(64,depth));
        check(put(b,&state));
        const auto wire=b.bytes();
        check(b.borrow_input(wire.data(),wire.size()));
        check(get(b,&state)&&b.remaining()==0&&b.idle());
        for(size_t n=0;n<wire.size();++n){
            check(b.borrow_input(wire.data(),n));
            check(!get(b,&state)&&b.position()==0&&b.idle());
        }
        check(b.reset_output());
        Depth too_deep{depth+1,collection};
        check(!put(b,&too_deep)&&b.position()==0&&b.bytes().empty()&&b.idle());
        check(b.configure_decode_limits(64,depth+1)&&put(b,&too_deep));
        const auto deeper=b.bytes();
        check(b.borrow_input(deeper.data(),deeper.size())&&b.configure_decode_limits(64,depth));
        check(!get(b,&too_deep)&&b.position()==0&&b.idle());
        check(b.consume_elements(64)&&!b.consume_elements(1));
        check(b.reset_output());
    }
    // The public standalone header operation still owns its own transaction.
    CdrBuffer b(CdrVersion::XCDR2,Endianness::LITTLE);
    const uint8_t header[]={0,0,0,0};
    check(b.borrow_input(header,sizeof header)&&b.configure_decode_limits(1,1));
    size_t end=99;
    {CdrBuffer::ReadTransaction outer(b);
        check(!Xcdr2Codec::read_delimited(b,end)&&end==99&&b.position()==0);}
    check(Xcdr2Codec::read_delimited(b,end)&&end==4&&b.remaining()==0);
}
