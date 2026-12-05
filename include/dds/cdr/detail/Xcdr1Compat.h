#pragma once
#include "../AggregateCodec.h"
namespace dds::cdr::detail {
inline bool valid_compat(CdrVersion version,Xcdr1CompatOptions options) noexcept {
    if(options.header!=Xcdr1ParameterProfile::STRICT&&
       options.header!=Xcdr1ParameterProfile::OPENDDS_LEGACY_USER_TYPE)return false;
    return version==CdrVersion::XCDR1||
        (options.header==Xcdr1ParameterProfile::STRICT&&!options.allow_padded_length);
}
inline bool valid_tail(Xcdr1MemberTail tail) noexcept {
    return tail==Xcdr1MemberTail::EXACT||tail==Xcdr1MemberTail::APPENDABLE;
}
// Caller owns the transaction and member-local read limit/origin. Do not
// conflate schema evolution with legacy padding; neither is inferred.
inline bool finish_known_member(CdrBuffer& b,size_t start,size_t end,
                                Xcdr1MemberTail tail,Xcdr1CompatOptions options){
    const size_t pos=b.position();
    if(pos<start||pos>end)return false;
    if(pos==end)return true;
    if(b.version()!=CdrVersion::XCDR1)return false;
    if(tail==Xcdr1MemberTail::APPENDABLE)return b.seek(end);
    if(!options.allow_padded_length)return false;
    const size_t padding=(4-(pos-start)%4)%4;
    if(!padding||end-pos!=padding)return false;
    uint8_t bytes[3]={};
    if(!b.read_bytes(bytes,padding))return false;
    for(size_t i=0;i<padding;++i)if(bytes[i]!=0)return false;
    return true;
}
}
