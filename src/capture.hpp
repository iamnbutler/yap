#pragma once
#include "ingress.hpp"
static std::shared_ptr<Ingress<>> mic;
static AVAudioEngine *device;
static double captureBegan;
static int captureAttempt;
static dispatch_queue_t captureQueue(){
    static auto q=dispatch_queue_create("Yap capture",dispatch_queue_attr_make_with_qos_class(DISPATCH_QUEUE_SERIAL,QOS_CLASS_USER_INTERACTIVE,0));
    return q;
}
static void fail(NSString *);
static void receivePCM(Token,std::span<const float>,const Ingress<>* =nullptr);
static bool drainAudio(const std::shared_ptr<Ingress<>>& p){
    auto t=engine.session.gate.token;
    return p->drain([&](std::span<const float> x){
        if(engine.tape.frames==0){
            auto hz=p->hz.load(std::memory_order_acquire);
            if(hz!=engine.tape.hz)engine.tape.setRate(hz);
        }
        recovery::append(x,p->hz.load());
        receivePCM(t,x,p.get());
    });
}
static bool stopAudio(bool flush=false){
    if(!mic){recovery::stop(false);return true;}
    auto p=std::exchange(mic,{});
    p->seal();
    if(!priming&&takeClock.token&&diagnostics::current.id>0){
        if(captureBegan){
            diagnostics::current.sinkAttempt=captureAttempt;
            diagnostics::current.captureStartedMs=diagnostics::ms(takeClock.start,captureBegan);
            diagnostics::current.keyToCaptureMs=diagnostics::ms(takeClock.key,captureBegan);
        }
        auto h=p->head.load();
        diagnostics::current.spillCount=!!(h&spill);diagnostics::current.capturedFrames=h&indexMask;
    }
    captureBegan=0;audio=nil;
    dispatch_async(captureQueue(),^{
        @autoreleasepool{
            [device stop];device=nil;
        }
    });
    bool ok=!flush||drainAudio(p);
    recovery::stop(flush&&ok);return ok;
}
static auto receiver(const std::shared_ptr<Ingress<>>& inlet){
    auto p=inlet;
    return ^OSStatus(const AudioTimeStamp *at,AVAudioFrameCount n,const AudioBufferList *pcm) noexcept __attribute__((nonblocking)) {
        const float *samples=nullptr;
        if(pcm&&pcm->mNumberBuffers){
            const auto &b=pcm->mBuffers[0];
            if(b.mNumberChannels==1&&b.mDataByteSize/sizeof(float)>=n)samples=static_cast<const float*>(b.mData);
        }
        p->push(samples,n,at&&(at->mFlags&kAudioTimeStampHostTimeValid)?at->mHostTime:0);
        return noErr;
    };
}
static AVAudioSinkNode *makeSink(const std::shared_ptr<Ingress<>>& p){
    auto block=receiver(p);
    if(@available(macOS 27.0,*))return [[AVAudioSinkNode alloc]initWithRealtimeSafeReceiverBlock:block];
    return [[AVAudioSinkNode alloc]initWithReceiverBlock:block];
}
static void openAudio(Token token){
    double requested=CACurrentMediaTime();
    auto p=std::make_shared<Ingress<>>();
    p->requested=requested;
    mic=p;
    lastAudio=CACurrentMediaTime();
    dispatch_async(captureQueue(),^{
        @autoreleasepool{
            if(p->ended())return;
            NSString *why=@"Couldn’t start the microphone";
            AVAudioEngine *e=nil;
            for(int attempt=0;attempt<2;attempt++){
                if(p->ended()||p->head.load(std::memory_order_acquire))break;
                @try{
                    e=[AVAudioEngine new];
                    auto input=e.inputNode;
                    auto fmt=[input outputFormatForBus:0];
                    auto hz=fmt.sampleRate;
                    if(!fmt.channelCount||!(hz>=8000&&hz<=384000)||fmt.commonFormat!=AVAudioPCMFormatFloat32||fmt.interleaved||hz!=[input inputFormatForBus:0].sampleRate){
                        why=@"No usable microphone · Check Sound settings";break;
                    }
                    if(p->ended())return;
                    p->hz.store(hz,std::memory_order_release);
                    if(!attempt){
                        auto sink=makeSink(p);
                        [e attachNode:sink];
                        [e connect:input to:sink format:fmt];
                    }else{
                        [input installTapOnBus:0 bufferSize:512 format:fmt block:^(AVAudioPCMBuffer *buffer,AVAudioTime *at){
                            auto data=buffer.floatChannelData;
                            p->push(data?data[0]:nullptr,buffer.frameLength,at.hostTimeValid?at.hostTime:0);
                        }];
                    }
                    if(p->ended())return;
                    NSError *error=nil;
                    if([e startAndReturnError:&error]){
                        if(p->ended()){[e stop];return;}
                        device=e;double began=CACurrentMediaTime();
                        dispatch_async(dispatch_get_main_queue(),^{
                            if(mic==p&&(priming||(live()&&engine.session.gate.token==token))){
                                audio=e;
                                captureBegan=began;captureAttempt=attempt+1;
                            }
                        });
                        return;
                    }
                }@catch(NSException *exception){why=@"Microphone changed · Start again";}
                [e stop];e=nil;
            }
            dispatch_async(dispatch_get_main_queue(),^{
                if(mic!=p)return;
                if(priming){priming=false;stopAudio();return;}
                if(live()&&engine.session.gate.token==token){diagnostics::current.result=diagnostics::CaptureFailure;fail(why);}
            });
        }
    });
}
