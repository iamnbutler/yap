#import <AVFoundation/AVFoundation.h>
#import <QuartzCore/QuartzCore.h>
#include "engine.hpp"
#include "voice.hpp"
#include "local.hpp"
#include "speech.h"
#include <sstream>
#include <random>
using namespace yap;
static Engine e;
static int previews;
static double firstPreview;
extern "C" void yap_installed(bool){}
extern "C" void yap_result(uint64_t t,int i,const char *s,const char *p,int status){
    string a=s,b=p;
    dispatch_async(dispatch_get_main_queue(),^{
        if(!e.receive(t,i,a,b,status))return;
        if(status==1&&e.streams.contains(i))
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW,350*NSEC_PER_MSEC),dispatch_get_main_queue(),^{e.receive(t,i,"","",8);});
        if((!status||status==9)&&(!a.empty()||!b.empty())){
            if(!previews)firstPreview=CACurrentMediaTime();
            ++previews;
        }
    });
}
static auto words(const string& s){return voice::tokens(s);}
static int distanceWords(const string& expected,const string& actual){return int(voice::errors(words(expected),words(actual)));}
static void spin(double s) {
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:s]];
}
struct Noise {
    std::mt19937 gen;
    std::normal_distribution<float> normal;
    float level,state=0;
    float operator()(){
        state=.95f*state+.31225f*normal(gen);
        return level*(.65f*state+.76f*normal(gen));
    }
};
int main(int argc,const char **argv) {
    @autoreleasepool{
        if(argc!=2)return 1;
        if(!local::forTest(e))return 9;
        NSString *base=@(argv[1]);
        NSString *lines=[NSString stringWithContentsOfFile:[base stringByAppendingPathComponent:@"inputs"] encoding:NSUTF8StringEncoding error:nil];
        NSArray<NSString *> *table=[lines componentsSeparatedByString:@"\n"];
        if(table.count<2)return 1;
        bool ok=true;
        struct Test{int wpm,db,snr;bool typed;};
        const Test cases[]={{160,-30,0,false},{245,-30,0,false},{245,-52,0,false},{245,-58,0,false},{245,-58,0,true},{245,-58,20,true},{245,-58,10,true},{245,-58,5,true},{245,-58,5,false}};
        for(auto c:cases)@autoreleasepool{
            if(std::getenv("YAP_SHORT") && (c.db!=-58||!c.typed))continue;
            int nwords=0,errors=0,missed=0,live=0,typed=0,nclips=0,parakeet=0;
            for(unsigned j=0;j<table.count;j++)@autoreleasepool{
                string ref=table[j].UTF8String;if(ref.empty())continue;
                auto path=[base stringByAppendingFormat:@"/%u-%d.aiff",j,c.wpm];
                auto file=[[AVAudioFile alloc]initForReading:[NSURL fileURLWithPath:path] error:nil];
                if(!file||!file.length)return 2;
                auto b=[[AVAudioPCMBuffer alloc]initWithPCMFormat:file.processingFormat frameCapacity:(AVAudioFrameCount)file.length];
                if(![file readIntoBuffer:b error:nil]||!b.floatChannelData||!b.frameLength)return 2;
                auto hz=file.processingFormat.sampleRate;
                auto p=b.floatChannelData[0];size_t n=b.frameLength;
                double rms=0;for(size_t l=0;l<n;l++)rms+=p[l]*p[l];
                if(!rms)return 3;
                float level=std::pow(10.f,c.db/20.f);
                float gain=level/std::sqrt(rms/n);
                Noise noise{std::mt19937(j+123),{},c.snr?level/std::pow(10.f,c.snr/20.f):0.f};
                previews=0;firstPreview=0;
                if(!e.start(hz))return 4;
                string marker="Clip-01.wav";
                if(c.typed){
                    e.typed("Clip-");
                    e.typed(marker);
                    std::vector<float> gap(size_t(hz*.35));
                    for(auto &x:gap)x=noise();
                    e.feed(gap);
                    if(!e.tape.typing)return 5;
                }
                for(size_t l=0;l<n;l++)p[l]=p[l]*gain+noise();
                for(size_t pos=0;pos<n;){size_t len=std::min(size_t(hz*.1),n-pos);e.feed({p+pos,len});pos+=len;}
                auto &s=e.session;
                bool opened=s.active>=0;
                e.seal();
                double until=CACurrentMediaTime()+12;
                while(s.gate.phase==Drain&&CACurrentMediaTime()<until)spin(.002);
                string out=s.output();
                if(!s.issue()||s.incomplete||!e.streams.empty())return 6;
                if(c.typed){
                    if(!out.starts_with(marker))return 7;
                    out=strip(out.substr(marker.size()));++typed;
                }
                parakeet+=e.nativeFinals;
                int count=distanceWords(ref,out);
                if(std::getenv("YAP_CLIP_SCORES"))printf("clip=%u errors=%d\n",j,count);
                nwords+=words(ref).size();errors+=count;missed+=!opened||out.empty();live+=(previews>0);++nclips;
            }
            printf("wpm=%d rms=%d snr=%d typed=%d errors=%d/%d WER=%.1f%% missed=%d/%d live=%d\n",c.wpm,c.db,c.snr,typed,errors,nwords,100.*errors/nwords,missed,nclips,live);fflush(stdout);
            if(local::ready){
                printf("Parakeet selected for %d of %d\n",parakeet,nclips);
                if(parakeet!=nclips)ok=false;
            }
            if(!nwords||(!c.snr&&(missed||!live||errors*10>nwords)))ok=false;
        }
        return ok?0:8;
    }
}
