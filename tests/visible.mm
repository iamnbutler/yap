#include <atomic>
#import <Metal/Metal.h>
struct Mark {
    unsigned take;
    std::atomic<double> time;
};
static Mark marks[4096];
static std::atomic<unsigned> paintID,submissions;
static thread_local unsigned drawing;
static unsigned salt,frozenAt;
static bool damage;
static void tagDrawable(id<MTLDrawable> drawable){
    unsigned n=++submissions;
    if(n>=4096)abort();
    marks[n].take=paintID;
    drawing=n;
    [drawable addPresentedHandler:^(id<MTLDrawable> d){marks[n].time=d.presentedTime;}];
}
static unsigned stampFor(unsigned frame){
    unsigned c=frame;
    for(int i=0;i<12;++i)c=(c<<1)^((c&2048)?0x180f:0);
    return ((c^salt)<<12)|frame;
}
static unsigned decode(unsigned bits){
    if(bits>>24)return 0;
    unsigned r=((bits&4095)<<12)|((bits>>12)^salt);
    for(unsigned i=24;i>12;--i)if((r>>(i-1))&1)r^=0x180fu<<(i-13);
    return r?0:bits&4095;
}
static void identify(float *out){
    unsigned token=stampFor(frozenAt?frozenAt:drawing);
    if(damage&&drawing%5==3)token^=64;
    for(int k=0;k<24;++k)for(int delta=-2;delta<=2;delta++)
        out[23+7*k+delta]=float((token>>k)&1);
    drawing=0;
}
#define YAP_OBSERVE_DRAWABLE tagDrawable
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
static unsigned foundShade,missShade,orphan;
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
    if(!b||CVPixelBufferGetWidth(b)!=frameWidth*2+128||CVPixelBufferGetHeight(b)!=panelPoints(5)*2+128||
       CVPixelBufferGetPixelFormatType(b)!=kCVPixelFormatType_32BGRA||
       CVPixelBufferLockBaseAddress(b,kCVPixelBufferLock_ReadOnly)!=0)return;
    auto ptr=static_cast<unsigned char*>(CVPixelBufferGetBaseAddress(b));
    auto stride=CVPixelBufferGetBytesPerRow(b);
    auto pixel=[&](int x,int y){return ptr+(y+64)*stride+(x+64)*4;};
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
    for(int k=0;k<24;++k){
        auto q=pixel(int(2*(129.+(7.5+7*k)*276./175.)),187);
        if(q[2]>175&&q[1]>72&&q[1]<210&&q[0]<120)stamp|=1u<<k;
        else if(q[2]>95||q[1]>95||q[0]>115)stamp|=1u<<24;
    }
    unsigned shell=0;
    for(int x:{129,936,48,970}){
        auto q=pixel(x,x==48||x==970?430:100);
        if(q[3]>249&&q[0]+q[1]+q[2]<670)++shell;
    }
    auto sample=pixel(504,467);
    bool edge=sample[3]>239&&sample[0]<243&&sample[1]<243&&sample[2]<243;
    if(body&&edge)++foundShade;
    if(body&&!edge)++missShade;
    if(!body&&edge)++orphan;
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
    auto shape=NSMakeRect(NSMaxX(area)-frameWidth-60,NSMinY(area)+60,frameWidth,panelPoints(5));
    auto stage=[[NSWindow alloc]initWithContentRect:NSInsetRect(shape,-32,-32) styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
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
    cfg.width=frameWidth*2+128;cfg.height=panelPoints(5)*2+128;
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
    struct WindowTimes{double start,close,metal;unsigned first,last;};
    salt=arc4random_uniform(4094)+1;
    for(unsigned n=1;n<4096;n++){
        if(decode(stampFor(n))!=n)return 21;
        for(int i=0;i<24;i++)if(decode(stampFor(n)^(1u<<i)))return 21;
    }
    bool freeze=getenv("YAP_TEST_FREEZE")!=nullptr;
    damage=getenv("YAP_TEST_DAMAGE")!=nullptr;
    std::vector<WindowTimes> calls;
    bool stale=getenv("YAP_STALE_FRAME")!=nullptr;
    bool split=getenv("YAP_TEST_SPLIT")!=nullptr,again=getenv("YAP_TEST_RETURN")!=nullptr;
    bool early=getenv("YAP_TEST_UNDER_PREFIX")!=nullptr,missing=getenv("YAP_TEST_UNDER_MISS")!=nullptr;
    bool finishPaths=getenv("YAP_TEST_DISMISS")||again;
    for(int i=-1;i<(stale||split||again||freeze||damage||early||missing?2:12);i++)@autoreleasepool{
        unsigned token=unsigned(31+i*11);
        if(!stale||i<0)paintID=token;
        triggerAt=CACurrentMediaTime();stampFrame=true;shownAt=0;
        if(!engine.start(48000))return 6;
        mode=Rec;place();syncEditor();
        centerX=NSMidX(shape);topEdge=NSMaxY(shape);
        resizeDeck(0);panel.ignoresMouseEvents=YES;
        casing.hidden=split&&i>=0;
        if(early&&i>=0){
            [panel removeChildWindow:underlay];
            [underlay orderFrontRegardless];
            pump(.08);
            [underlay orderOut:nil];
            [panel addChildWindow:underlay ordered:NSWindowBelow];
        }
        if(missing&&i>=0)underlay.contentView.layer.opacity=0;
        [panel orderFrontRegardless];
        unsigned first=submissions+1;
        frozenAt=freeze&&i>=0?first:0;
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
        calls.push_back({triggerAt,stop,shownAt,first,submissions.load()});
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
    printf("shade=%u missed=%u orphan=%u\n",foundShade,missShade,orphan);
    printf("observations=%zu\n",observed.size());
    unsigned missed=0,late=0,partial=0,splitTrials=0,returns=0;
    unsigned undecodable=0,stalled=0,matched=0,initial=0,zero=0;
    profile::Samples offset;
    for(size_t i=0;i<calls.size();i++){
        auto [start,stop,stamp,first,last]=calls[i];
        double end=i+1<calls.size()?calls[i+1].start:CACurrentMediaTime();
        double body=0,led=0,wave=0,gone=0;
        bool resurfaced=false;
        auto before=partial;
        unsigned firstMark=0,wrong=0,expected=20+11*unsigned(i);
        double fresh=0;
        unsigned prev=0,head=0,reported=0,distinct=0;
        for(unsigned j=first;j<=last;j++){
            double time=marks[j].time;
            if(time>0&&std::abs(time-stamp)<.000001){reported=j;break;}
        }
        for(auto f:observed)if(f.time>=start&&f.time<end){
            bool visible=f.body||f.led||f.wave||f.shell;
            if(visible&&!(f.body&&f.led&&f.wave&&f.shell))++partial;
            if(f.time<stop){
                if(f.body){
                    unsigned j=decode(f.token);
                    if(!body){body=f.time;head=j;firstMark=j?marks[j].take:0;}
                    if(!j||j>submissions){++undecodable;continue;}
                    if(j<first||j>last||j<prev||marks[j].take!=expected)++wrong;
                    else if(!fresh)fresh=f.time;
                    if(j!=prev)++distinct;
                    prev=j;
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
        if(head&&reported&&head>=first&&head<=last){
            ++matched;
            initial+=head==first;
            zero+=marks[head].time.load()==0;
            offset.ms.push_back(gap(stamp,body));
            printf("drawn=%u captured=%u timestamped=%u distinct=%u\n",last-first+1,head-first+1,reported-first+1,distinct);
        }
        if(distinct==1&&last>=first+5)++stalled;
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
    printf("timestamps=%u firstDraw=%u withoutTimestamp=%u invalid=%u stalled=%u\n",matched,initial,zero,undecodable,stalled);
    if(!offset.ms.empty())offset.show("metal_minus_image");
    if((freeze&&stalled!=2)||(damage&&!undecodable))return 20;
    if(stalled)return 22;
    if(undecodable)return 23;
    if(matched!=calls.size())return 24;
    if((stale&&late!=2)||(split&&splitTrials!=2)||(again&&returns!=2))return 20;
    if(missed)return 8;
    if(returns)return partial||late?20:18;
    if(partial)return late?20:17;
    if(late)return 9;
    if(orphan)return 25;
    if(missShade||!foundShade)return 26;
    return early||missing?20:0;
}
int main(){@autoreleasepool{return visible();}}
