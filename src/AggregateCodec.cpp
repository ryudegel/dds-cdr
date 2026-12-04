#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/ValueCodec.h"
namespace dds::cdr {
bool AggregateCodec::write(CdrBuffer& b,Extensibility e,BodyCodec fn,void* ctx){
    if(!fn)return false;
    if(b.version()!=CdrVersion::XCDR2||e==Extensibility::FINAL)return fn(b,ctx);
    size_t marker=0;
    return Xcdr2Codec::begin_delimited(b,marker)&&fn(b,ctx)&&Xcdr2Codec::end_delimited(b,marker);
}
bool AggregateCodec::read(CdrBuffer& b,Extensibility e,BodyCodec fn,void* ctx){
    if(!fn)return false;
    if(b.version()!=CdrVersion::XCDR2||e==Extensibility::FINAL)return fn(b,ctx);
    size_t end=0;
    if(!Xcdr2Codec::read_delimited(b,end))return false;
    CdrBuffer::ScopedReadLimit guard(b,end);
    if(!guard.valid()||!fn(b,ctx))return false;
    return e==Extensibility::APPENDABLE?b.seek(end):b.position()==end;
}
bool AggregateCodec::union_body(CdrBuffer& b,BodyCodec discriminator,BodyCodec branch,void* ctx){
    return discriminator&&branch&&discriminator(b,ctx)&&branch(b,ctx);
}
bool AggregateCodec::write_optional(CdrBuffer& b,bool present,BodyCodec fn,void* ctx){
    return b.version()==CdrVersion::XCDR2&&(!present||fn)&&ValueCodec::write_bool(b,present)&&(!present||fn(b,ctx));
}
bool AggregateCodec::read_optional(CdrBuffer& b,bool& present,BodyCodec fn,void* ctx){
    bool p=false;
    if(b.version()!=CdrVersion::XCDR2||!ValueCodec::read_bool(b,p)||(p&&(!fn||!fn(b,ctx))))return false;
    present=p;return true;
}
}
