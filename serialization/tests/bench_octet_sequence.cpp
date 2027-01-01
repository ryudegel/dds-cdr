// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#include <dds/serialization/SlotSerializationPlan.h>
#include <dds/serialization/PrimitiveCollection.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <iostream>
#include <optional>
#include <stdexcept>

using namespace dds::serialization;
using Clock = std::chrono::steady_clock;
void check(bool b) { if (!b) throw std::runtime_error("octet benchmark failed"); }
template<class F>
double measure(size_t count, F run) {
    for(size_t i=0;i<5;++i) check(run());
    auto start=Clock::now();
    for(size_t i=0;i<count;++i) check(run());
    return std::chrono::duration<double,std::nano>(Clock::now()-start).count()/count;
}
int main() {
    const SlotSerializationPlan plan{SerializationSchema({{1,Kind::PrimitiveSequence,16u*1024u*1024u,0,Kind::U8}}),{{1,Kind::PrimitiveSequence}}};
    const Options options;
    std::cout<<"run,payload_bytes,iterations,mode,mean_ns\n";
    for (size_t n : {size_t(65536),size_t(1048576),size_t(10485760)}) {
        Octets payload(n),wire;
        for(size_t i=0;i<n;++i) payload[i]=static_cast<uint8_t>(i*17u+3u);
        auto view=PrimitiveReadView::sequence(payload);ReadField r=&view;
        check(plan.serialize(&r,1,options,wire));
        Octets dest;dest.reserve(n);
        auto write=PrimitiveWriteView::sequence(dest);WriteField w=&write;
        std::optional<PrimitiveWriteView> stage_view;
        Octets published;
        auto decode=[&]{return plan.decode_stage(&w,1,options,Trust::Untrusted,wire.data(),wire.size());};
        auto transactional=[&]{return plan.deserialize(published,options,Trust::Untrusted,wire.data(),wire.size(),[]{return Octets{};},[&](Octets& stage){stage_view=PrimitiveWriteView::sequence(stage);return std::array<WriteField,1>{&*stage_view};});};
        check(decode() && dest==payload);check(transactional() && published==payload);
        const size_t count=n<=65536?1000:n<=1048576?100:20;
        for(int run=0;run<5;++run) for(int i=0;i<2;++i) {
            const bool stage=(run+i)%2==0;
            const double ns=stage?measure(count,decode):measure(count,transactional);
            check(stage?dest==payload:published==payload);
            std::cout<<run<<','<<n<<','<<count<<','<<(stage?"reuse_stage":"deserialize")<<','<<ns<<'\n';
        }
    }
}
