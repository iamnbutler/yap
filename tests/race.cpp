#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstdio>
#include <thread>
#include "ingress.hpp"
using Queue=yap::Ingress<256>;
static bool push(Queue &queue,const float *samples,unsigned n) noexcept [[clang::nonblocking]] {
    return queue.push(samples,n,1000u+unsigned(samples[0]));
}
int main(){
    Queue q;
    constexpr unsigned total=131072;
    std::thread writer([&]{
        std::array<float,47> block;
        for(unsigned k=0;k<total;){
            unsigned n=std::min((k*11u+5u)%47+1,total-k);
            for(unsigned i=0;i<n;i++)block[i]=float(k+i);
            while(k+n>q.tail.load(std::memory_order_relaxed)+256)std::this_thread::yield();
            if(!push(q,block.data(),n))std::abort();
            k+=n;
        }
        q.seal();
        if(push(q,block.data(),1))std::abort();
    });
    unsigned next=0;
    while(next<total){
        if(!q.drain([&](auto span){if(q.firstHost.load(std::memory_order_relaxed)!=1000)std::_Exit(11);for(float x:span)if(x!=float(next++))std::abort();}))std::abort();
        std::this_thread::yield();
    }
    writer.join();
    if(next!=total||!q.ended())return 1;
    std::printf("Verified %u samples\n",next);
}
