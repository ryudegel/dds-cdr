#include "dds/cdr/CollectionCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include <limits>
namespace dds::cdr {
namespace {
bool valid_kind(CollectionKind k){
    return k==CollectionKind::ARRAY||k==CollectionKind::SEQUENCE||k==CollectionKind::MAP;
}
bool valid_profile(Xcdr2MapProfile p){
    return p==Xcdr2MapProfile::XTYPES_1_3_PRINTED||p==Xcdr2MapProfile::COUNTED;
}
}
bool CollectionCodec::write(CdrBuffer& b,CollectionKind k,bool primitive,size_t n,size_t bound,ElementCodec fn,void* ctx){
    return write(b,k,primitive,n,bound,fn,ctx,Xcdr2MapProfile::XTYPES_1_3_PRINTED);
}
bool CollectionCodec::write(CdrBuffer& b,CollectionKind k,bool primitive,size_t n,size_t bound,ElementCodec fn,void* ctx,Xcdr2MapProfile profile){
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    return tx.commit([&]()->bool{
    if(!fn||!valid_kind(k)||!valid_profile(profile)||n>bound||n>std::numeric_limits<uint32_t>::max())return false;
    const bool delimited=b.version()==CdrVersion::XCDR2&&!primitive;
    size_t marker=0;
    if(delimited&&!Xcdr2Codec::begin_delimited(b,marker))return false;
    if(k!=CollectionKind::ARRAY&&!(delimited&&k==CollectionKind::MAP&&profile==Xcdr2MapProfile::XTYPES_1_3_PRINTED)){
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
bool read_body(CdrBuffer& b,CollectionKind k,bool delimited,size_t array_count,size_t bound,ElementCodec fn,void* ctx,size_t& out,Xcdr2MapProfile profile,size_t min_bytes){
    size_t n=array_count;
    if(delimited&&k==CollectionKind::MAP&&profile==Xcdr2MapProfile::XTYPES_1_3_PRINTED){
        n=0;
        while(b.remaining()){
            const size_t p=b.position();
            if(n>=bound||b.remaining()<min_bytes||!b.consume_elements(1)||!fn(b,n,ctx)||b.position()<=p||b.position()-p<min_bytes)return false;
            ++n;
        }
    }else{
        if(k!=CollectionKind::ARRAY){uint32_t count=0;if(!b.read_scalar(&count,4))return false;n=count;}
        if(n>bound||(min_bytes&&n>b.remaining()/min_bytes)||!b.consume_elements(n))return false;
        for(size_t i=0;i<n;++i){
            const size_t p=b.position();
            if(b.remaining()<min_bytes||!fn(b,i,ctx)||b.position()<p||b.position()-p<min_bytes||(delimited&&k==CollectionKind::MAP&&b.position()==p))return false;
        }
    }
    if(delimited&&b.remaining()!=0)return false;
    out=n;return true;
}
}
bool CollectionCodec::read(CdrBuffer& b,CollectionKind k,bool primitive,size_t array_count,size_t bound,ElementCodec fn,void* ctx,size_t& count){
    return read(b,k,primitive,array_count,bound,fn,ctx,count,Xcdr2MapProfile::XTYPES_1_3_PRINTED);
}
bool CollectionCodec::read(CdrBuffer& b,CollectionKind k,bool primitive,size_t array_count,size_t bound,ElementCodec fn,void* ctx,size_t& count,Xcdr2MapProfile profile){
    return read(b,k,primitive,array_count,bound,fn,ctx,count,profile,0);
}
bool CollectionCodec::read(CdrBuffer& b,CollectionKind k,bool primitive,size_t array_count,size_t bound,ElementCodec fn,void* ctx,size_t& count,Xcdr2MapProfile profile,size_t min_bytes){
    if(b.aliases(&count,sizeof(count)))return false;
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    
    size_t result=0;
    const bool ok=[&]()->bool{
    if(!fn||!valid_kind(k)||!valid_profile(profile))return false;
    const bool delimited=b.version()==CdrVersion::XCDR2&&!primitive;
    if(!delimited)return read_body(b,k,false,array_count,bound,fn,ctx,result,profile,min_bytes);
    size_t end=0;
    if(!Xcdr2Codec::read_delimited_body(b,end))return false;
    CdrBuffer::ScopedReadLimit guard(b,end);
    return guard.valid()&&read_body(b,k,true,array_count,bound,fn,ctx,result,profile,min_bytes);
    }();
    if(!tx.commit(ok))return false;
    count=result;return true;
}
}
