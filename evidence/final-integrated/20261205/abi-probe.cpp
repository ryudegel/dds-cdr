#include "dds/cdr/CdrBuffer.h"
#include "dds/cdr/ValueCodec.h"
#include <iostream>
#include <cstdlib>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
int main(){
 std::cout<<"CdrBuffer "<<sizeof(CdrBuffer)<<' '<<alignof(CdrBuffer)<<'\n';
 std::cout<<"ReadTransaction "<<sizeof(CdrBuffer::ReadTransaction)<<' '<<alignof(CdrBuffer::ReadTransaction)<<'\n';
 std::cout<<"WriteTransaction "<<sizeof(CdrBuffer::WriteTransaction)<<' '<<alignof(CdrBuffer::WriteTransaction)<<'\n';
 for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})for(auto e:{Endianness::LITTLE,Endianness::BIG}){
  CdrBuffer a[3]={CdrBuffer(v,e),CdrBuffer(v,e),CdrBuffer(v,e)};
  for(auto& b:a){check(b.idle()&&b.version()==v&&b.endianness()==e);std::string s(131072,'A'),out;check(ValueCodec::write_string(b,s,s.size())&&b.seek(0)&&ValueCodec::read_string(b,out,s.size())&&out==s&&b.idle());}
  for(auto& b:a){check(b.reset_output());auto marker=uint32_t{123};check(b.write_scalar(&marker,4));{CdrBuffer::WriteTransaction tx(b);check(b.write_scalar(&marker,4));}check(b.position()==4&&b.bytes().size()==4);check(b.seek(0));{CdrBuffer::ReadTransaction tx(b);uint32_t x=0;check(b.read_scalar(&x,4)&&x==marker);}check(b.position()==0&&b.idle());}
 }
 CdrBuffer b(CdrVersion::XCDR2,Endianness::LITTLE);const uint8_t invalid[]={3,0,0,0,0xc0,0x80,0};check(b.load(invalid,sizeof invalid));std::string s;std::cout<<"legacy-header malformed UTF8 accepted="<<ValueCodec::read_string(b,s,10)<<'\n';
 std::cout<<"PASS ABI smoke\n";
}
