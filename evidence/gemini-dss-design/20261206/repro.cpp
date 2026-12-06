// Minimal extracted expressions from DynamicType bea16ed, not full DSS runtime.
#include <cstdint>
#include <vector>
#include <iostream>
#include <limits>
struct Dimensions {
    std::vector<uint32_t> array_dimensions;
    uint32_t total_array_elements() const noexcept {
        if (array_dimensions.empty()) return 0;
        uint32_t total = 1;
        for (uint32_t d : array_dimensions) total *= d;
        return total;
    }
};
int main() {
    Dimensions d{{65536,65536}};
    const uint64_t expected=uint64_t(d.array_dimensions[0])*d.array_dimensions[1];
    std::cout << "array dimensions 65536 x 65536: legacy=" << d.total_array_elements() << " mathematical=" << expected << '\n';
    if(d.total_array_elements()!=0 || expected!=4294967296ULL) return 1;
    // Existing primitive sequence guard at CDynamicInstance.cpp:3021; not a claim about nested paths.
    const size_t remaining=8, elem_size=8;
    const uint32_t count=std::numeric_limits<uint32_t>::max();
    const bool rejects=static_cast<size_t>(count)>remaining/elem_size;
    std::cout << "primitive sequence count="<<count<<" remaining="<<remaining<<" element_size="<<elem_size<<" guard_rejects="<<rejects<<'\n';
    return rejects?0:2;
}
