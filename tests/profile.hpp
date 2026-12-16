#pragma once
namespace profile {
struct Samples{
    std::vector<double> ms;
    static double now(){return CACurrentMediaTime();}
    void take(double start){ms.push_back((now()-start)*1000.);}
    void show(const char *label){
        if(ms.empty())return;
        std::sort(ms.begin(),ms.end());
        printf("%s n=%zu p50=%.4f p95=%.4f max=%.4f ms\n",label,ms.size(),(ms[(ms.size()-1)/2]+ms[ms.size()/2])*.5,ms[ms.size()-1-ms.size()/20],ms.back());fflush(stdout);
    }
};
static int summon(){
    testing=bench=true;
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [NSApp finishLaunching];
    double initial=Samples::now();panelSetup();
    printf("panel_setup=%.3f ms\n",1000*(Samples::now()-initial));
    if(!surface)return 45;
    pump(.5);
    Samples order,commit,first,close,stop;
    auto once=[&](int i){
        triggerAt=Samples::now();stampFrame=true;shownAt=0;
        if(!engine.start(48000))return false;
        mode=Rec;place();syncEditor();
        auto area=panel.screen.visibleFrame;
        centerX=NSMaxX(area)-frameWidth/2-10;topEdge=NSMinY(area)+16+panelPoints(5);
        resizeDeck(0);panel.ignoresMouseEvents=YES;
        [panel orderFrontRegardless];
        double placed=Samples::now();
        startClock();
        double linked=Samples::now();
        pump(.28);
        double when=Samples::now();
        [panel orderOut:nil];
        double hidden=Samples::now();
        discardTake();
        double stopped=Samples::now();
        if(shownAt<=triggerAt||shownAt>when)return false;
        double ms=1000*(shownAt-triggerAt);
        if(i<0)printf("first_open order=%.3f link=%.3f metal=%.3f ms\n",
                      1000*(placed-triggerAt),1000*(linked-triggerAt),ms);
        else{
            order.ms.push_back(1000*(placed-triggerAt));
            commit.ms.push_back(1000*(linked-triggerAt));
            first.ms.push_back(ms);
            close.ms.push_back(1000*(hidden-when));
            stop.ms.push_back(1000*(stopped-when));
        }
        pump(.24);
        return !panel.visible;
    };
    for(int i=-1;i<12;i++)@autoreleasepool{if(!once(i))return 46;}
    order.show("order_front");commit.show("display_start");first.show("first_present");
    close.show("order_out");stop.show("stop_complete");
    return 0;
}
static int costs(){
    testing=bench=true;
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [NSApp finishLaunching];
    double begin=Samples::now();
    panelSetup();
    printf("panelSetup=%.3f ms\n",1000*(Samples::now()-begin));
    if(!engine.start(48000)||!surface)return 45;
    mode=Rec;
    place();
    auto ctx=bitmap(frameWidth,panelPoints(5),2,^{});
    auto g=[NSGraphicsContext graphicsContextWithBitmapImageRep:ctx];
    [NSGraphicsContext saveGraphicsState];
    NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithCGContext:g.CGContext flipped:YES];
    CGContextTranslateCTM(g.CGContext,0,panelPoints(5));CGContextScaleCTM(g.CGContext,1,-1);
    auto base=[&](){
        housing(restHeight);
        [face drawRect:face.bounds];
        [cover drawRect:cover.bounds];
    };
    double initial=Samples::now();
    syncEditor();base();
    printf("first_layout_paint=%.3f ms\n",1000*(Samples::now()-initial));
    Samples paint,tick,sync;
    for(int i=0;i<51;i++)@autoreleasepool{
        auto start=Samples::now();base();paint.take(start);
        NSRect area=NSMakeRect(206,6,114,34);
        [NSGraphicsContext saveGraphicsState];NSRectClip(area);
        engine.tape.frames+=4800;
        start=Samples::now();[face drawRect:area];tick.take(start);
        [NSGraphicsContext restoreGraphicsState];
    }
    [NSGraphicsContext restoreGraphicsState];
    paint.show("repaint");tick.show("timer");
    auto &s=engine.session;
    int slot=s.voice(0);
    string words;
    for(int n:{20,500,2000}){
        Samples live,idle;
        words.clear();
        static const std::array<const char*,8> sentence={"Bring ", "the ", "green ", "folder ", "over ", "to ", "my ", "desk. "};
        for(int k=0;k<n;k++)words+=sentence[k%sentence.size()];
        for(int i=0;i<60;i++)@autoreleasepool{
            s.hear(s.gate.token,slot,words,i%2?"and the tapes":"and the tape",false);
            auto start=Samples::now();
            syncEditor();live.take(start);
            start=Samples::now();syncEditor();idle.take(start);
        }
        live.show(("edit_"+std::to_string(n)).c_str());
        idle.show(("same_"+std::to_string(n)).c_str());
    }
    Tape t;Session tmp;
    mock(t,tmp,5.2);
    scope::Motion mv;mv.update(t,0,false);
    auto u=mv.at(0,5.2,true,false);
    auto d=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:scope::w*2 height:scope::h*2 mipmapped:NO];
    d.storageMode=MTLStorageModePrivate;d.usage=MTLTextureUsageRenderTarget;
    auto tex=[scope::gpu newTextureWithDescriptor:d];
    Samples gpu,submit;
    for(int i=0;i<220;i++)@autoreleasepool{
        u.time+=1.f/120.f;
        auto start=Samples::now();auto cmd=scope::encode(u,tex,nil);
        if(i>=20)submit.take(start);
        [cmd waitUntilCompleted];
        if(cmd.status!=MTLCommandBufferStatusCompleted)return 46;
        if(i>=20&&cmd.GPUEndTime>=cmd.GPUStartTime)gpu.ms.push_back(1000*(cmd.GPUEndTime-cmd.GPUStartTime));
    }
    submit.show("metal_submit");gpu.show("metal_gpu");
    Samples blocks;
    Tape source;source.reset(48000);
    std::array<float,4800> signal;
    for(int i=0;i<4800;i++)signal[i]=std::sin(i*.032f)*.002;
    for(int n=1;n<=1500;n++){
        double start=Samples::now();
        source.feed(signal,[](auto,bool){});
        mv.update(source,n*.1,true);
        blocks.take(start);
    }
    blocks.show("audio_100ms_envelope");
    discardTake();
    return 0;
}
}
