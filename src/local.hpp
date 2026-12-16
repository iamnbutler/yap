#pragma once
#include "parakeet.hpp"
#include "engine.hpp"
#include "speech.h"
#include <atomic>
#include <memory>
namespace local {
using namespace yap;
using Pack=std::shared_ptr<rnnt::Models>;
static Pack loaded;
static bool ready=false,loading=false,enabled=true;
static unsigned generation=0;
static dispatch_queue_t queue(){
    static auto q=dispatch_queue_create("Yap local speech",dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL,QOS_CLASS_USER_INITIATED,0));
    return q;
}
struct Job{
    Token token;
    unsigned slot;
    double hz;
    Pack pack;
    rnnt::Stream stream;
    AVAudioConverter *convert=nil;
    std::atomic<bool> cancelled=false;
    std::atomic<unsigned> backlog=0;
    string hypothesis;
    bool done=false;
    Job(Token t,unsigned i,double h,Pack m):token(t),slot(i),hz(h),pack(m),stream(*pack){}
    void report(bool ok){
        if(done)return;
        done=true;
        if(!cancelled)yap_result(token,slot,ok?stream.text().c_str():"","",ok?5:6);
        pack->clear();
    }
    bool transcribe(const float *x,int n,bool end){
        string old=hypothesis;
        if(!stream.write({x,size_t(n)},end,hypothesis))return false;
        if(!end&&!cancelled&&!hypothesis.empty()&&hypothesis!=old)
            yap_result(token,slot,"",hypothesis.c_str(),9);
        return true;
    }
    bool consume(std::span<const float> block,bool last){
        if(hz==16000)return transcribe(block.data(),int(block.size()),last);
        if(!convert){
            auto src=[[AVAudioFormat alloc]initStandardFormatWithSampleRate:hz channels:1];
            auto dst=[[AVAudioFormat alloc]initStandardFormatWithSampleRate:16000 channels:1];
            if(!src||!dst)return false;
            convert=[[AVAudioConverter alloc]initFromFormat:src toFormat:dst];
            if(!convert)return false;
        }
        AVAudioPCMBuffer *input=nil;
        if(!block.empty()){
            input=[[AVAudioPCMBuffer alloc]initWithPCMFormat:convert.inputFormat frameCapacity:AVAudioFrameCount(block.size())];
            if(!input||!input.floatChannelData)return false;
            input.frameLength=input.frameCapacity;
            memcpy(input.floatChannelData[0],block.data(),block.size_bytes());
        }
        auto out=[[AVAudioPCMBuffer alloc]initWithPCMFormat:convert.outputFormat frameCapacity:AVAudioFrameCount(ceil(block.size()*16000/hz)+512)];
        if(!out)return false;
        __block bool fed=false;
        NSError *err=nil;
        [convert convertToBuffer:out error:&err withInputFromBlock:^AVAudioBuffer *(AVAudioPacketCount,AVAudioConverterInputStatus *flag){
            if(!fed&&input){fed=true;*flag=AVAudioConverterInputStatus_HaveData;return input;}
            *flag=last?AVAudioConverterInputStatus_EndOfStream:AVAudioConverterInputStatus_NoDataNow;return nil;
        }];
        if(err||!out.floatChannelData)return false;
        return transcribe(out.floatChannelData[0],int(out.frameLength),last);
    }
};
using Ref=std::shared_ptr<Job>;
static void *create(Token token,unsigned slot,double rate){
    if(!loaded||!enabled||!ready||!(rate>=8000&&rate<=384000))return nullptr;
    return new Ref(std::make_shared<Job>(token,slot,rate,loaded));
}
static void append(void *h,const float *x,int n){
    auto job=*static_cast<Ref*>(h);
    if(job->cancelled)return;
    if(n<=0||n>job->hz||job->backlog.fetch_add(1,std::memory_order_relaxed)>150){
        job->cancelled=true;
        yap_result(job->token,job->slot,"","",6);return;
    }
    auto data=std::make_shared<std::vector<float>>(x,x+n);
    dispatch_async(queue(),^{
        @autoreleasepool{
            --job->backlog;
            if(job->cancelled||job->done)return;
            @try{
                if(!job->consume(*data,false))job->report(false);
            }@catch(NSException *){job->report(false);}
        }
    });
}
static void end(void *h,bool abort){
    auto job=*static_cast<Ref*>(h);
    if(abort)job->cancelled=true;
    dispatch_async(queue(),^{
        @autoreleasepool{
            if(job->done)return;
            @try{
                bool ok=!job->cancelled&&job->consume({},true);
                job->report(ok);
            }@catch(NSException *){job->report(false);}
        }
    });
}
static void release(void *h){delete static_cast<Ref*>(h);}
static const Decoder decoder={create,append,end,release};
static bool installed(){
    auto path=[rnnt::directory() URLByAppendingPathComponent:@"parakeet_unified_encoder_streaming_70_7_7_int8.mlmodelc"];
    return [NSFileManager.defaultManager fileExistsAtPath:path.path];
}
static void prepare(Engine& e,bool on){
    enabled=on;
    if(!on){
        ++generation;ready=loading=false;
        e.preferred=nullptr;
        auto previous=std::move(loaded);
        dispatch_async(queue(),^{(void)previous;});
        return;
    }
    if(ready||loading)return;
    e.preferred=&decoder;
    if(!installed())return;
    auto idNow=++generation;
    loading=true;
    dispatch_async(queue(),^{
        @autoreleasepool{
            auto pack=std::make_shared<rnnt::Models>();
            bool ok=false;
            @try{
                if(pack->open()){
                    rnnt::Stream warm(*pack);
                    string preview;
                    std::vector<float> zero(6400);
                    ok=warm.write(zero,true,preview)&&warm.text().empty();
                    pack->clear();
                }
            }@catch(NSException *){ok=false;}
            dispatch_async(dispatch_get_main_queue(),^{
                if(idNow!=generation)return;
                loading=false;
                if(ok&&enabled){loaded=pack;ready=true;}
            });
        }
    });
}
static bool forTest(Engine& e){
    if(!getenv("YAP_NATIVE_TEST"))return true;
    prepare(e,true);
    auto stop=CACurrentMediaTime()+30;
    while(loading&&CACurrentMediaTime()<stop)[NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.01]];
    return ready;
}
}
