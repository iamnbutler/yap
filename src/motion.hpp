#pragma once
#include "tape.hpp"
namespace scope {
using namespace yap;
struct alignas(8) Uniforms {
    float size[2],time,live,offset,meter,scale,energy;
    float levels[192],marks[192];
};
static_assert(sizeof(Uniforms)==1568);
struct Motion {
    Uniforms signal{};
    std::array<float,32> power{},peaks{};
    uint64_t count=0;
    bool marked=false;
    double sample=0,arrival=0,window=0,previous=0,delay=0,rate=100;
    float level=0,charge=0;
    double playhead(double now)const{
        if(window<=0)return sample;
        return sample-delay*std::clamp(1.-(now-arrival)/window,0.,1.);
    }
    void update(const Tape &t,double now,bool smooth){
        if(smooth && count==t.bins && sample==t.seconds()){
            if(!marked&&t.ago(0).typed)signal.marks[191]=1;
            marked=t.ago(0).typed;
            return;
        }
        marked=t.ago(0).typed;
        double next=t.seconds();
        double length=next-sample;
        double from=playhead(now);
        window=smooth&&length>0?std::clamp(length,.008,.16):0;
        delay=window?std::clamp(next-from,0.,window*1.24):0;
        arrival=now;sample=next;count=t.bins;rate=t.hz/t.width;
        float floor=std::max(.00008f,t.noise*1.85f);
        for(unsigned i=0;i<power.size();i++){
            auto a=t.ago(i);
            float signal=std::max(0.f,std::max(a.rms,.18f*a.peak)-floor);
            power[i]=std::min(1.f,.227f*std::log1p(800.f*signal));
            peaks[i]=a.peak;
        }
        if(!smooth){
            level=charge=0;
            for(unsigned i=0;i<power.size();i++){
                level=std::max(level,peaks[i]*std::exp(-.095f*i));
                charge=std::max(charge,power[i]*std::exp(-.12f*i));
            }
        }
        float env=0;
        float raw[192]{};
        for(int i=0;i<192;i++){
            int k=(191-i)*2-int(count&1);
            auto a=t.ago(std::max(k,0)),b=t.ago(k+1);
            float rms=std::sqrt((a.rms*a.rms+b.rms*b.rms)*.5f);
            float v=std::min(1.f,std::pow(rms*6.f,.40f)+.18f*std::max(a.peak,b.peak));
            env=std::max(v,.87f*env);
            raw[i]=env;
            signal.marks[i]=a.typed||b.typed;
        }
        if(count&1)signal.marks[191]=std::max(signal.marks[191],float(t.ago(0).typed));
        for(int i=0;i<192;i++){
            float v=0;
            for(int j=-7;j<=7;j++)v+=raw[std::clamp(i+j,0,191)]*(8-std::abs(j))/64.f;
            signal.levels[i]=v;
        }
    }
    Uniforms at(double now,double elapsed,bool live,bool reduce){
        auto u=signal;
        double dt=std::clamp(now-previous,0.,.3);
        previous=now;
        double head=playhead(now)*rate;
        float delayBins=std::clamp(count-head-.5,0.,30.);
        int i=int(delayBins);
        auto interpolate=[&](const auto &v){return std::lerp(v[i],v[i+1],delayBins-i);};
        if(window){
            bool stale=now-arrival>window+.04;
            float peak=stale?0:interpolate(peaks);
            float target=stale?0:interpolate(power);
            level+=(peak-level)*(1-std::exp(-dt/(peak>level?.010:.105)));
            charge+=(target-charge)*(1-std::exp(-dt/(target>charge?.009:.072)));
        }
        u.meter=std::clamp((20*std::log10(std::max(.00001f,level))+78)*18/78,0.f,18.f);
        u.time=reduce?0:std::max(0.,elapsed);
        u.live=live;
        u.energy=live?charge:0;
        u.offset=std::clamp(double((count+1)/2)-head*.5,0.,15.);
        return u;
    }
};
}
