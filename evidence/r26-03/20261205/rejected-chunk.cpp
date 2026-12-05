#include "dds/cdr/ValueCodec.h"
#include "dds/cdr/detail/UnicodeValidation.h"
#include <limits>
#include <cstring>
#include <algorithm>
namespace dds::cdr {
namespace {
bool valid_width(size_t w){return w==1||w==2||w==4||w==8||w==16;}
bool valid_count(size_t n,size_t w){return valid_width(w)&&n<=std::numeric_limits<size_t>::max()/w;}
}
bool ValueCodec::write_bool(CdrBuffer& b,bool v){const uint8_t x=v?1:0;return b.write_scalar(&x,1);}
bool ValueCodec::read_bool(CdrBuffer& b,bool& v){
    if(b.aliases(&v,sizeof(v)))return false;
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    uint8_t x=0;
    if(!b.read_scalar(&x,1)||x>1||!tx.commit(true))return false;
    v=x!=0;return true;
}
bool ValueCodec::write_string(CdrBuffer& b,const std::string& s,size_t bound){
    return write_string_impl(b,s,bound,b.string_validation()==StringValidation::Strict);
}
bool ValueCodec::write_raw_string(CdrBuffer& b,const std::string& s,size_t bound){
    return b.version()==CdrVersion::XCDR1&&write_string_impl(b,s,bound,false);
}
bool ValueCodec::write_string_impl(CdrBuffer& b,const std::string& s,size_t bound,bool utf8){
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    return tx.commit([&]()->bool{
    if(s.size()>bound||s.size()>=std::numeric_limits<uint32_t>::max()||(utf8?!detail::valid_utf8_string(s.data(),s.size()):std::memchr(s.data(),0,s.size())!=nullptr))return false;
    const uint32_t n=static_cast<uint32_t>(s.size()+1);
    return b.write_scalar(&n,4)&&b.write_bytes(reinterpret_cast<const uint8_t*>(s.c_str()),n);
    }());
}
bool ValueCodec::read_string(CdrBuffer& b,std::string& s,size_t bound){
    return read_string_impl(b,s,bound,b.string_validation()==StringValidation::Strict);
}
bool ValueCodec::read_raw_string(CdrBuffer& b,std::string& s,size_t bound){
    return b.version()==CdrVersion::XCDR1&&read_string_impl(b,s,bound,false);
}
bool ValueCodec::read_string_impl(CdrBuffer& b,std::string& s,size_t bound,bool utf8){
    if(b.aliases(&s,sizeof(s))||s.capacity()==std::numeric_limits<size_t>::max()||b.aliases(s.data(),s.capacity()+1))return false;
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    uint32_t n=0;
    if(!b.read_scalar(&n,4)||!n||n-1>bound||n>b.remaining()||!b.consume_string_bytes(n))return false;
    const char* p=reinterpret_cast<const char*>(b.input_data()+b.position());
    if(p[n-1]!='\0'||(utf8?!detail::valid_utf8_string(p,n-1):std::memchr(p,0,n-1)!=nullptr))return false;
    if(n-1<=s.capacity()){
        // Fully validated, independent input. Seek before publication; no
        // callbacks or scope changes remain, so commit cannot fail.
        // basic_string::assign has a strong exception guarantee; if it
        // throws, the active transaction restores cursor and budget.
        if(!b.seek(b.position()+n))return false;
        s.assign(p,n-1);
        return tx.commit(true);
    }
    std::string tmp(p,n-1);
    if(!b.seek(b.position()+n)||!tx.commit(true))return false;
    s.swap(tmp);return true;
}
bool ValueCodec::write_primitive_array(CdrBuffer& b,const void* v,size_t n,size_t w){
    if(!valid_count(n,w)||(!v&&n))return false;
    return b.write_array(v,n,w);
}
bool ValueCodec::read_primitive_array(CdrBuffer& b,void* v,size_t n,size_t w){
    if(!valid_count(n,w)||(!v&&n)||n*w>b.remaining())return false;
    return b.read_array(v,n,w);
}
bool ValueCodec::write_primitive_sequence(CdrBuffer& b,const void* v,size_t n,size_t w,size_t bound){
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid())return false;
    return tx.commit([&]()->bool{
    if(!valid_count(n,w)||n>bound||n>std::numeric_limits<uint32_t>::max()||(!v&&n)||b.aliases(v,n*w))return false;
    const uint32_t count=static_cast<uint32_t>(n);
    return b.write_scalar(&count,4)&&write_primitive_array(b,v,n,w);
    }());
}
bool ValueCodec::read_primitive_sequence(CdrBuffer& b,std::vector<uint8_t>& v,size_t w,size_t bound){
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    // Publishing by swap must not free or modify the active borrowed sample.
    if(b.aliases(&v,sizeof(v))||b.aliases(v.data(),v.capacity()))return false;
    uint32_t n=0;
    if(!valid_width(w)||!b.read_scalar(&n,4)||n>bound||!valid_count(n,w))return false;
    const size_t len=static_cast<size_t>(n)*w;
    size_t pad=0;
    // A zero-count array has no alignment gap. Otherwise validate the entire
    // aligned wire range before budget charging or allocating a destination.
    if(n&&(!b.padding(w,pad)||pad>b.remaining()||len>b.remaining()-pad))return false;
    if(!b.consume_bulk_sequence(n,len))return false;
    // Commit before publishing to a non-aliasing destination. Reused
    // storage never grows beyond capacity; uint8_t operations cannot throw.
    if(len<=v.capacity()){
        if(!tx.commit(true))return false;
        if(!n){v.clear();return true;}
        b.publish_validated_sequence(v,n,w,pad);
        return true;
    }
    // Growth retains staging, so allocation failure preserves destination
    // and rolls back cursor/budget. Native input needs no zero-filled vector.
    if(w==1||!b.swap_needed()){
        const auto* first=b.input_data()+b.position()+pad;
        std::vector<uint8_t> tmp(first,first+len);
        if(!b.seek(b.position()+pad+len)||!tx.commit(true))return false;
        v.swap(tmp);return true;
    }
    // Swapped growth: reuse the already validated range rather than repeat
    // the array checks, and avoid a zero-filled large staging allocation.
    std::vector<uint8_t> tmp;
    b.copy_validated_swapped_sequence(tmp,n,w,pad);
    if(!tx.commit(true))return false;
    v.swap(tmp);return true;
}
bool ValueCodec::write_wstring(CdrBuffer& b,const std::u16string& s,size_t bound){
    CdrBuffer::WriteTransaction tx(b);
    if(!tx.valid()||s.size()>bound||s.size()>std::numeric_limits<uint32_t>::max()/2u||!detail::valid_utf16_string(s,b.string_validation()==StringValidation::Strict))return false;
    const uint32_t n=static_cast<uint32_t>(s.size()*2u);
    return tx.commit(b.write_scalar(&n,4)&&b.write_array(s.data(),s.size(),2));
}
bool ValueCodec::read_wstring(CdrBuffer& b,std::u16string& s,size_t bound){
    if(b.aliases(&s,sizeof(s))||s.capacity()>=std::numeric_limits<size_t>::max()/sizeof(char16_t)||
       b.aliases(s.data(),(s.capacity()+1)*sizeof(char16_t)))return false;
    CdrBuffer::ReadTransaction tx(b);
    if(!b.depth_valid())return false;
    uint32_t n=0;
    if(!b.read_scalar(&n,4)||n%2||n/2>bound||n>b.remaining()||!b.consume_string_bytes(n))return false;
    const size_t count=n/2;
    if(!count){if(!tx.commit(true))return false;s.clear();return true;}
    size_t pad=0;
    if(!b.padding(2,pad)||pad>b.remaining()||n>b.remaining()-pad)return false;
    // Reject malformed wire data before allocating or publishing, even when
    // the caller's destination has insufficient capacity. The input remains
    // immutable for the entire read; no typed view of wire bytes is formed.
    const auto* first=b.input_data()+b.position()+pad;
    if(!detail::valid_utf16_wire(first,count,b.endianness()==Endianness::LITTLE,b.string_validation()==StringValidation::Strict))return false;
    if(count<=s.capacity()){
        // Resize has strong exception guarantee; the only subsequent
        // operations are a validated copy and transaction commit.
        s.resize(count);
        b.copy_validated_array(s.data(),count,2,pad,b.swap_needed());
        return tx.commit(true);
    }
    // Growth only: stage constructed code units in bounded chunks. Avoid
    // reading byte storage as char16_t objects; no publication before commit.
    std::u16string tmp;
    tmp.reserve(count);
    char16_t chunk[2048];
    const bool swap=b.swap_needed();
    for(size_t done=0;done<count;){
        const size_t m=std::min(size_t(2048),count-done);
        b.copy_validated_array(chunk,m,2,done?0:pad,swap);
        tmp.append(chunk,m);
        done+=m;
    }
    if(!tx.commit(true))return false;
    s.swap(tmp);return true;
}
static_assert(sizeof(ValueCodec::Float128)==16,"Float128 requires contiguous 16-byte representation");
bool ValueCodec::write_float128(CdrBuffer& b,const Float128& bits){
    return write_float128_array(b,&bits,1);
}
bool ValueCodec::read_float128(CdrBuffer& b,Float128& bits){
    return read_float128_array(b,&bits,1);
}
bool ValueCodec::write_float128_array(CdrBuffer& b,const Float128* bits,size_t count){
    // Canonical memory is always big-endian, independent of host CPU.
    return b.write_array_ordered(bits,count,16,b.endianness()==Endianness::LITTLE);
}
bool ValueCodec::read_float128_array(CdrBuffer& b,Float128* bits,size_t count){
    return b.read_array_ordered(bits,count,16,b.endianness()==Endianness::LITTLE);
}
bool ValueCodec::write_enum(CdrBuffer& b,int32_t v,unsigned bits){
    if(!bits||bits>32)return false;
    if(bits<=8){if(v<-128||v>127)return false;const auto x=static_cast<int8_t>(v);return b.write_scalar(&x,1);}
    if(bits<=16){if(v<-32768||v>32767)return false;const auto x=static_cast<int16_t>(v);return b.write_scalar(&x,2);}
    return b.write_scalar(&v,4);
}
bool ValueCodec::read_enum(CdrBuffer& b,int32_t& v,unsigned bits){
    if(!bits||bits>32||b.aliases(&v,sizeof(v)))return false;
    if(bits<=8){int8_t x=0;if(!b.read_scalar(&x,1))return false;v=x;return true;}
    if(bits<=16){int16_t x=0;if(!b.read_scalar(&x,2))return false;v=x;return true;}
    return b.read_scalar(&v,4);
}
bool ValueCodec::write_bitmask(CdrBuffer& b,uint64_t v,unsigned bits){
    if(!bits||bits>64||(bits<64&&(v>>bits)))return false;
    if(bits<=8){const auto x=static_cast<uint8_t>(v);return b.write_scalar(&x,1);}
    if(bits<=16){const auto x=static_cast<uint16_t>(v);return b.write_scalar(&x,2);}
    if(bits<=32){const auto x=static_cast<uint32_t>(v);return b.write_scalar(&x,4);}
    return b.write_scalar(&v,8);
}
bool ValueCodec::read_bitmask(CdrBuffer& b,uint64_t& v,unsigned bits){
    if(!bits||bits>64||b.aliases(&v,sizeof(v)))return false;
    CdrBuffer::ReadTransaction tx(b);if(!b.depth_valid())return false;uint64_t x=0;
    if(bits<=8){uint8_t t=0;if(!b.read_scalar(&t,1))return false;x=t;}
    else if(bits<=16){uint16_t t=0;if(!b.read_scalar(&t,2))return false;x=t;}
    else if(bits<=32){uint32_t t=0;if(!b.read_scalar(&t,4))return false;x=t;}
    else if(!b.read_scalar(&x,8))return false;
    // DDS-XTypes 1.3 Table 33: unused wire bits have unspecified state.
    if(bits<64)x&=(uint64_t{1}<<bits)-1;
    if(!tx.commit(true))return false;
    v=x;return true;
}
bool ValueCodec::write_alias(CdrBuffer& b,AliasBody fn,void* ctx){
    CdrBuffer::WriteTransaction tx(b);return tx.valid()&&fn&&tx.commit(fn(b,ctx));
}
bool ValueCodec::read_alias(CdrBuffer& b,AliasBody fn,void* ctx){
    CdrBuffer::ReadTransaction tx(b);return b.depth_valid()&&fn&&tx.commit(fn(b,ctx));
}
}
