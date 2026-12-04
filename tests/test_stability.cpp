#include "dds/cdr/CdrBuffer.h"
#include "dds/cdr/Encapsulation.h"
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/CollectionCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/ValueCodec.h"
#include <cstdlib>
using namespace dds::cdr;
static void check(bool x){if(!x)std::abort();}
static bool recurse(CdrBuffer& b,void*){bool present=false;return AggregateCodec::read_optional(b,present,recurse,nullptr);}
static bool alias_recurse(CdrBuffer& b,void*){return ValueCodec::read_alias(b,alias_recurse,nullptr);}
int main(){
 CdrBuffer b(CdrVersion::XCDR2,Endianness::LITTLE);
 uint32_t x=0x11223344;
 check(b.write_scalar(&x,4));const auto old=b.bytes();
 {CdrBuffer::WriteTransaction t(b);check(t.valid());check(!b.patch_u32(0,0xdeadbeef));check(!b.load(nullptr,0));check(!b.seek(0));check(b.write_scalar(&x,4));}
 check(b.bytes()==old&&b.position()==4);
 check(!b.write_array(b.bytes().data(),4,1));
 check(b.load(old.data(),old.size()));
 {CdrBuffer::ScopedReadLimit l(b,4);check(l.valid());{CdrBuffer::ReadTransaction t(b);b.pop_read_limit();check(b.push_read_limit(2));}check(b.remaining()==4);}
 {CdrBuffer::ScopedOrigin o(b);check(!b.load(nullptr,0));}
 const uint8_t p[]={0,7,0,3,0xaa,0,0,0};check(b.load(p,sizeof p));Encapsulation h;check(read_encapsulation(b,WireContext::RTPS,h)&&b.remaining()==1);check(!b.read_scalar(&x,4));check(b.load(old.data(),old.size()));
 const uint8_t huge[]={255,255,255,255};check(b.load(huge,4));size_t n=0;
 auto empty=[](CdrBuffer&,size_t,void*){return true;};
 check(!CollectionCodec::read(b,CollectionKind::SEQUENCE,true,0,SIZE_MAX,empty,nullptr,n)&&b.position()==0);
 std::vector<uint8_t> nested(1024,1);check(b.load(nested.data(),nested.size()));check(!recurse(b,nullptr)&&b.position()==0);
 CdrBuffer v1(CdrVersion::XCDR1,Endianness::LITTLE);size_t marker=0;check(!Xcdr2Codec::begin_delimited(v1,marker));
 check(b.configure_decode_limits(2,8));
 const uint8_t three[]={3,0,0,0};check(b.load(three,4));
 check(!CollectionCodec::read(b,CollectionKind::SEQUENCE,true,0,SIZE_MAX,empty,nullptr,n));
 check(b.position()==0);
 check(b.load(nested.data(),nested.size()));check(!recurse(b,nullptr)&&b.position()==0);
 CdrBuffer w(CdrVersion::XCDR2,Endianness::LITTLE);
 check(w.write_scalar(&x,4));
 try {
   CdrBuffer::WriteTransaction outer(w);check(outer.valid());check(w.write_scalar(&x,4));
   {CdrBuffer::WriteTransaction inner(w);check(inner.valid());check(!w.patch_u32(4,0));check(w.write_scalar(&x,4));check(inner.commit(true));}
   throw 1;
 } catch(int) {}
 check(w.bytes()==old&&w.position()==4);
 check(b.load(old.data(),old.size()));
 try {CdrBuffer::ReadTransaction outer(b);check(b.consume_elements(2));{CdrBuffer::ReadTransaction inner(b);check(b.read_scalar(&x,4));check(inner.commit(true));}throw 1;}catch(int){}
 check(b.position()==0&&b.consume_elements(2));
 check(b.load(old.data(),old.size()));
 check(!alias_recurse(b,nullptr)&&b.position()==0);
 check(!w.write_bytes(w.bytes().data(),w.bytes().size()+1));
 check(!w.write_scalar(w.bytes().data(),4));
 check(w.bytes()==old);
 CdrBuffer seq(CdrVersion::XCDR2,Endianness::LITTLE);
 uint32_t values[]={1,2,3};
 check(ValueCodec::write_primitive_sequence(seq,values,3,4,3));
 auto encoded=seq.bytes();
 check(seq.load(encoded.data(),encoded.size()));
 check(seq.configure_decode_limits(2,8));
 std::vector<uint8_t> decoded;
 check(!ValueCodec::read_primitive_sequence(seq,decoded,4,3)&&seq.position()==0&&decoded.empty());
 CdrBuffer packet(CdrVersion::XCDR2,Endianness::LITTLE);
 check(packet.load(p,sizeof p));
 {CdrBuffer::ReadTransaction tx(packet);check(!read_encapsulation(packet,WireContext::RTPS,h));check(packet.position()==0);}
 check(read_encapsulation(packet,WireContext::RTPS,h)&&packet.remaining()==1);
 CdrBuffer writer(CdrVersion::XCDR2,Endianness::LITTLE);
 check(write_encapsulation(writer,Encoding::PLAIN,WireContext::RTPS));
 uint8_t byte=7;check(writer.write_bytes(&byte,1));
 const auto before=writer.bytes();
 {CdrBuffer::WriteTransaction tx(writer);check(tx.valid());check(!finish_rtps_encapsulation(writer));check(writer.bytes()==before);check(tx.commit(true));}
 check(finish_rtps_encapsulation(writer)&&writer.bytes().size()==8);
 check(!writer.load(writer.bytes().data(),writer.bytes().size()+1));
 check(writer.position()==8&&writer.bytes().size()==8);
 check(writer.load(writer.bytes().data()+4,1));
 check(writer.position()==0&&writer.bytes().size()==1&&writer.bytes()[0]==7);
 // Independent little-endian PL_CDR2 fixture: two LC=0 members.
 CdrBuffer mutable_buf(CdrVersion::XCDR2,Endianness::LITTLE);
 const uint8_t fixture[]={13,0,0,0,1,0,0,0,42,0,0,0,2,0,0,0,43};
 auto unknown=[](CdrBuffer&,uint32_t,void*){return MemberResult::UNKNOWN;};
 check(mutable_buf.load(fixture,sizeof fixture));
 check(mutable_buf.configure_decode_limits(1,8));
 check(!AggregateCodec::read_mutable(mutable_buf,unknown,nullptr));
 check(mutable_buf.position()==0&&mutable_buf.consume_elements(1));
 check(mutable_buf.configure_decode_limits(2,8));
 check(AggregateCodec::read_mutable(mutable_buf,unknown,nullptr));
 check(mutable_buf.remaining()==0&&!mutable_buf.consume_elements(1));
}
