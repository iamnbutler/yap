#include "speech.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <span>
#include <vector>
using Series=std::vector<float>;
struct Receiver {
    AVAudioConverter *converter;
    Series delivered;
    unsigned ends=0;
    explicit Receiver(unsigned hz){
        auto src=[[AVAudioFormat alloc]initStandardFormatWithSampleRate:hz channels:1];
        auto dst=[[AVAudioFormat alloc]initStandardFormatWithSampleRate:16000 channels:1];
        converter=[[AVAudioConverter alloc]initFromFormat:src toFormat:dst];
    }
    bool pull(std::span<const float> samples){
        if(!converter||ends)return false;
        bool ending=samples.empty();
        bool ok=yap_convert(converter,samples.data(),uint32_t(samples.size()),^bool(AVAudioPCMBuffer *b,bool final){
            if(ends||!b.floatChannelData||(!ending&&final)||(!final&&!b.frameLength))return false;
            auto p=b.floatChannelData[0];
            delivered.insert(delivered.end(),p,p+b.frameLength);
            ends+=final;return true;
        });
        return ok&&ends==unsigned(ending);
    }
};
static Series signal(int n,unsigned seed){
    Series x(n);
    for(auto &v:x){
        seed=seed*1664525u+1013904223u;
        v=float(int(seed>>16)-32768)/65536.f;
    }
    return x;
}
int main(){@autoreleasepool{
    for(float level:{0.f,.75f,-.75f})@autoreleasepool{
        Series x(480);x[477]=level;
        Receiver a(48000);
        if(!a.pull(x)||!a.pull({})||a.delivered.size()!=160)return 1;
        if(!level&&std::any_of(a.delivered.begin(),a.delivered.end(),[](float a){return a!=0;}))return 2;
        if(level&&a.delivered.back()*level<.1f)return 3;
    }
    for(int length:{1,4095,4096,4097,8193,16000})@autoreleasepool{
        auto x=signal(length,301);
        Receiver a(16000),b(16000);
        if(!a.pull(x)||!a.pull({})||x!=a.delivered)return 4;
        for(size_t k=0;k<x.size();k+=4096)if(!b.pull(std::span(x).subspan(k,std::min<size_t>(4096,x.size()-k))))return 5;
        if(!b.pull({})||x!=b.delivered)return 6;
    }
    unsigned cases=0;
    for(int rate:{8000,16000,22050,24000,32000,44100,48000,88200,96000,192000,384000})
      for(int k=1;k<=46;++k)for(int extra:{0,1,2,8})@autoreleasepool{
        int n=int(std::lround(.01*rate))*k;
        int q=int(.04*rate);
        auto x=signal(n+extra*q,rate+k);
        Receiver a(rate),b(rate);
        if(!a.pull(std::span(x).first(n)))return 7;
        for(int j=0;j<extra;j++)if(!a.pull(std::span(x).subspan(n+j*q,q)))return 8;
        for(size_t p=0;p<x.size();p+=257)if(!b.pull(std::span(x).subspan(p,std::min<size_t>(257,x.size()-p))))return 9;
        if(!a.pull({})||!b.pull({}))return 10;
        double expected=x.size()*16000./rate;
        if(std::abs(a.delivered.size()-expected)>1||a.delivered!=b.delivered){
            printf("PCM %d input %d plus %d blocks, actual %zu split %zu expected %.3f\n",rate,n,extra,a.delivered.size(),b.delivered.size(),expected);
            return 11;
        }
        if(rate==16000&&a.delivered!=x)return 12;
        ++cases;
    }
    auto x=signal(8160,218);
    Receiver abort(48000);
    __block int seen=0;
    if(yap_convert(abort.converter,x.data(),uint32_t(x.size()),^bool(AVAudioPCMBuffer *,bool){++seen;return false;})||seen!=1)return 13;
    if(yap_convert(abort.converter,nullptr,480,^bool(AVAudioPCMBuffer *,bool){++seen;return true;})||seen!=1)return 14;
    printf("PCM %u whole and split schedules, signed tail, silence, 4096 boundary and declined output passed\n",cases);
}}
