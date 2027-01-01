// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include "dds/cdr/CdrBuffer.h"
#include "dds/cdr/Encapsulation.h"
#include "dds/cdr/AggregateCodec.h"
#include "dds/cdr/CollectionCodec.h"
#include "dds/cdr/Xcdr2Codec.h"
#include "dds/cdr/Xcdr1Codec.h"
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
 {CdrBuffer::ReadTransaction tx(packet);check(read_encapsulation(packet,WireContext::RTPS,h)&&packet.remaining()==1);}
 check(packet.position()==0&&packet.remaining()==sizeof p);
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
 // Claude R6: exercise the public aggregate callback boundary.
 CdrBuffer cb(CdrVersion::XCDR2,Endianness::LITTLE);
 uint32_t initial=0x11111111;
 check(cb.write_scalar(&initial,4));check(cb.write_scalar(&initial,4));
 const auto saved=cb.bytes();
 auto patch_fail=[](CdrBuffer& buf,void*){check(!buf.patch_u32(0,0xdeadbeef));uint32_t z=1;check(buf.write_scalar(&z,4));return false;};
 check(!AggregateCodec::write(cb,Extensibility::FINAL,patch_fail,nullptr)&&cb.bytes()==saved);
 auto load_fail=[](CdrBuffer& buf,void*){uint8_t z=0;check(!buf.load(&z,1));return false;};
 check(!AggregateCodec::write(cb,Extensibility::FINAL,load_fail,nullptr)&&cb.bytes()==saved);
 auto seek_ok=[](CdrBuffer& buf,void*){uint32_t z=2;check(buf.write_scalar(&z,4));check(!buf.seek(0));return true;};
 check(AggregateCodec::write(cb,Extensibility::FINAL,seek_ok,nullptr)&&cb.position()==12);
 uint8_t zeros[16]={};check(cb.load(zeros,16));
 auto leak=[](CdrBuffer& buf,void*){check(buf.push_read_limit(8));return false;};
 check(!AggregateCodec::read(cb,Extensibility::FINAL,leak,nullptr)&&cb.remaining()==16);
 check(cb.push_read_limit(4));
 auto pop=[](CdrBuffer& buf,void*){buf.pop_read_limit();buf.pop_read_limit();return true;};
 check(AggregateCodec::read(cb,Extensibility::APPENDABLE,pop,nullptr)&&cb.position()==4&&cb.remaining()==0);
 cb.pop_read_limit();check(cb.remaining()==12);
 // Claude R4: original count and XCDR1 path.
 const uint8_t large_count[]={255,255,255,15};
 check(v1.load(large_count,4));
 check(!CollectionCodec::read(v1,CollectionKind::SEQUENCE,false,0,SIZE_MAX,empty,nullptr,n)&&v1.position()==0);
 // Claude R8: original XCDR1 RTPS fixture.
 const uint8_t rtps1[]={0,1,0,3,0xaa,0,0,0};
 check(v1.load(rtps1,8));check(read_encapsulation(v1,WireContext::RTPS,h)&&v1.remaining()==1);
 check(!v1.read_scalar(&x,4)&&v1.position()==4);
 // Staged adapter output must survive partial decode and exceptions.
 CdrBuffer atomic(CdrVersion::XCDR2,Endianness::LITTLE);
 check(atomic.load(old.data(),old.size()));
 std::vector<uint32_t> output{99};
 {CdrBuffer::ReadTransaction outer(atomic);
  bool called=false;
  check(!atomic.decode_atomic(output,[&](CdrBuffer&,std::vector<uint32_t>& dst){called=true;dst.push_back(1);return true;}));
  check(!called&&atomic.position()==0&&output==std::vector<uint32_t>{99});
 }
 auto partial=[](CdrBuffer& buf,std::vector<uint32_t>& dst){uint32_t value=0;check(buf.read_scalar(&value,4));dst.push_back(value);return false;};
 check(!atomic.decode_atomic(output,partial)&&atomic.position()==0&&output==std::vector<uint32_t>{99});
 try {atomic.decode_atomic(output,[](CdrBuffer& buf,std::vector<uint32_t>& dst)->bool{uint32_t value=0;check(buf.read_scalar(&value,4));dst.push_back(value);throw 1;});check(false);}catch(int){}
 check(atomic.position()==0&&output==std::vector<uint32_t>{99});
 check(atomic.decode_atomic(output,[](CdrBuffer& buf,std::vector<uint32_t>& dst){uint32_t value=0;if(!buf.read_scalar(&value,4))return false;dst.push_back(value);return true;}));
 check(atomic.position()==4&&output==std::vector<uint32_t>{0x11223344});
 // Direction-specific union rollback, exceptions and depth.
 for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2}){
   CdrBuffer u(version,Endianness::LITTLE);
   auto put=[](CdrBuffer& buf,void*){uint32_t v=7;return buf.write_scalar(&v,4);};
   auto get=[](CdrBuffer& buf,void*){uint32_t v=0;return buf.read_scalar(&v,4)&&v==7;};
   auto fail=[](CdrBuffer&,void*){return false;};
   auto boom=[](CdrBuffer&,void*)->bool{throw 1;};
   check(!AggregateCodec::write_union_body(u,put,fail,nullptr)&&u.bytes().empty());
   try{AggregateCodec::write_union_body(u,put,boom,nullptr);check(false);}catch(int){}
   check(u.bytes().empty()&&u.position()==0);
   auto choose_write=[](CdrBuffer& buf,void*,BodyCodec& branch){uint32_t v=7;branch=[](CdrBuffer&,void*){return false;};return buf.write_scalar(&v,4);};
   check(!AggregateCodec::write_selected_union(u,choose_write,nullptr)&&u.bytes().empty());
   check(AggregateCodec::write_union_body(u,put,put,nullptr));
   const auto wire=u.bytes();check(u.load(wire.data(),wire.size()));
   check(!AggregateCodec::read_union_body(u,get,fail,nullptr)&&u.position()==0);
   try{AggregateCodec::read_union_body(u,get,boom,nullptr);check(false);}catch(int){}
   check(u.position()==0);
   auto choose_read=[](CdrBuffer& buf,void*,BodyCodec& branch){uint32_t v=0;branch=[](CdrBuffer&,void*){return false;};return buf.read_scalar(&v,4);};
   check(!AggregateCodec::read_selected_union(u,choose_read,nullptr)&&u.position()==0);
   check(u.configure_decode_limits(100,1));
   {CdrBuffer::ReadTransaction outer(u);check(!AggregateCodec::read_union_body(u,get,get,nullptr)&&u.position()==0);}
   check(AggregateCodec::read_union_body(u,get,get,nullptr)&&u.remaining()==0);
 }
 // Scalar alias rejection and read/write direction isolation.
 for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
   CdrBuffer q(version,endian);
   uint32_t value=0x12345678;
   check(q.write_scalar(&value,4));
   const auto snapshot=q.bytes();
   check(!q.write_scalar(q.bytes().data()+1,4)&&q.bytes()==snapshot);
   {CdrBuffer::WriteTransaction tx(q);check(tx.valid());
    uint32_t dst=0;
    check(!q.read_scalar(&dst,4));
    check(!q.read_array(&dst,0,4));
    check(!q.read_bytes(nullptr,0));
    {CdrBuffer::ReadTransaction read(q);check(!q.depth_valid());check(!read.commit(true));}
    check(tx.commit(true));
   }
   check(q.load(snapshot.data(),snapshot.size()));
   check(!q.read_scalar(const_cast<uint8_t*>(q.bytes().data()),4));
   check(!q.read_array(const_cast<uint8_t*>(q.bytes().data()),1,4));
   check(q.position()==0&&q.bytes()==snapshot);
   uint32_t dst=0;check(q.read_scalar(&dst,4)&&dst==value);
 }
 // Commit must not publish while nested guards are alive.
 CdrBuffer guards(CdrVersion::XCDR2,Endianness::LITTLE);
 {CdrBuffer::WriteTransaction outer(guards);check(outer.valid());
  {CdrBuffer::ScopedOrigin origin(guards);check(!outer.commit(true));}
  {CdrBuffer::WriteTransaction inner(guards);check(inner.valid());check(!outer.commit(true));check(inner.commit(true));}
  check(outer.commit(true));check(!outer.commit(true));
 }
 check(guards.write_scalar(&x,4));const auto guard_wire=guards.bytes();
 check(guards.load(guard_wire.data(),guard_wire.size()));
 {CdrBuffer::ReadTransaction outer(guards);
  {CdrBuffer::ScopedOrigin origin(guards);check(!outer.commit(true));}
  {CdrBuffer::ReadTransaction inner(guards);check(!outer.commit(true));check(inner.commit(true));}
  check(outer.commit(true));check(!outer.commit(true));
 }
 // Inline read-limit stack, overflow, rollback and reuse.
 for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2}){
   CdrBuffer stack(version,Endianness::LITTLE);
   uint8_t bytes[256]={};
   check(stack.load(bytes,sizeof(bytes)));
   check(stack.configure_decode_limits(100,128));
   for(unsigned pass=0;pass<2;++pass){
     for(size_t i=0;i<128;++i)check(stack.push_read_limit(256-i));
     check(stack.remaining()==129);
     check(!stack.push_read_limit(128));
     for(size_t i=128;i>0;--i){check(stack.remaining()==257-i);stack.pop_read_limit();}
     check(stack.remaining()==256&&stack.idle());
     {CdrBuffer::ReadTransaction tx(stack);
      for(size_t i=0;i<12;++i)check(stack.push_read_limit(256-i));
      check(!tx.commit(true));
     }
     check(stack.remaining()==256&&stack.idle());
     check(stack.load(bytes,sizeof(bytes)));
   }
 }
 // Depth rejection must not modify outputs; valid decoding still works.
 for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
   CdrBuffer q(version,endian);
   check(q.configure_decode_limits(100,1));
   auto reject=[&](auto decode){
     check(q.seek(0));
     {CdrBuffer::ReadTransaction outer(q);
      check(!decode()&&q.position()==0);
     }
     check(q.position()==0);
   };
   const uint8_t one=1;check(q.load(&one,1));
   bool flag=false;reject([&]{return ValueCodec::read_bool(q,flag);});check(!flag);
   check(ValueCodec::read_bool(q,flag)&&flag);
   check(q.load(nullptr,0)&&ValueCodec::write_string(q,"new",8));
   check(q.load(q.bytes().data(),q.bytes().size()));
   std::string str="old";reject([&]{return ValueCodec::read_string(q,str,8);});check(str=="old");
   check(ValueCodec::read_string(q,str,8)&&str=="new");
   check(q.load(nullptr,0)&&ValueCodec::write_wstring(q,u"new",8));
   check(q.load(q.bytes().data(),q.bytes().size()));
   std::u16string wide=u"old";reject([&]{return ValueCodec::read_wstring(q,wide,8);});check(wide==u"old");
   check(ValueCodec::read_wstring(q,wide,8)&&wide==u"new");
   check(q.load(nullptr,0)&&ValueCodec::write_primitive_sequence(q,&one,1,1,8));
   check(q.load(q.bytes().data(),q.bytes().size()));
   std::vector<uint8_t> data{99};reject([&]{return ValueCodec::read_primitive_sequence(q,data,1,8);});check(data==std::vector<uint8_t>{99});
   check(ValueCodec::read_primitive_sequence(q,data,1,8)&&data==std::vector<uint8_t>{1});
   check(q.load(&one,1));uint64_t mask=99;
   reject([&]{return ValueCodec::read_bitmask(q,mask,8);});check(mask==99);
   check(ValueCodec::read_bitmask(q,mask,8)&&mask==1);
   check(q.load(nullptr,0));
   // Header writers themselves need a depth of one; raw payload is appended afterward.
   if(version==CdrVersion::XCDR1){
     check(Xcdr1Codec::write_parameter_header(q,1,false,1)&&q.write_bytes(&one,1));
     check(q.load(q.bytes().data(),q.bytes().size()));
     ParameterHeader parameter;parameter.id=77;reject([&]{return Xcdr1Codec::read_parameter_header(q,parameter);});check(parameter.id==77);
     check(Xcdr1Codec::read_parameter_header(q,parameter)&&parameter.id==1);
   }else{
     size_t m=0;check(Xcdr2Codec::begin_delimited(q,m)&&q.write_bytes(&one,1)&&Xcdr2Codec::end_delimited(q,m));
     check(q.load(q.bytes().data(),q.bytes().size()));
     size_t end=99;reject([&]{return Xcdr2Codec::read_delimited(q,end);});check(end==99);
     check(Xcdr2Codec::read_delimited(q,end)&&end==5);
     check(q.load(nullptr,0)&&Xcdr2Codec::write_member_header(q,1,false,0,1)&&q.write_bytes(&one,1));
     check(q.load(q.bytes().data(),q.bytes().size()));
     MemberHeader mh;mh.id=77;reject([&]{return Xcdr2Codec::read_member_header(q,mh);});check(mh.id==77);
     check(Xcdr2Codec::read_member_header(q,mh)&&mh.id==1);
   }
   // Writing a sequence from internal bytes must reject before writing its prefix.
   check(q.load(nullptr,0)&&q.write_bytes(&one,1));
   const auto sequence_before=q.bytes();
   check(!ValueCodec::write_primitive_sequence(q,q.bytes().data(),1,1,8)&&q.bytes()==sequence_before&&q.position()==1);
   check(q.configure_decode_limits(1,8));
   {CdrBuffer::WriteTransaction tx(q);check(tx.valid());check(!q.consume_elements(1));check(tx.commit(true));}
   check(q.consume_elements(1)&&!q.consume_elements(1));
   // A successful callback that leaks a read limit must not publish the count.
   check(q.load(&one,1));
   size_t count=99;
   auto leak_count=[](CdrBuffer& buf,size_t,void*){return buf.push_read_limit(buf.position()+buf.remaining());};
   check(!CollectionCodec::read(q,CollectionKind::ARRAY,true,1,1,leak_count,nullptr,count)&&count==99&&q.position()==0&&q.idle());
   if(version==CdrVersion::XCDR2){
     bool present=false;
     auto leak_present=[](CdrBuffer& buf,void*){return buf.push_read_limit(buf.position()+buf.remaining());};
     check(!AggregateCodec::read_optional(q,present,leak_present,nullptr)&&!present&&q.position()==0&&q.idle());
   }
 }
 // REV-04: raw origin reset inside a callback cannot leak into the
 // surrounding aggregate. ScopedOrigin and sample-start framing still work.
 for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
 for(auto endian:{Endianness::LITTLE,Endianness::BIG}){
  CdrBuffer origin_buffer(version,endian);
  const uint8_t first=1;
  const uint32_t value=0x11223344u;
  auto write=[](CdrBuffer& buf,void*){const uint8_t x=2;if(!buf.write_scalar(&x,1))return false;buf.reset_origin();return true;};
  auto read=[](CdrBuffer& buf,void*){uint8_t x=0;if(!buf.read_scalar(&x,1)||x!=2)return false;buf.reset_origin();return true;};
  check(origin_buffer.write_scalar(&first,1)&&AggregateCodec::write(origin_buffer,Extensibility::FINAL,write,nullptr)&&origin_buffer.write_scalar(&value,4)&&origin_buffer.position()==8);
  const auto wire=origin_buffer.bytes();
  check(origin_buffer.borrow_input(wire.data(),wire.size())&&origin_buffer.seek(1));
  uint32_t actual=0;
  check(AggregateCodec::read(origin_buffer,Extensibility::FINAL,read,nullptr)&&origin_buffer.read_scalar(&actual,4)&&actual==value&&origin_buffer.remaining()==0);
  check(origin_buffer.reset_output());
  {CdrBuffer::WriteTransaction outer(origin_buffer);
   check(write_encapsulation(origin_buffer,Encoding::PLAIN,WireContext::RTPS)&&origin_buffer.write_scalar(&first,1)&&origin_buffer.write_scalar(&value,4)&&origin_buffer.position()==12);
   check(outer.commit(true));}
  check(origin_buffer.reset_output());
  {CdrBuffer::WriteTransaction outer(origin_buffer);
   check(write_encapsulation(origin_buffer,Encoding::PLAIN,WireContext::RTPS));}
  check(origin_buffer.bytes().empty()&&origin_buffer.position()==0&&origin_buffer.write_scalar(&first,1)&&origin_buffer.write_scalar(&value,4)&&origin_buffer.position()==8);
  check(origin_buffer.reset_output());
  {CdrBuffer::ScopedOrigin scoped(origin_buffer);check(!write_encapsulation(origin_buffer,Encoding::PLAIN,WireContext::RTPS));}
  check(origin_buffer.bytes().empty()&&origin_buffer.position()==0);
 }

}
