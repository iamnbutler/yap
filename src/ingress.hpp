#pragma once
#include "limits.hpp"
#include <atomic>
#include <cstddef>
#include <cstring>
#include <span>
#include <array>
namespace yap {
template<unsigned capacity=262144> struct Ingress {
    using Counter=unsigned long long;
    static_assert(capacity>0&&(capacity&(capacity-1))==0&&std::atomic<Counter>::is_always_lock_free);
    static_assert(std::atomic<double>::is_always_lock_free);
    alignas(128) std::atomic<Counter> head=0;
    alignas(128) std::atomic<Counter> tail=0;
    std::atomic<double> hz=0;
    std::atomic<Counter> firstHost=0;
    double requested=0;
    alignas(128) std::array<float,capacity> data{};
    bool ended()const noexcept{return head.load(std::memory_order_acquire)>=spill;}
    void seal() noexcept {head.fetch_or(stopped,std::memory_order_acq_rel);}
    bool push(const float* input,unsigned n,Counter host=0) noexcept {
        auto end=head.load(std::memory_order_relaxed);
        if(end>=spill||!n)return false;
        auto start=tail.load(std::memory_order_acquire);
        if(!input||!fits(start,end,n,capacity)){
            head.compare_exchange_strong(end,end|spill,std::memory_order_release,std::memory_order_relaxed);
            return false;
        }
        if(!end)firstHost.store(host,std::memory_order_relaxed);
        auto base=unsigned(end&(capacity-1));
        unsigned first=n<capacity-base?n:capacity-base;
        std::memcpy(data.data()+base,input,first*sizeof(float));
        if(n>first)std::memcpy(data.data(),input+first,(n-first)*sizeof(float));
        return head.compare_exchange_strong(end,end+n,std::memory_order_release,std::memory_order_relaxed);
    }
    template<class Consume> bool drain(Consume use){
        auto mark=head.load(std::memory_order_acquire);
        if(mark&spill)return false;
        auto end=mark&indexMask,start=tail.load(std::memory_order_relaxed);
        if(end<start||end-start>capacity)return false;
        if(end==start)return true;
        auto base=unsigned(start&(capacity-1));
        unsigned n=unsigned(end-start);
        auto first=n<capacity-base?n:capacity-base;
        use(std::span<const float>(data.data()+base,first));
        if(first<n)use(std::span<const float>(data.data(),n-first));
        tail.store(end,std::memory_order_release);
        return true;
    }
};
}
