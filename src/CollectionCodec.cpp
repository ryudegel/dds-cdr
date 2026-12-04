#include "dds/cdr/CollectionCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <limits>
namespace dds::cdr {
bool CollectionCodec::write(CdrBuffer& b,CollectionKind k,bool primitive,size_t n,size_t bound,ElementCodec fn,void* ctx){
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    return tx.commit([&]()->bool{
    if(!fn||n>bound||n>std::numeric_limits<uint32_t>::max())return false;
    const bool delimited=b.version()==CdrVersion::XCDR2&&!primitive;
    size_t marker=0;
    if(delimited&&!Xcdr2Codec::begin_delimited(b,marker))return false;
    if(k!=CollectionKind::ARRAY&&!(delimited&&k==CollectionKind::MAP)){
        const uint32_t count=static_cast<uint32_t>(n);
        if(!b.write_scalar(&count,4))return false;
    }
    for(size_t i=0;i<n;++i){
        const size_t p=b.position();
        if(!fn(b,i,ctx)||(delimited&&k==CollectionKind::MAP&&b.position()==p))return false;
    }
    return !delimited||Xcdr2Codec::end_delimited(b,marker);
    }());
}
namespace {
bool read_body(CdrBuffer& b,CollectionKind k,bool delimited,size_t array_count,size_t bound,ElementCodec fn,void* ctx,size_t& out){
    size_t n=array_count;
    if(delimited&&k==CollectionKind::MAP){
        n=0;
        while(b.remaining()){
            const size_t p=b.position();
            if(n>=bound||!b.consume_elements(1)||!fn(b,n,ctx)||b.position()<=p)return false;
            ++n;
        }
    }else{
        if(k!=CollectionKind::ARRAY){uint32_t count=0;if(!b.read_scalar(&count,4))return false;n=count;}
        if(n>bound||!b.consume_elements(n))return false;
        for(size_t i=0;i<n;++i)if(!fn(b,i,ctx))return false;
    }
    if(delimited&&b.remaining()!=0)return false;
    out=n;return true;
}
}
bool CollectionCodec::read(CdrBuffer& b,CollectionKind k,bool primitive,size_t array_count,size_t bound,ElementCodec fn,void* ctx,size_t& count){
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    
    size_t result=0;
    const bool ok=[&]()->bool{
    if(!fn)return false;
    const bool delimited=b.version()==CdrVersion::XCDR2&&!primitive;
    if(!delimited)return read_body(b,k,false,array_count,bound,fn,ctx,result);
    size_t end=0;
    if(!Xcdr2Codec::read_delimited(b,end))return false;
    CdrBuffer::ScopedReadLimit guard(b,end);
    return guard.valid()&&read_body(b,k,true,array_count,bound,fn,ctx,result);
    }();
    if(!tx.commit(ok))return false;
    count=result;return true;
}
}
