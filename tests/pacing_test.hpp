#pragma once
static int pacingTest(NSString *path){
    NSError *err=nil;
    auto f=[[AVAudioFile alloc]initForReading:[NSURL fileURLWithPath:path] error:&err];
    if(!f||f.length<=0)return 40;
    auto pcm=[[AVAudioPCMBuffer alloc]initWithPCMFormat:f.processingFormat frameCapacity:(AVAudioFrameCount)f.length];
    if(![f readIntoBuffer:pcm error:&err])return 41;
    double rate=f.processingFormat.sampleRate;
    if(pcm.frameLength<rate*4)return 42;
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
    topEdge=NSMinY(area)+16+panelPoints(expand?6:5);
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
        s.hear(token,i,"Bring the blue folder to the studio on Monday. I left it on the shelf underneath the tape deck. There are three different takes of the last song. The first one has a little noise at the beginning. Let’s listen to the second one before we decide. I think it has the best ending.","",true);
    }
    __block unsigned offset=0;
    double audioStart=CACurrentMediaTime();
    timer=[NSTimer scheduledTimerWithTimeInterval:.008 repeats:YES block:^(NSTimer *){
        unsigned at=std::min<unsigned>(pcm.frameLength,unsigned((CACurrentMediaTime()-audioStart)*rate));
        auto count=at-offset;
        if(count){
            AudioBufferList list={1,{{1,UInt32(sizeof(float)*count),pcm.floatChannelData[0]+offset}}};
            sink(nullptr,count,&list);
            offset=at;
        }
        if(!drainInput())abort();
    }];
    pump(.65);
    printf("prep=%.3f front=%.3f link=%.3f callback=%.3f ms\n",(prepared-triggerAt)*1000,(front-triggerAt)*1000,(linked-triggerAt)*1000,(firstUpdate-triggerAt)*1000);
    if(shownAt>triggerAt)printf("first_metal_present_ms=%.3f\n",1000*(shownAt-triggerAt));
    measure=true;
    pump(3.0);
    measure=false;pump(.08);
    bool updated=writer.string.length>0&&lineCount==(expand?6U:5U);
    printf("height=%.0f rows=%u fixedTop=%d\n",NSHeight(panel.frame),lineCount,topEdge==NSMaxY(panel.frame));
    updated=updated&&topEdge==NSMaxY(panel.frame);
    discardTake();pump(.15);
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
    printf("callbacks=%u presented=%u unique=%u skipped=%u fps=%.2f motionFPS=%.2f median=%.3fms p99=%.3fms worst=%.3fms liveText=%d reduceMotion=%d\n",
        submits,count,unique,skipped,fps,(unique-1)/(prev-first),delta[delta.size()/2],delta[delta.size()*99/100],delta.back(),updated,reduceMotion.load());
    return updated && fps>=maximum*.98 && (reduceMotion||unique==count) && delta[delta.size()*99/100]<1500./maximum?0:45;
}
