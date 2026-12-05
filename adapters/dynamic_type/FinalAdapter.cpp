#include "FinalAdapter.h"
#include "dds/cdr/ValueCodec.h"
#include <algorithm>
#include <cstring>
#include <type_traits>

namespace dds::cdr::dss_adapter {
namespace {
using DSS::FieldKind;
using DSS::FieldValue;
using DSS::CDynamicInstance;
size_t width(FieldKind k){
    switch(k){
    case FieldKind::BOOLEAN: case FieldKind::BYTE: case FieldKind::CHAR8:return 1;
    case FieldKind::INT16: case FieldKind::UINT16:return 2;
    case FieldKind::INT32: case FieldKind::UINT32: case FieldKind::FLOAT32:return 4;
    case FieldKind::INT64: case FieldKind::UINT64: case FieldKind::FLOAT64:return 8;
    default:return 0;
    }
}
bool bool_bytes(const std::vector<uint8_t>& v){
    return std::all_of(v.begin(),v.end(),[](uint8_t b){return b<=1;});
}
template<class T> bool write_number(CdrBuffer& b,const FieldValue& v){
    const auto* x=std::get_if<T>(&v);
    return x&&b.write_scalar(x,sizeof(T));
}
template<class T> bool read_number(CdrBuffer& b,CDynamicInstance& dst,const std::string& name){
    T x{};
    if(!b.read_scalar(&x,sizeof(x)))return false;
    if constexpr(std::is_floating_point_v<T>){
        if(!dst.set_double(name,static_cast<double>(x)))return false;
        // Public setters may canonicalize NaN payloads. Do not silently accept
        // bit changes until a native typed slot interface is implemented.
        const FieldValue* slot=nullptr;
        if(!dst.try_get_raw_value(name,slot)||!slot)return false;
        const auto* stored=std::get_if<T>(slot);
        return stored&&std::memcmp(stored,&x,sizeof(x))==0;
    }else if constexpr(std::is_signed_v<T>)return dst.set_int64(name,x);
    else return dst.set_uint64(name,x);
}
bool write_scalar(CdrBuffer& b,FieldKind k,const FieldValue& v){
    switch(k){
    case FieldKind::BOOLEAN:{const auto* p=std::get_if<bool>(&v);return p&&ValueCodec::write_bool(b,*p);}
    case FieldKind::BYTE:case FieldKind::CHAR8:return write_number<uint8_t>(b,v);
    case FieldKind::INT16:return write_number<int16_t>(b,v);
    case FieldKind::UINT16:return write_number<uint16_t>(b,v);
    case FieldKind::INT32:return write_number<int32_t>(b,v);
    case FieldKind::UINT32:return write_number<uint32_t>(b,v);
    case FieldKind::INT64:return write_number<int64_t>(b,v);
    case FieldKind::UINT64:return write_number<uint64_t>(b,v);
    case FieldKind::FLOAT32:return write_number<float>(b,v);
    case FieldKind::FLOAT64:return write_number<double>(b,v);
    default:return false;
    }
}
bool read_scalar(CdrBuffer& b,FieldKind k,CDynamicInstance& dst,const std::string& name){
    switch(k){
    case FieldKind::BOOLEAN:{bool x=false;return ValueCodec::read_bool(b,x)&&dst.set_bool(name,x);}
    case FieldKind::BYTE:case FieldKind::CHAR8:return read_number<uint8_t>(b,dst,name);
    case FieldKind::INT16:return read_number<int16_t>(b,dst,name);
    case FieldKind::UINT16:return read_number<uint16_t>(b,dst,name);
    case FieldKind::INT32:return read_number<int32_t>(b,dst,name);
    case FieldKind::UINT32:return read_number<uint32_t>(b,dst,name);
    case FieldKind::INT64:return read_number<int64_t>(b,dst,name);
    case FieldKind::UINT64:return read_number<uint64_t>(b,dst,name);
    case FieldKind::FLOAT32:return read_number<float>(b,dst,name);
    case FieldKind::FLOAT64:return read_number<double>(b,dst,name);
    default:return false;
    }
}
}

std::unique_ptr<FinalAdapter> FinalAdapter::compile_final(
    const DSS::CTypeRegistry& reg,const std::string& type,size_t limit){
    const auto* schema=reg.get_type(type);
    if(limit<4||!schema||!reg.is_type_frozen(type)||
       schema->category!=DSS::TypeDescriptor::Category::STRUCT||
       !schema->base_type.empty())return {};
    auto p=std::unique_ptr<FinalAdapter>(new FinalAdapter);
    p->registry_=&reg;p->schema_=schema;p->max_sample_=limit;
    size_t fixed_bytes=4;
    for(const auto& raw:schema->members){
        const auto m=reg.resolve_typedef(raw);
        if(raw.is_optional||m.is_optional||raw.name.empty()||
           raw.name.find_first_of(".[]")!=std::string::npos)return {};
        Field f;f.name=raw.name;f.kind=m.kind;
        size_t fixed=0;
        if(m.is_sequence()||m.is_array()){
            f.collection=true;
            if(!make_layout(width(m.kind),m.array_dimensions,m.sequence_max_length,limit,f.layout))return {};
            fixed=f.layout.sequence?4:f.layout.fixed_count*f.layout.width;
        }else if(m.kind==FieldKind::STRING){
            if(m.string_max_length < -1)return {};
            f.string_bound=m.string_max_length>0?
                std::min(limit,static_cast<size_t>(m.string_max_length)):limit;
            fixed=5;
        }else{
            fixed=width(m.kind);
            if(!fixed)return {};
        }
        if(fixed>limit-fixed_bytes)return {};
        fixed_bytes+=fixed;
        p->fields_.push_back(std::move(f));
    }
    return p;
}

bool FinalAdapter::serialize(const CDynamicInstance& instance,CdrVersion version,
                             Endianness endian,std::vector<uint8_t>& output,bool pad)const{
    if(instance.schema!=schema_)return false;
    CdrBuffer b(version,endian,max_sample_);
    if(!write_encapsulation(b,Encoding::PLAIN,WireContext::RTPS))return false;
    for(const auto& f:fields_){
        const FieldValue* value=nullptr;
        if(!instance.try_get_raw_value(f.name,value)||!value)return false;
        if(f.collection){
            const auto* bytes=std::get_if<std::vector<uint8_t>>(value);
            size_t n=0;
            if(!bytes||!collection_count(f.layout,bytes->size(),n)||
               (f.kind==FieldKind::BOOLEAN&&!bool_bytes(*bytes)))return false;
            const bool ok=f.layout.sequence?
                ValueCodec::write_primitive_sequence(b,bytes->data(),n,f.layout.width,f.layout.sequence_bound):
                ValueCodec::write_primitive_array(b,bytes->data(),n,f.layout.width);
            if(!ok)return false;
        }else if(f.kind==FieldKind::STRING){
            const auto* str=std::get_if<std::string>(value);
            if(!str||!ValueCodec::write_string(b,*str,f.string_bound))return false;
        }else if(!write_scalar(b,f.kind,*value))return false;
    }
    return (!pad||finish_rtps_encapsulation(b))&&b.exchange_output(output);
}

bool FinalAdapter::deserialize(const uint8_t* data,size_t size,CDynamicInstance& dst)const{
    if(dst.schema!=schema_||size>max_sample_)return false;
    Encapsulation h;
    if(!inspect_encapsulation(data,size,WireContext::RTPS,h)||h.encoding!=Encoding::PLAIN)return false;
    CdrBuffer b(h.version,h.endian,max_sample_);
    if(!b.configure_decode_budgets(max_sample_,max_sample_,128)||
       !b.borrow_input(data,size)||!read_encapsulation(b,WireContext::RTPS,h))return false;
    auto staged=CDynamicInstance::create(*registry_,schema_->fq_name);
    if(!staged||staged->schema!=schema_)return false;
    for(const auto& f:fields_){
        if(f.collection){
            std::vector<uint8_t> bytes;
            if(f.layout.sequence){
                if(!ValueCodec::read_primitive_sequence(b,bytes,f.layout.width,f.layout.sequence_bound))return false;
            }else{
                const size_t len=f.layout.fixed_count*f.layout.width;
                if(len>b.remaining())return false;
                bytes.resize(len);
                if(!ValueCodec::read_primitive_array(b,bytes.data(),f.layout.fixed_count,f.layout.width))return false;
            }
            if((f.kind==FieldKind::BOOLEAN&&!bool_bytes(bytes))||
               !staged->set_raw_bytes(f.name,bytes))return false;
        }else if(f.kind==FieldKind::STRING){
            std::string s;
            if(!ValueCodec::read_string(b,s,f.string_bound)||!staged->set_from_string(f.name,s))return false;
            const FieldValue* slot=nullptr;
            if(!staged->try_get_raw_value(f.name,slot)||!slot)return false;
            const auto* stored=std::get_if<std::string>(slot);
            if(!stored||*stored!=s)return false;
        }else if(!read_scalar(b,f.kind,*staged,f.name))return false;
    }
    if(b.remaining()!=0)return false;
    dst=std::move(*staged);
    return true;
}
}
