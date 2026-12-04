#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <unordered_map>
namespace dds::cdr::detail {
// Store both duplicate-detection and handled state in one index. Up to 32
// distinct members need no dynamic allocation. Keep overflow hashed so an
// adversarially large mutable sample does not induce a quadratic full scan.
// Entries are local to one aggregate read, not shared across nested callbacks.
class MutableMemberTracker {
    static constexpr std::size_t inline_capacity=32;
    struct Entry {uint32_t id;bool handled;};
    std::array<Entry,inline_capacity> local_;
    std::size_t used_=0;
    std::optional<std::unordered_map<uint32_t,bool>> extra_;
    const bool* find(uint32_t id) const {
        for(std::size_t i=0;i<used_;++i)
            if(local_[i].id==id)return &local_[i].handled;
        if(extra_){
            const auto it=extra_->find(id);
            if(it!=extra_->end())return &it->second;
        }
        return nullptr;
    }
public:
    // nullptr denotes duplicate, not an unhandled entry.
    bool* insert(uint32_t id){
        for(std::size_t i=0;i<used_;++i)if(local_[i].id==id)return nullptr;
        if(used_<inline_capacity){
            local_[used_]={id,false};
            return &local_[used_++].handled;
        }
        if(!extra_)extra_.emplace();
        const auto entry=extra_->emplace(id,false);
        return entry.second?&entry.first->second:nullptr;
    }
    bool complete(const uint32_t* required,std::size_t count) const {
        for(std::size_t i=0;i<count;++i){
            const auto* entry=find(required[i]);
            if(!entry||!*entry)return false;
        }
        return true;
    }
};
}
