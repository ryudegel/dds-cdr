#include "dds/cdr/CdrBuffer.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <vector>
using namespace dds::cdr;
static void check(bool ok){if(!ok)std::abort();}
int main(){
    const uint16_t one=1;
    const bool host_le=*reinterpret_cast<const uint8_t*>(&one)==1;
    for(auto version:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(auto endian:{Endianness::LITTLE,Endianness::BIG})
    for(size_t width:{size_t(1),size_t(2),size_t(4),size_t(8),size_t(16)}){
        const size_t alignment=std::min(width,version==CdrVersion::XCDR1?size_t(8):size_t(4));
        const bool reverse=host_le!=(endian==Endianness::LITTLE);
        const size_t count=131088/width; // >64 KiB, also exercises a final partial swap chunk
        std::vector<uint8_t> src(count*width+1); // intentionally unaligned caller buffers
        for(size_t i=0;i<src.size();++i)src[i]=static_cast<uint8_t>((i*17+3)%251);
        for(size_t prefix:{size_t(0),size_t(1),alignment}){
            const std::vector<uint8_t> initial(prefix,0xa5);
            const size_t pad=(alignment-prefix%alignment)%alignment;
            std::vector<uint8_t> expected=initial;
            expected.insert(expected.end(),pad,0);
            for(size_t i=0;i<count;++i)
                for(size_t j=0;j<width;++j)
                    expected.push_back(src[1+i*width+(reverse?width-1-j:j)]);
            CdrBuffer b(version,endian,expected.size());
            for(bool reserve:{false,true}){
                check(b.release_storage());
                if(reserve)check(b.reserve_output(expected.size()));
                check(b.write_bytes(initial.data(),initial.size()));
                const auto original=b.bytes();
                {CdrBuffer::WriteTransaction tx(b);
                 check(tx.valid()&&b.write_array(src.data()+1,count,width)&&b.bytes()==expected);}
                check(b.bytes()==original&&b.position()==prefix);
                check(b.write_array(src.data()+1,count,width)&&b.bytes()==expected);
                check(!b.write_array(src.data()+1,1,width)&&b.bytes()==expected);
                check(!b.write_array(b.bytes().data(),1,width)&&b.bytes()==expected);
                check(b.borrow_input(expected.data(),expected.size())&&b.seek(prefix));
                std::vector<uint8_t> decoded(src.size());
                check(b.read_array(decoded.data()+1,count,width)&&std::equal(decoded.begin()+1,decoded.end(),src.begin()+1)&&b.remaining()==0);
                check(b.reset_output());
                check(b.borrow_input(expected.data(),expected.size()-1)&&b.seek(prefix));
                const auto before=decoded;
                check(!b.read_array(decoded.data()+1,count,width)&&decoded==before&&b.position()==prefix);
                check(b.reset_output());
            }
            CdrBuffer too_small(version,endian,expected.size()-1);
            check(too_small.write_bytes(initial.data(),initial.size()));
            check(!too_small.write_array(src.data()+1,count,width)&&too_small.bytes()==initial&&too_small.position()==prefix);
        }
    }
    // Boundaries around both swapped-write strategy thresholds.
    for(auto v:{CdrVersion::XCDR1,CdrVersion::XCDR2})
    for(size_t w:{size_t(2),size_t(4),size_t(8),size_t(16)})
    for(size_t threshold:{size_t(512),size_t(16384)})
    for(size_t n:{threshold/w-1,threshold/w,threshold/w+1}){
        const auto e=host_le?Endianness::BIG:Endianness::LITTLE;
        std::vector<uint8_t> source(n*w+1);
        for(size_t i=0;i<source.size();++i)source[i]=static_cast<uint8_t>(i%251);
        const size_t a=std::min(w,v==CdrVersion::XCDR1?size_t(8):size_t(4));
        std::vector<uint8_t> expected(a,0);expected[0]=0x91;
        for(size_t i=0;i<n;++i)
            for(size_t j=w;j>0;--j)expected.push_back(source[1+i*w+j-1]);
        for(bool reserved:{false,true}){
            CdrBuffer b(v,e,expected.size());
            if(reserved)check(b.reserve_output(expected.size()));
            const uint8_t prefix=0x91;check(b.write_bytes(&prefix,1));
            {CdrBuffer::WriteTransaction tx(b);
                check(tx.valid()&&b.write_array(source.data()+1,n,w)&&b.bytes()==expected);}
            check(b.position()==1&&b.bytes()==std::vector<uint8_t>{0x91});
            check(b.write_array(source.data()+1,n,w)&&b.bytes()==expected);
        }
    }
    // Three unaligned uint32 units exercise both the paired swap and odd tail.
    const std::array<uint8_t,13> odd{{0,1,2,3,4,5,6,7,8,9,10,11,12}};
    CdrBuffer swapped(CdrVersion::XCDR2,host_le?Endianness::BIG:Endianness::LITTLE);
    check(swapped.write_array(odd.data()+1,3,4));
    const std::vector<uint8_t> wire{4,3,2,1,8,7,6,5,12,11,10,9};
    check(swapped.bytes()==wire&&swapped.borrow_input(wire.data(),wire.size()));
    std::array<uint8_t,13> result{};
    check(swapped.read_array(result.data()+1,3,4)&&result==odd);
    // Native-order aligned array self-alias must be rejected even if growth
    // would invalidate the source. Use a limit larger than the original sample.
    CdrBuffer b(CdrVersion::XCDR1,host_le?Endianness::LITTLE:Endianness::BIG);
    const std::array<uint8_t,4> value{1,2,3,4};
    check(b.write_array(value.data(),4,1));
    const auto original=b.bytes();
    check(!b.write_array(b.bytes().data(),4,1)&&b.bytes()==original);
}
