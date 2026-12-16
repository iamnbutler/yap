#include <atomic>
static std::atomic<unsigned> paintID;
static void identify(float *marks){
    unsigned token=paintID;
    for(int k=0;k<8;++k)for(int delta=-2;delta<=2;delta++)
        marks[62+8*k+delta]=float((token>>k)&1);
}
#define YAP_SCOPE_STAMP identify
#define main hostEntrypoint
#include "main.mm"
#undef main
#import <ScreenCaptureKit/ScreenCaptureKit.h>
#import <mach/mach_time.h>
struct Shot {
    double time;
    bool body,led,wave,shell;
    unsigned token;
};
static std::vector<Shot> observed;
static dispatch_queue_t streamQ;
@interface WindowProbe:NSObject<SCStreamOutput>
@end
@implementation WindowProbe
-(void)stream:(SCStream *)stream didOutputSampleBuffer:(CMSampleBufferRef)buffer ofType:(SCStreamOutputType)type{
    if(type!=SCStreamOutputTypeScreen||!CMSampleBufferIsValid(buffer))return;
    NSArray *frames=(__bridge NSArray*)CMSampleBufferGetSampleAttachmentsArray(buffer,false);
    NSDictionary *meta=frames.firstObject;
    if(!meta||!meta[SCStreamFrameInfoDisplayTime]||[meta[SCStreamFrameInfoStatus] integerValue]!=SCFrameStatusComplete)return;
    mach_timebase_info_data_t ticks;mach_timebase_info(&ticks);
    double t=[meta[SCStreamFrameInfoDisplayTime] unsignedLongLongValue]*(1e-9*ticks.numer/ticks.denom);
    auto b=CMSampleBufferGetImageBuffer(buffer);
    if(!b||CVPixelBufferGetWidth(b)!=frameWidth*2||CVPixelBufferGetHeight(b)!=panelPoints(5)*2||
       CVPixelBufferGetPixelFormatType(b)!=kCVPixelFormatType_32BGRA||
       CVPixelBufferLockBaseAddress(b,kCVPixelBufferLock_ReadOnly)!=0)return;
    auto ptr=static_cast<unsigned char*>(CVPixelBufferGetBaseAddress(b));
    auto stride=CVPixelBufferGetBytesPerRow(b);
    auto pixel=[&](int x,int y){return ptr+y*stride+x*4;};
    auto area=pixel(800,320);
    auto light=pixel(265,55);
    bool body=area[3]>250&&area[0]<80&&area[1]<80&&area[2]<80;
    bool led=light[2]>155&&light[1]<145&&light[0]<120;
    unsigned count=0;
    for(int x=340;x<750;x+=6){
        bool lit=false;
        for(int y=112;y<132;y++){
            auto q=pixel(x,y);
            if(q[0]>122&&q[0]>q[2]+22)lit=true;
        }
        count+=lit;
    }
    unsigned stamp=0;
    for(int k=0;k<8;++k){
        auto q=pixel(int(2*(129.+(46.5+8*k)*276./175.)),187);
        if(q[2]>175&&q[1]>72&&q[1]<210&&q[0]<120)stamp|=1u<<k;
        else if(q[2]>95||q[1]>95||q[0]>115)stamp|=256;
    }
    unsigned shell=0;
    for(int x:{129,936,48,970}){
        auto q=pixel(x,x==48||x==970?430:100);
        if(q[3]>249&&q[0]+q[1]+q[2]<670)++shell;
    }
    observed.push_back({t,body,led,count>22,shell>=3,stamp});
    CVPixelBufferUnlockBaseAddress(b,kCVPixelBufferLock_ReadOnly);
}
@end
static int visible(){
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [NSApp finishLaunching];bench=testing=true;
    if(!appearance())return 1;
    panelSetup();
    auto area=panel.screen.visibleFrame;
    auto shape=NSMakeRect(NSMaxX(area)-frameWidth-20,NSMinY(area)+26,frameWidth,panelPoints(5));
    auto stage=[[NSWindow alloc]initWithContentRect:shape styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
    stage.hasShadow=NO;stage.opaque=YES;stage.level=NSStatusWindowLevel-1;
    stage.backgroundColor=NSColor.whiteColor;stage.ignoresMouseEvents=YES;
    [stage orderFrontRegardless];
    pump(.1);
    __block SCShareableContent *content=nil;
    __block bool done=false;
    [SCShareableContent getCurrentProcessShareableContentWithCompletionHandler:^(SCShareableContent *available,NSError *){
        dispatch_async(dispatch_get_main_queue(),^{content=available;done=true;});
    }];
    auto wait=^bool{
        double until=CACurrentMediaTime()+4;
        while(!done&&CACurrentMediaTime()<until)pump(.005);
        return done;
    };
    if(!wait()||!content)return 2;
    SCDisplay *monitor=nil;
    for(SCDisplay *s in content.displays)if(s.displayID==[stage.screen.deviceDescription[@"NSScreenNumber"] unsignedIntValue])monitor=s;
    SCWindow *floor=nil;
    for(SCWindow *w in content.windows)if(w.windowID==stage.windowNumber&&w.owningApplication.processID==getpid())floor=w;
    if(!monitor||!floor||floor.owningApplication.processID!=getpid())return 3;
    auto cfg=[SCStreamConfiguration new];
    cfg.sourceRect=CGRectOffset(floor.frame,-monitor.frame.origin.x,-monitor.frame.origin.y);
    cfg.width=frameWidth*2;cfg.height=panelPoints(5)*2;
    cfg.minimumFrameInterval=kCMTimeZero;cfg.showsCursor=NO;
    cfg.pixelFormat=kCVPixelFormatType_32BGRA;cfg.queueDepth=4;
    auto filter=[[SCContentFilter alloc]initWithDisplay:monitor includingApplications:@[floor.owningApplication] exceptingWindows:@[]];
    auto stream=[[SCStream alloc]initWithFilter:filter configuration:cfg delegate:nil];
    auto sink=[WindowProbe new];streamQ=dispatch_queue_create("Yap generated panel",DISPATCH_QUEUE_SERIAL);
    if(![stream addStreamOutput:sink type:SCStreamOutputTypeScreen sampleHandlerQueue:streamQ error:nil])return 4;
    done=false;
    __block bool ok=false;
    [stream startCaptureWithCompletionHandler:^(NSError *error){
        dispatch_async(dispatch_get_main_queue(),^{ok=error==nil;done=true;});
    }];
    if(!wait()||!ok)return 5;
    pump(.3);
    profile::Samples caseOn,recOn,waveOn,hidden,metal;
    struct WindowTimes{double start,close,metal;};
    std::vector<WindowTimes> calls;
    bool stale=getenv("YAP_STALE_FRAME")!=nullptr;
    bool split=getenv("YAP_TEST_SPLIT")!=nullptr,again=getenv("YAP_TEST_RETURN")!=nullptr;
    bool finishPaths=getenv("YAP_TEST_DISMISS")||again;
    for(int i=-1;i<(stale||split||again?2:12);i++)@autoreleasepool{
        unsigned token=unsigned(31+i*11);
        if(!stale||i<0)paintID=token;
        triggerAt=CACurrentMediaTime();stampFrame=true;shownAt=0;
        if(!engine.start(48000))return 6;
        mode=Rec;place();syncEditor();
        centerX=NSMidX(shape);topEdge=NSMaxY(shape);
        resizeDeck(0);panel.ignoresMouseEvents=YES;
        casing.hidden=split&&i>=0;
        [panel orderFrontRegardless];
        startClock();
        if(stale&&i>=0){pump(.08);paintID=token;}
        if(split&&i>=0){pump(.08);casing.hidden=NO;}
        pump(.263+.003*i);
        int route=finishPaths&&i>=0?i%4:-1;
        auto t=engine.session.gate.token;
        if(route==0){
            last=nil;
            if(engine.session.voice(0)!=0)return 10;
        }
        double stop=CACurrentMediaTime();
        calls.push_back({triggerAt,stop,shownAt});
        if(route==0||route==1){
            if(!testing||fixturePID||external||mic||target||panel.keyWindow)return 11;
            bench=false;finish();bench=true;
            if(target||rememberedWindow||rememberedField)return 12;
            pump(i==8?.534:.077);
            if(route==0){
                if(!engine.session.hear(t,0,"Check the blue folder.","",true))return 13;
                changed();
                if(mode!=Hold||![last isEqual:@"Check the blue folder."])return 14;
            }else if(mode!=Trouble)return 15;
        }else if(route==2){
            engine.session.edit("Check the blue folder.",0);
            finishing=t;engine.seal();
            [panel orderOut:nil];stopClock();pump(.077);
            if(!engine.session.issue())return 19;
            settle(Done);
        }else if(route==3)discardTake();
        else{[panel orderOut:nil];discardTake();}
        if(again&&i>=0){
            pump(i?.555:.055);[panel orderFrontRegardless];pump(.096);[panel orderOut:nil];
        }
        pump(route<0?.197+.005*(i%3):i>=8?2.08:.716);
        if(route>=0&&(panel.visible||stopping||finishing))return 16;
    }
    done=false;
    [stream stopCaptureWithCompletionHandler:^(NSError *){
        dispatch_async(dispatch_get_main_queue(),^{done=true;});
    }];
    if(!wait())return 7;
    dispatch_sync(streamQ,^{});
    [stage orderOut:nil];
    printf("observations=%zu\n",observed.size());
    unsigned missed=0,late=0,partial=0,splitTrials=0,returns=0;
    for(size_t i=0;i<calls.size();i++){
        auto [start,stop,stamp]=calls[i];
        double end=i+1<calls.size()?calls[i+1].start:CACurrentMediaTime();
        double body=0,led=0,wave=0,gone=0;
        bool resurfaced=false;
        auto before=partial;
        unsigned firstMark=0,wrong=0,expected=20+11*unsigned(i);
        double fresh=0;
        for(auto f:observed)if(f.time>=start&&f.time<end){
            bool visible=f.body||f.led||f.wave||f.shell;
            if(visible&&!(f.body&&f.led&&f.wave&&f.shell))++partial;
            if(f.time<stop){
                if(f.body){
                    if(!body){body=f.time;firstMark=f.token;}
                    if(f.token!=expected)++wrong;
                    else if(!fresh)fresh=f.time;
                }
                if(!led&&f.led)led=f.time;
                if(!wave&&f.wave)wave=f.time;
            }else{
                if(!gone&&!visible)gone=f.time;
                if(gone&&visible)resurfaced=true;
            }
        }
        auto gap=[](double t,double t0){return t?(t-t0)*1e3:-1;};
        printf("trial=%zd case=%.2f rec=%.2f wave=%.2f first_present=%.2f gone=%.2f returned=%d\n",i,gap(body,start),gap(led,start),gap(wave,start),gap(stamp,start),gap(gone,stop),resurfaced);
        printf("surface=%zu expected=%u observed=%u wrong=%u fresh=%.3f ms\n",i,expected,firstMark,wrong,gap(fresh,start));
        if(resurfaced)++returns;
        if(before!=partial)++splitTrials;
        if(!body||!led||!wave||!stamp||!gone||!fresh){++missed;continue;}
        if(wrong||firstMark!=expected||fresh!=body)++late;
        if(i){
            caseOn.ms.push_back(gap(body,start));recOn.ms.push_back(gap(led,start));waveOn.ms.push_back(gap(wave,start));hidden.ms.push_back(gap(gone,stop));metal.ms.push_back(gap(stamp,start));
        }
    }
    caseOn.show("case");recOn.show("rec");waveOn.show("wave");metal.show("metal");hidden.show("gone");
    printf("windows=%zu stale=%u gaps=%u\n",calls.size(),late,missed);
    printf("partial=%u returned=%u finishPaths=%d\n",partial,returns,finishPaths);
    if((stale&&late!=2)||(split&&splitTrials!=2)||(again&&returns!=2))return 20;
    if(missed)return 8;
    if(returns)return partial||late?20:18;
    if(partial)return late?20:17;
    return late?9:0;
}
int main(){@autoreleasepool{return visible();}}
