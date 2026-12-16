#pragma once
#import <libproc.h>
#import <mach/mach_time.h>
static int pacingTest(NSString *path){
    NSError *err=nil;
    auto f=[[AVAudioFile alloc]initForReading:[NSURL fileURLWithPath:path] error:&err];
    if(!f||f.length<=0)return 40;
    auto pcm=[[AVAudioPCMBuffer alloc]initWithPCMFormat:f.processingFormat frameCapacity:(AVAudioFrameCount)f.length];
    if(![f readIntoBuffer:pcm error:&err])return 41;
    double rate=f.processingFormat.sampleRate;
    bool sustained=getenv("YAP_LONG_PACING")!=nullptr;
    bool freeze=getenv("YAP_TEST_STALE_TEXT")!=nullptr;
    double length=sustained?60.:3.;
    if(pcm.frameLength<rate*(length+1))return 42;
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [NSApp finishLaunching];
    bench=true;
    panelSetup();
    triggerAt=CACurrentMediaTime();stampFrame=true;
    if(!surface||!engine.start(rate))return 43;
    mode=Rec;place();syncEditor();
    auto area=panel.screen.visibleFrame;
    bool expand=NSProcessInfo.processInfo.environment[@"YAP_TEST_GROW"]!=nil;
    centerX=NSMaxX(area)-frameWidth/2-10;
    topEdge=NSMinY(area)+16+panelPoints(expand||sustained?6:5);
    resizeDeck(0);
    panel.ignoresMouseEvents=YES;
    double prepared=CACurrentMediaTime();
    [panel orderFrontRegardless];
    double front=CACurrentMediaTime();
    startClock();
    double linked=CACurrentMediaTime();
    int maximum=int(panel.screen.maximumFramesPerSecond);
    printf("window=%ld maxFPS=%d scale=%.1f\n",long(panel.windowNumber),maximum,panel.backingScaleFactor);fflush(stdout);
    auto token=engine.session.gate.token;
    mic=std::make_shared<Ingress<>>();
    mic->hz.store(rate);
    auto sink=receiver(mic);
    if(expand){
        auto &s=engine.session;
        int i=s.voice(0);s.closeVoice();
        s.hear(token,i,string("Bring the blue folder to the studio on Monday. I left it on the shelf underneath the tape deck. There are three different takes of the last song. The first one has a little noise at the beginning. Let’s listen to the second one before we decide. I think it has the best ending.")+
            (freeze?" Here is one more line for the end of the transcript. The editor must be full at this point.":""),"",true);
        syncEditor();
    }
    __block unsigned offset=0,parts=0,updates=0;
    __block NSUInteger visible=writer.string.length;
    auto seed=engine.session.runs.size();
    double audioStart=CACurrentMediaTime();
    frames.reserve(size_t(length*(maximum+10)));
    timer=[NSTimer scheduledTimerWithTimeInterval:.008 repeats:YES block:^(NSTimer *){
        unsigned at=std::min<unsigned>(pcm.frameLength,unsigned((CACurrentMediaTime()-audioStart)*rate));
        auto count=at-offset;
        if(count){
            AudioBufferList list={1,{{1,UInt32(sizeof(float)*count),pcm.floatChannelData[0]+offset}}};
            if(!freeze)sink(nullptr,count,&list);
            offset=at;
        }
        if(!drainInput())abort();
        auto shown=writer.string.length;
        if(shown==visible||engine.session.runs.size()<=seed)return;
        visible=shown;
        auto &v=engine.session.runs.back();
        if(!shown||v.typed||(v.stable.empty()&&v.tail.empty()))return;
        double elapsed=CACurrentMediaTime()-audioStart;
        if(elapsed<length){
            parts|=1u<<std::min(5u,unsigned(elapsed/10.));
            ++updates;
        }
    }];
    pump(.65);
    printf("prep=%.3f front=%.3f link=%.3f callback=%.3f ms\n",(prepared-triggerAt)*1000,(front-triggerAt)*1000,(linked-triggerAt)*1000,(firstUpdate-triggerAt)*1000);
    if(shownAt>triggerAt)printf("first_metal_present_ms=%.3f\n",1000*(shownAt-triggerAt));
    auto cost=[](){
        rusage_info_v0 usage{};
        if(proc_pid_rusage(getpid(),RUSAGE_INFO_V0,(rusage_info_t*)&usage)<0)abort();
        return usage;
    };
    auto begin=cost();
    double since=CACurrentMediaTime();
    measure=true;
    pump(length);
    measure=false;
    double measured=CACurrentMediaTime()-since;
    auto end=cost();
    mach_timebase_info_data_t scale;mach_timebase_info(&scale);
    auto cpu=(end.ri_user_time-begin.ri_user_time)+(end.ri_system_time-begin.ri_system_time);
    pump(.08);
    bool native=getenv("YAP_NATIVE_TEST")!=nullptr;
    bool updated=updates&&parts==(sustained?63u:1u)&&writer.string.length>0&&lineCount==(expand||sustained?6U:5U)&&(!native||engine.nativeOpens);
    printf("speech=%s liveChanges=%u intervals=%u chars=%zu seed=%zu cpu_one_core=%.3f%% footprint_end=%.1fMiB measured=%.3fs\n",
        engine.session.runs.size()==seed?"none":engine.nativeOpens?"parakeet":"apple",updates,parts,size_t(writer.string.length),seed,
        cpu*(1e-7*scale.numer/scale.denom)/measured,end.ri_phys_footprint/1048576.,measured);
    printf("height=%.0f rows=%u fixedTop=%d\n",NSHeight(panel.frame),lineCount,topEdge==NSMaxY(panel.frame));
    updated=updated&&topEdge==NSMaxY(panel.frame);
    if(!underlay.visible||!underlay.ignoresMouseEvents||!NSEqualRects(underlay.frame,NSInsetRect(panel.frame,-halo,-halo)))return 49;
    discardTake();pump(.15);
    if(underlay.visible)return 50;
    std::sort(frames.begin(),frames.end());
    double first=0,prev=0;
    unsigned unique=0,count=0,skipped=0;
    float phase=-1;
    std::vector<double> delta;
    for(auto [ts,ph]:frames){
        if(ts<=0){++skipped;continue;}
        if(!count)first=ts;
        else delta.push_back((ts-prev)*1000.);
        if(ph!=phase)++unique;
        phase=ph;prev=ts;++count;
    }
    if(delta.empty()||prev<=first){printf("No presentation times, callbacks=%d skipped=%d\n",submits,skipped);return 44;}
    std::sort(delta.begin(),delta.end());
    double fps=(count-1)/(prev-first);
    unsigned gaps=0,slots=0,repeated=0;
    for(double dt:delta){
        long ticks=lround(dt*maximum/1000.);
        if(ticks>1){++gaps;slots+=unsigned(ticks-1);}
        if(ticks<=0)++repeated;
    }
    printf("longIntervals=%u missedSlots=%u repeatedSlots=%u reports=%zu\n",gaps,slots,repeated,frames.size());
    printf("callbacks=%u presented=%u unique=%u skipped=%u fps=%.2f motionFPS=%.2f median=%.3fms p99=%.3fms worst=%.3fms liveText=%d reduceMotion=%d\n",
        submits,count,unique,skipped,fps,(unique-1)/(prev-first),delta[delta.size()/2],delta[delta.size()*99/100],delta.back(),updated,reduceMotion.load());
    return updated && maximum>0 && frames.size()==submits && !repeated && prev-first>=length*.98 && fps>=maximum*.98 && (reduceMotion||unique==count) && delta[delta.size()*99/100]<1500./maximum?0:45;
}
