#include "dds/cdr/CdrBuffer.h"
#include <cstring>
namespace dds::cdr {
void CdrBuffer::reset_sample_state() noexcept {
    // Idle is a precondition: no guard can retain old sample offsets.
    pos_=origin_=patch_floor_=limit_floor_=0;
    payload_end_=SIZE_MAX;
    budget_.reset();
    limits_.clear();
    borrowed_=false;borrowed_data_=nullptr;borrowed_size_=0;
}
bool CdrBuffer::reserve_output(size_t capacity){
    if(borrowed_||!idle()||payload_end_!=SIZE_MAX||pos_!=data_.size()||capacity>limit_)return false;
    data_.reserve(capacity);
    return true;
}
bool CdrBuffer::exchange_output(std::vector<uint8_t>& output) noexcept {
    if(&output==&data_||borrowed_||!idle()||payload_end_!=SIZE_MAX||pos_!=data_.size())return false;
    data_.swap(output);
    data_.clear();
    reset_sample_state();
    return true;
}
bool CdrBuffer::reset_output() noexcept {
    if(!idle())return false;
    data_.clear();
    reset_sample_state();
    return true;
}
bool CdrBuffer::release_storage() noexcept {
    if(!idle())return false;
    std::vector<uint8_t>().swap(data_);
    reset_sample_state();
    return true;
}
bool CdrBuffer::load(const uint8_t* v,size_t n){
    if(!idle()||n>limit_||(!v&&n))return false;
    if(!n)return reset_output();
    if(aliases_owned(v,n)){
        // Verify the whole source is live before moving overlapping bytes.
        const auto q=reinterpret_cast<uintptr_t>(v);
        const auto base=reinterpret_cast<uintptr_t>(data_.data());
        if(q<base||q-base>data_.size()||n>data_.size()-(q-base))return false;
        std::memmove(data_.data(),v,n);
        data_.resize(n);
    }else if(n<=data_.capacity()){
        // No allocation and uint8_t element operations cannot throw.
        data_.assign(v,v+n);
    }else{
        // Stage growth: assign need not preserve the old sample on bad_alloc.
        std::vector<uint8_t> tmp(v,v+n);
        data_.swap(tmp);
    }
    reset_sample_state();
    return true;
}
bool CdrBuffer::borrow_input(const uint8_t* v,size_t n) noexcept {
    if(!idle()||n>limit_||(!v&&n)||aliases_owned(v,n))return false;
    data_.clear(); // keep owned capacity; borrowed storage is never freed here
    reset_sample_state();
    borrowed_=true;borrowed_data_=n?v:nullptr;borrowed_size_=n;
    return true;
}
}
