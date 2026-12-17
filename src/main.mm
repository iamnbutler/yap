#import <AVFoundation/AVFoundation.h>
#import <Carbon/Carbon.h>
#import <ApplicationServices/ApplicationServices.h>
#include <atomic>
#include <mutex>
#include <memory>
#include "speech.h"
#include "engine.hpp"
#include "voice.hpp"
#include "cursor.hpp"
#include "option.hpp"
#include "local.hpp"
#include "deck.hpp"
using namespace yap;
using namespace deck;
static Engine engine;
static bool testing=false,bench=false,latency=false;
static bool updateExiting=false;
static double hiddenAt=0;
static NSString *spokenFixture=nil;
struct Timings {
    Token token=0;
    double start=0,order=0,display=0,mic=0,text=0,network=0,stop=0,hidden=0,final=0,handed=0;
    bool parakeet=false,held=false;
    double energy=0;
    unsigned entry=0;
    double key=0,release=0,requested=0,render=0;
    static double event(double stamp,double action){
        return stamp>0&&action>=stamp&&action-stamp<=4.?stamp:0;
    }
    void input(double open,double host,double drain){
        if(mic||!token||!(drain>=start&&start>0))return;
        mic=drain;
        if(!(open>0&&open<=drain))return;
        requested=open;
        if(host>0&&host>=key&&host>=open-.25&&host<=drain)render=host;
    }
};
static Timings takeClock,lastClock;
#include "diagnostics.hpp"
#if !YAP_DISTRIBUTION
#include "switch_test.hpp"
#endif
#include "recovery.hpp"
namespace recovery {static void result(uint64_t,NSString*);}
static std::atomic<uint64_t> frameEpoch=0;
static std::atomic<bool> stampFrame;
#if !YAP_DISTRIBUTION
static double triggerAt=0;
#endif
static double shownAt=0;
static std::atomic<double> firstUpdate=0;
static Tape demoTape;
static Session demoSession;
static int previews=0, secondPreviews=0;
static Token practice=0;
static void changed();
static void asset(bool);
static void **sampleReading(Token,int,const string&,int);
extern "C" void yap_installed(bool ok){dispatch_async(dispatch_get_main_queue(),^{asset(ok);});}
namespace follow {static void halt(bool);}
static unsigned signAge(Token t){
    if(!t||t!=takeClock.token||takeClock.stop<=0)return signLimit;
    double elapsed=(CACurrentMediaTime()-takeClock.stop)*1e6;
    return elapsed>=0&&elapsed<signLimit?unsigned(elapsed):signLimit;
}
extern "C" void yap_result(uint64_t t,int i,const char *s,const char *p,int status){
    if(i==-777){
        NSString *text=status==5?@(s):@"";
        dispatch_async(dispatch_get_main_queue(),^{recovery::result(t,text);});return;
    }
    string stable=s,tail=p;
    dispatch_async(dispatch_get_main_queue(),^{
        unsigned age=status==5||status==1?signAge(t):signLimit;
        if(status==5&&age<signLimit){
            if(unsigned wait=engine.signs(t,i,stable,age)){
                if(!takeClock.text)takeClock.text=CACurrentMediaTime();
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW,wait*NSEC_PER_USEC),dispatch_get_main_queue(),^{
                    if(!engine.waiting(t,i))return;
                    auto comparison=sampleReading(t,i,"",5);
                    if(engine.receive(t,i,"","",8,comparison)&&(!testing||spokenFixture||practice))changed();
                });
                follow::halt(false);
                return;
            }
        }
        void **comparison=(status==5||(status>0&&status<=3))?sampleReading(t,i,stable,status):nullptr;
        if(engine.receive(t,i,stable,tail,status,comparison,age)){
            if(takeClock.token==t&&!takeClock.text&&(!stable.empty()||!tail.empty()))
                takeClock.text=CACurrentMediaTime();
            if(status==1&&engine.streams.contains(i)){
                dispatch_after(dispatch_time(DISPATCH_TIME_NOW,350*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
                    if(engine.receive(t,i,"","",8)&&(!testing||spokenFixture))changed();
                });
            }
            if(testing){
                if((!status||status==9)&&(!stable.empty()||!tail.empty())){++previews;if(i==2)++secondPreviews;}
            }
            if(!testing||spokenFixture||practice)changed();
        }
    });
}
#if !YAP_DISTRIBUTION
static void pump(double seconds){
    [NSRunLoop.currentRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:seconds]];
}
static int replay(NSString *a,NSString *b,NSString *dir=nil){
    std::unique_ptr<FILE,decltype(&fclose)> raw(dir?fopen([[dir stringByAppendingPathComponent:@"deck.rgba"] fileSystemRepresentation],"wbx"):nullptr,fclose);
    if(dir&&!raw)return 51;
    int frames=0;
    scope::Motion motion;
    double start=0;
    auto frame=[&](Mode m){
        if(dir){
            motion.update(engine.tape,frames/120.,true);
            while(frames<std::lround(engine.tape.seconds()*120.))@autoreleasepool{
                double now=frames/120.;
                auto overlay=scope::image(motion.at(now,now,true,false));
                if(!overlay)abort();
                auto image=bitmap(W+78,panelHeight()+76,2,^{
                    auto gradient=[[NSGradient alloc]initWithStartingColor:ink(0x87bac7) endingColor:ink(0xfbd8b7)];
                    [gradient drawInRect:NSMakeRect(0,0,W+78,panelHeight()+76) angle:-20];
                    [NSGraphicsContext saveGraphicsState];
                    auto transform=[NSAffineTransform transform];
                    [transform translateXBy:39 yBy:40];[transform concat];
                    auto shadow=[NSShadow new];
                    shadow.shadowOffset=NSMakeSize(0,-5);shadow.shadowBlurRadius=16;
                    shadow.shadowColor=ink(0x090d15,.62);[shadow set];
                    box(9.6,.6,frameWidth-loopWidth-10.1,panelPoints(5)-1.2,22,0x12141a,.33);
                    [NSGraphicsContext restoreGraphicsState];
                    [transform concat];
                    draw(engine.tape,engine.session,m,nil,NSMakeRange(NSNotFound,0),panelHeight(),false,false,overlay);
                });
                if(image.bytesPerRow!=image.pixelsWide*4||fwrite(image.bitmapData,image.bytesPerRow,image.pixelsHigh,raw.get())!=size_t(image.pixelsHigh))abort();
                ++frames;
            }
        }
        pump(std::max(.001,start+engine.tape.seconds()-CFAbsoluteTimeGetCurrent()));
    };
    testing=true;
    diagnostics::Fixture fixture;
    Timings clock;
    for(auto path:{a,b}){
        NSError *err=nil;
        auto f=[[AVAudioFile alloc]initForReading:[NSURL fileURLWithPath:path] error:&err];
        if(!f||f.length<=0)return 4;
        auto pcm=[[AVAudioPCMBuffer alloc]initWithPCMFormat:f.processingFormat frameCapacity:(AVAudioFrameCount)f.length];
        if(![f readIntoBuffer:pcm error:&err])return 5;
        double rate=f.processingFormat.sampleRate;
        if(path==a){engine.start(rate);
            clock={engine.session.gate.token,CACurrentMediaTime()};
            diagnostics::current=diagnostics::begin(clock.start,false,0,3);
            diagnostics::attach(clock.token);start=CFAbsoluteTimeGetCurrent();}
        else if(rate!=engine.tape.hz)return 6;
        for(unsigned k=0;k<pcm.frameLength;){
            unsigned n=std::min<unsigned>(pcm.frameLength-k,unsigned(rate*.04));
            if(!clock.mic)clock.mic=CACurrentMediaTime();
            engine.feed({pcm.floatChannelData[0]+k,n});k+=n;
            frame(engine.tape.typing?Typing:Rec);
        }
        if(path==a){
            string literal="Src/Hello.cpp";
            if(dir){
                for(size_t j=0;j<literal.size()*3+12;j++){
                    if(j%3==0 && j/3<literal.size())engine.typed(literal.substr(0,j/3+1));
                    engine.feed(std::vector<float>(int(rate*.04)));
                    frame(Typing);
                }
            }else{
                engine.typed("Src/He");diagnostics::edit(engine);
                engine.feed(switches(rate,75,168));
                if(!engine.tape.typing||engine.tape.restarts)return 211;
                engine.typed(literal);diagnostics::edit(engine);
                engine.feed(std::vector<float>(rate*.24));
                frame(Typing);
            }
        }
    }
    auto &s=engine.session;
    printf("Previews before finish: %d\n",previews);
    int live=previews>secondPreviews && secondPreviews>0;
    clock.stop=CACurrentMediaTime();
    engine.seal();
    double begin=CFAbsoluteTimeGetCurrent();
    while(s.gate.phase==Drain&&CFAbsoluteTimeGetCurrent()-begin<15)pump(.01);
    string out=s.output();
    printf("End to final: %.0f ms\n",1000*(CFAbsoluteTimeGetCurrent()-begin));
    bool match=out=="Please open the file Src/Hello.cpp and check the spelling before we ship it.";
    if(local::ready){
        printf("Native finals %u of %u\n",engine.nativeFinals,engine.nativeOpens);
        if(engine.nativeFinals!=2||engine.nativeOpens!=2)return 14;
    }
    if(!live||s.incomplete||!match||!s.issue()||s.issue())return 1;
    clock.final=CACurrentMediaTime();
    auto speech=diagnostics::current.id;
    diagnostics::current.empty=0;
    diagnostics::record(engine,clock,Hold,false);
    if(!dir){
        using namespace diagnostics;
        flush();
        std::vector<Row> rows;
        if(!readRows(rows)||rows.size()!=1)return 212;
        auto delayed=rows.front();
        if(delayed.editCount!=2||!delayed.betweenEditHits||delayed.betweenEditRestarts||!delayed.editGateHits||delayed.restarts!=1||delayed.speechSegments!=2||delayed.typedSegments!=1||
           delayed.fullWins+delayed.quickWins!=2||delayed.peakPpm<=0)return 213;
        Engine silent;
        if(!silent.start(48000))return 214;
        Timings zero{silent.session.gate.token,CACurrentMediaTime()};
        current=diagnostics::begin(zero.start,false,zero.start,3);attach(zero.token);
        silent.feed(std::vector<float>(4800));silent.seal();silent.session.issue();
        zero.mic=zero.start;current.empty=1;current.result=Empty;record(silent,zero,Trouble,false);
        delayed.durationMs+=1;submit(delayed);flush();
        rows.clear();
        if(!readRows(rows)||rows.size()!=2||selectRow(rows,1,0)->id!=speech||rows[1].durationMs!=delayed.durationMs||
           rows.front().result!=Empty||rows.front().peakPpm||rows.front().drainedFrames!=4800)return 215;
        if(!silent.start(48000))return 216;
        zero={silent.session.gate.token,CACurrentMediaTime()};
        current=diagnostics::begin(zero.start,true,zero.start,3);attach(zero.token);
        silent.abort();current.result=Cancelled;record(silent,zero,Rec,false);
        diagnostics::begin(zero.start,true,zero.start,-1,true,false,false);
        flush();rows.clear();
        if(!readRows(rows)||rows.size()!=4||selectRow(rows,0,0)->result!=Cancelled||selectRow(rows,2,0)->id!=speech||
            selectRow(rows,0,speech)->editCount!=2)return 217;
        prefs=[[NSUserDefaults alloc]initWithSuiteName:fixture.name];
        if(cli(0,nullptr))return 228;
        printf("Generated replay: edit hits=%lld restarts=%lld speech=%lld. Empty, late update, cancellation and stable lookup passed\n",delayed.editGateHits,delayed.restarts,delayed.speechSegments);
    }
    puts("Exact final transcript and typing order passed");
    return 0;
}
#endif
static void mock(Tape &t,Session &s,double secs){
    t.reset(16000);s={};s.start();
    int i=s.voice(0);
    s.hear(s.gate.token,i,"Please open the file","",false);
    if(secs>=2.1){
        s.closeVoice();s.hear(s.gate.token,i,"Please open the file","",true);s.edit("Src/Hello.cpp",33600);
    }
    if(secs>=3.65){
        int j=s.voice(58400);
        s.hear(s.gate.token,j,"and check the spelling",secs>5.2?"before we ship it":"",false);
    }
    std::vector<float> v(160);
    for(int k=0;k<int(secs*100);k++){
        auto z=k*.01;
        auto envelope=std::pow(.51+.48*std::sin(z*24+std::cos(z*3)),1.9)*(.5+.4*std::cos(z*5));
        if((z>2.1&&z<3.65)||sin(z*8)<-.88)envelope=0;
        for(int n=0;n<160;n++)v[n]=envelope*(.45*sin(n*.102+k*.8)+.2*sin(n*.4));
        t.feed(v,[](auto,bool){});
        if(z>=2.1&&z<3.65)t.bars[(t.bins-1)%Tape::capacity].typed=true;
    }
}
#if !YAP_DISTRIBUTION
static int shots(NSString *dir){
    for(Mode m:{Rec,Typing,Trouble}){
        double seconds=m==Rec?1.72:m==Typing?2.67:5.8;
        mock(engine.tape,engine.session,seconds);
        NSString *name=m==Rec?@"recording":m==Typing?@"typing":@"error";
        png([dir stringByAppendingFormat:@"/%@.png",name],frameWidth,panelPoints(5),2,^{
            draw(engine.tape,engine.session,m,m==Trouble?@"Microphone unavailable":nil);
        });
    }
    mock(engine.tape,engine.session,5.8);
    png([dir stringByAppendingPathComponent:@"mixed.png"],frameWidth,panelPoints(5),2,^{
        draw(engine.tape,engine.session,Rec);
    });
    return 0;
}
#endif
static Mode mode=Rec;
static NSString *message=nil,*last=nil;
static NSPanel *panel;
static NSTimer *timer;
static AVAudioEngine *audio;
static NSRunningApplication *target;
static pid_t fixturePID=0;
static Token finishing=0;
static Cursor cursor{};
static NSString *payload,*rendered;
static NSRunningApplication *external;
static NSString *notice;
static NSImage *deckIcon;
static unsigned revealed=0;
static NSStatusItem *item;
static NSMenuItem *timeItem,*modelItem,*cloudItem,*stateItem,*toggleItem,*copyItem,*accessItem;
static OptionTap gesture{};
static id localMonitor,externalMonitor;
static NSScrollView *scroll;
static NSView *scopeView;
static CAMetalLayer *surface;
static CAMetalDisplayLink *display;
static id activity;
static scope::Motion motion;
static std::atomic_bool reduceMotion;
static std::mutex motionLock;
static NSThread *renderThread;
static void signal(const Tape &t,double now){
    std::lock_guard lock(motionLock);
    motion.update(t,now,true);
}
static double lastPhase=0;
static std::atomic_bool measure;
static std::vector<std::pair<double,float>> frames;
static unsigned submits=0;

static NSString *editorSource=@"";
static bool syncing=false,dragging=false,manual=false;
static double topEdge,centerX,baseWidth;
static unsigned lineCount=rows(0);
static bool demo=false,stopping=false,opening=false,requesting=false;
static double began=0,lastAudio=0;
static unsigned viewID=0;
static id rememberedWindow,rememberedField,preparedWindow,preparedField;
static uint64_t preparation;
static void discardTake();
static bool studyActive();
static bool studyBlocked();
static void beganReading(Token);
static void finishedReading(Token,NSString *);
static void cancelReading(NSString *);
static void toggle();
static void finish(double release=0);
static void syncEditor(bool user=false);
static void textChange(NSString *);
static bool drainInput();
static void finishedCloud(Token,unsigned,const string&);
static void remainingCloud(NSURLSessionWebSocketTask*,NSURLSessionWebSocketMessage*,NSError*);
#include "follow.hpp"
static bool live(){
    return !demo && engine.session.gate.phase==Live && !stopping;
}
struct AuthoredChange{
    Token take=0;
    NSString *source=nil,*literal=nil;
    NSRange range={NSNotFound,0};
    bool marked=false;
};
static AuthoredChange authored;
static unsigned marking=0;
static void rememberEdit(NSTextView *view,NSRange range,NSString *literal,bool marked){
    if(syncing||!live()||![view.string isEqual:editorSource]||range.location>editorSource.length||
       range.length>editorSource.length-range.location||(!marked&&!literal))return;
    authored={engine.session.gate.token,editorSource,[literal copy],range,marked};
}
@interface EditRecorder : NSObject<NSTextViewDelegate>
@end
static EditRecorder *recorder;
@implementation EditRecorder
-(BOOL)textView:(NSTextView*)view shouldChangeTextInRange:(NSRange)range replacementString:(NSString*)text{
    if(!view.hasMarkedText&&!marking&&!authored.marked){
        authored={};
        rememberEdit(view,range,text,false);
    }
    return YES;
}
@end
@interface Writer : NSTextView
@end
static Writer *writer;
@implementation Writer
-(BOOL)shouldDrawInsertionPoint{return self.string.length>0&&[super shouldDrawInsertionPoint];}
-(BOOL)acceptsFirstMouse:(NSEvent*)event {return YES;}
-(BOOL)needsPanelToBecomeKey{return YES;}
-(void)mouseDown:(NSEvent*)event {
    if(!live())return;
    dragging=true;
    [panel makeKeyWindow];[panel makeFirstResponder:self];
    [super mouseDown:event];
    dragging=false;
    if(NSMaxRange(self.selectedRange)==self.string.length&&!self.selectedRange.length)manual=false;
    syncEditor();
}
-(void)setMarkedText:(id)value selectedRange:(NSRange)selection replacementRange:(NSRange)range{
    if(!self.hasMarkedText&&!marking){
        authored={};
        rememberEdit(self,range.location==NSNotFound?self.selectedRange:range,nil,true);
    }
    ++marking;
    [super setMarkedText:value selectedRange:selection replacementRange:range];
    --marking;
}
-(void)didChangeText {
    [super didChangeText];
    if(!syncing&&!marking&&!self.hasMarkedText)textChange(self.string);
}
-(void)unmarkText {
    ++marking;
    [super unmarkText];
    --marking;
    if(!syncing&&!marking&&!self.hasMarkedText)textChange(self.string);
}
-(void)insertNewline:(id)sender {finish();}
-(void)insertTab:(id)sender {[self insertText:@"    " replacementRange:NSMakeRange(NSNotFound,0)];}
-(void)cancelOperation:(id)sender {discardTake();}
-(BOOL)performKeyEquivalent:(NSEvent*)ev {
    if((ev.modifierFlags & NSEventModifierFlagDeviceIndependentFlagsMask)==NSEventModifierFlagCommand){
        NSString *key=ev.charactersIgnoringModifiers;
        if([key isEqual:@"v"]){[self pasteAsPlainText:nil];return YES;}
        if([key isEqual:@"a"]){[self selectAll:nil];return YES;}
        if([key isEqual:@"z"]){[self.undoManager undo];return YES;}
        if([key isEqual:@"c"]){[self copy:nil];return YES;}
        if([key isEqual:@"x"]){[self cut:nil];return YES;}
    }
    return [super performKeyEquivalent:ev];
}
@end
static void clearWriter(){
    authored={};
    syncing=true;
    writer.string=@"";editorSource=@"";manual=false;
    [writer.undoManager removeAllActions];
    syncing=false;
}
@interface DeckRoot : NSView
@end
@implementation DeckRoot
-(BOOL)isFlipped {return YES;}
@end
static NSPanel *underlay;
static constexpr int shadeScale=1,halo=32;
static NSBitmapImageRep *silhouette(NSBitmapImageRep *input,CGFloat h){
    NSBitmapImageRep *im=bitmap(frameWidth,h,1,^{
        NSGraphicsContext.currentContext.imageInterpolation=NSImageInterpolationHigh;
        [input drawInRect:NSMakeRect(0,0,frameWidth,h) fromRect:NSZeroRect operation:NSCompositingOperationCopy fraction:1 respectFlipped:YES hints:nil];
    });
    auto b=bitmap(frameWidth+2*halo,h+2*halo,shadeScale,^{
        auto shadow=[NSShadow new];
        shadow.shadowOffset=NSMakeSize(0,-4);
        shadow.shadowBlurRadius=16;
        shadow.shadowColor=[NSColor colorWithSRGBRed:0 green:0 blue:0 alpha:.30];
        [shadow set];
        [im drawInRect:NSMakeRect(halo,halo,frameWidth,h) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
    });
    constexpr int pad=halo*shadeScale;
    int w=im.pixelsWide,hp=im.pixelsHigh;
    if(w+2*pad!=b.pixelsWide||hp+2*pad!=b.pixelsHigh||im.bitsPerPixel!=32||b.bitsPerPixel!=32||!im.bitmapData||!b.bitmapData)return nil;
    auto base=im.bitmapData,buf=b.bitmapData;
    auto rowWidth=im.bytesPerRow,outWidth=b.bytesPerRow;
    for(int y=-pad;y<hp+pad;++y){
        auto row=buf+(y+pad)*outWidth;
        for(int x=-pad;x<w+pad;++x){
            auto dst=row+(x+pad)*4;
            int a=unsigned(x)<unsigned(w)&&unsigned(y)<unsigned(hp)?base[y*rowWidth+x*4+3]:0;
            int density=a>=180?0:std::clamp(((int(dst[3])-a)*255+(255-a)/2)/(255-a),0,255)*(180-a)/180;
            dst[0]=dst[1]=dst[2]=0;
            dst[3]=density;
        }
    }
    return b;
}
@interface CasePlate:NSView
-(void)refresh;
@end
@implementation CasePlate
-(void)viewDidChangeEffectiveAppearance{[super viewDidChangeEffectiveAppearance];[self refresh];}
-(void)refresh{
    double h=NSHeight(self.bounds);
    if(h!=panelHeight(5)&&h!=panelHeight(6))return;
    auto match=[self.effectiveAppearance bestMatchFromAppearancesWithNames:@[NSAppearanceNameAqua,NSAppearanceNameDarkAqua]];
    bool dark=[match isEqual:NSAppearanceNameDarkAqua];
    bool solid=NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceTransparency;
    static NSBitmapImageRep *plates[2],*shades[2];
    static unsigned mode[2];
    unsigned i=h==restHeight?0:1,key=dark+solid*2;
    if(!plates[i]||mode[i]!=key){
        plates[i]=frost(bitmap(frameWidth,h,2,^{
            baseTint(h,dark,solid);
            housing(h);
        }),dark,solid);
        shades[i]=silhouette(plates[i],h);
        mode[i]=key;
    }
    self.layer.contents=(__bridge id)plates[i].CGImage;
    underlay.contentView.layer.contents=(__bridge id)shades[i].CGImage;
}
@end
static NSView *face,*cover;
static CasePlate *casing;
static void follow::indicator(){
    if(!testing)[face setNeedsDisplayInRect:NSMakeRect(186,17,17,21)];
}
static void cloudMark(bool ready){
    auto path=[NSBezierPath bezierPath];
    [path moveToPoint:NSMakePoint(190.5,31.2)];
    auto arc=[&](CGFloat x,CGFloat y,CGFloat ax,CGFloat ay,CGFloat bx,CGFloat by){
        [path curveToPoint:NSMakePoint(x,y) controlPoint1:NSMakePoint(ax,ay) controlPoint2:NSMakePoint(bx,by)];
    };
    arc(190.6,25.7,186.5,31.2,186.3,26.1);
    arc(198.6,26.5,191.2,21.2,198.6,21.4);
    arc(198.3,31.2,201.8,26.5,201.8,31.2);
    [path closePath];
    path.lineWidth=1.05;
    [ink(ready?0xe3e3df:0x989994) setStroke];
    [path stroke];
}
@interface CoverGlass : NSView
@end
@implementation CoverGlass
-(BOOL)isFlipped{return YES;}
-(NSView *)hitTest:(NSPoint)p{return nil;}
-(void)drawRect:(NSRect)dirty {optics::plate(W,NSHeight(self.bounds),true);}
@end
@interface DeckView : NSView
@end
@implementation DeckView
-(BOOL)isFlipped {return YES;}
-(void)drawRect:(NSRect)dirty {
    draw(demo?demoTape:engine.tape,demo?demoSession:engine.session,mode,message,NSMakeRange(NSNotFound,0),self.bounds.size.height,YES,editorSource.length==0,nil,true,NSContainsRect(NSMakeRect(204,4,118,38),dirty));
    if(live()&&follow::link.socket&&NSIntersectsRect(dirty,NSMakeRect(186,17,17,21)))cloudMark(follow::link.ready);
}
@end
@interface DeckPanel : NSPanel
@end
@implementation DeckPanel
-(BOOL)canBecomeKeyWindow{return live()&&!bench;}
-(void)orderFrontRegardless{++revealed;[super orderFrontRegardless];}
@end
static void configureSurface(){
    if(!surface)return;
    CGFloat scale=panel.backingScaleFactor*baseWidth/frameWidth;
    CGSize size=CGSizeMake(round(scope::w*scale),round(scope::h*scale));
    if(!CGSizeEqualToSize(surface.drawableSize,size)){
        surface.contentsScale=panel.backingScaleFactor;
        surface.drawableSize=size;
    }
    float hz=panel.screen.maximumFramesPerSecond?:60;
    if(display)display.preferredFrameRateRange=CAFrameRateRangeMake(hz,hz,hz);
}
static void trackFrame(id<CAMetalDrawable> d){
#ifdef YAP_OBSERVE_DRAWABLE
    YAP_OBSERVE_DRAWABLE(d);
#endif
    if(stampFrame){
        auto epoch=frameEpoch.load();
        [d addPresentedHandler:^(id<MTLDrawable> dr){
            double stamp=dr.presentedTime;
            if(stamp>0&&stampFrame&&epoch==frameEpoch)dispatch_async(dispatch_get_main_queue(),^{
                if(epoch!=frameEpoch||!stampFrame.exchange(false))return;
                shownAt=stamp;
                if(takeClock.token&&stamp>=takeClock.start)takeClock.display=stamp;
            });
        }];
    }
}
@interface ScopeDriver : NSObject<CAMetalDisplayLinkDelegate>
@end
static ScopeDriver *driver;
@implementation ScopeDriver
-(void)runClock:(CAMetalDisplayLink *)link{
    @autoreleasepool{
        auto loop=NSRunLoop.currentRunLoop;
        auto port=[NSMachPort port];
        [loop addPort:port forMode:NSDefaultRunLoopMode];
        [link addToRunLoop:loop forMode:NSDefaultRunLoopMode];
        CFRunLoopRun();
        [port invalidate];
    }
}
-(void)endClock:(CAMetalDisplayLink *)link{
    [link invalidate];
    CFRunLoopStop(CFRunLoopGetCurrent());
}
-(void)metalDisplayLink:(CAMetalDisplayLink *)link needsUpdate:(CAMetalDisplayLinkUpdate *)update{
    @autoreleasepool{
    auto d=update.drawable;
    double when=update.targetPresentationTimestamp;
    if(when<=0)when=CACurrentMediaTime();
    lastPhase=std::max(lastPhase,when-began);
    scope::Uniforms u;
    {
        std::lock_guard lock(motionLock);
        u=motion.at(when,lastPhase,true,reduceMotion);
    }
    if(bench&&!firstUpdate)firstUpdate=CACurrentMediaTime();
    trackFrame(d);
    if(measure){
        ++submits;
        float phase=u.time;
        [d addPresentedHandler:^(id<MTLDrawable> dr){
            auto ts=dr.presentedTime;
            dispatch_async(dispatch_get_main_queue(),^{frames.emplace_back(ts,phase);});
        }];
    }
    auto commands=scope::encode(u,d.texture,nil);
    [commands waitUntilCompleted];
    if(commands.status==MTLCommandBufferStatusCompleted)[d present];
    }
}
@end
static void stopClock(){
    [timer invalidate];timer=nil;
    if(display){
        [driver performSelector:@selector(endClock:) onThread:renderThread withObject:display waitUntilDone:YES];
        display=nil;renderThread=nil;
    }
    if(activity){[NSProcessInfo.processInfo endActivity:activity];activity=nil;}
}
static void startClock(){
    stopClock();
    lastPhase=0;motion={};began=CACurrentMediaTime();
    reduceMotion=NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
    activity=[NSProcessInfo.processInfo beginActivityWithOptions:NSActivityUserInitiated|NSActivityLatencyCritical reason:@"Updating the live tape deck"];
    if(!surface)return;
    [panel displayIfNeeded];
    surface.presentsWithTransaction=YES;
    auto initial=surface.nextDrawable;
    if(initial){
        trackFrame(initial);
        auto u=motion.at(began,0,true,reduceMotion);
        auto first=scope::encode(u,initial.texture,nil);
        [first waitUntilScheduled];
        if(first&&first.status!=MTLCommandBufferStatusError)[initial present];
    }
    [CATransaction flush];
    surface.presentsWithTransaction=NO;
    display=[[CAMetalDisplayLink alloc]initWithMetalLayer:surface];
    display.delegate=driver;
    display.preferredFrameLatency=2;
    configureSurface();
    renderThread=[[NSThread alloc]initWithTarget:driver selector:@selector(runClock:) object:display];
    renderThread.qualityOfService=NSQualityOfServiceUserInteractive;
    renderThread.name=@"Yap Metal";
    [renderThread start];
}
static void paint(){
    static int prior=-1;
    static bool blank=false;
    bool empty=!editorSource.length;
    if(!display||prior!=mode||blank!=empty||message||demo){
        [face setNeedsDisplay:YES];prior=mode;blank=empty;
    }
    if(!surface||!panel.visible)return;
    auto &t=demo?demoTape:engine.tape;
    if(display){
        signal(t,CACurrentMediaTime());
        return;
    }
    auto d=surface.nextDrawable;
    if(!d)return;
    scope::Motion snapshot;
    snapshot.update(t,0,false);
    auto u=snapshot.at(0,std::max(lastPhase,t.seconds()),demo||live(),NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion);
    scope::encode(u,d.texture,d);
}
static void resizeDeck(unsigned lines){
    lineCount=rows(lines);
    CGFloat height=panelHeight(lines);
    double h=round(baseWidth*panelPoints(lines)/frameWidth);
    NSRect next=NSMakeRect(round(centerX-baseWidth/2),topEdge-h,baseWidth,h);
    if(!NSEqualRects(next,panel.frame)){
        [panel setFrame:next display:NO];
        panel.contentView.bounds=NSMakeRect(0,0,frameWidth,panelPoints(lines));
        [face setNeedsDisplay:YES];
        auto extent=round(baseWidth*halo/frameWidth);
        [underlay setFrame:NSInsetRect(next,-extent,-extent) display:NO];
    }
    face.frame=NSMakeRect(0,0,W,height);
    if(!NSEqualRects(casing.frame,panel.contentView.bounds)){
        [CATransaction begin];[CATransaction setDisableActions:YES];
        casing.frame=panel.contentView.bounds;
        [casing refresh];
        [CATransaction commit];
    }
    if(!NSEqualRects(cover.frame,face.frame)){
        cover.frame=face.frame;
        [cover setNeedsDisplay:YES];
    }
    scroll.frame=NSMakeRect(editorX(),editorY(),editorWidth(),lineCount*lineStep);
    writer.maxSize=NSMakeSize(editorWidth(),CGFLOAT_MAX);
    if(NSWidth(writer.frame)!=editorWidth())[writer setFrameSize:NSMakeSize(editorWidth(),NSHeight(writer.frame))];
}
static void place() {
    auto screen=NSScreen.mainScreen;
    for(NSScreen *s in NSScreen.screens)if(NSPointInRect(NSEvent.mouseLocation,s.frame)){screen=s;break;}
    NSRect area=screen.visibleFrame;
    baseWidth=std::min(double(caseWidth()),area.size.width-4);
    centerX=std::min(NSMidX(area)+loopWidth*.5,NSMaxX(area)-baseWidth*.5);
    topEdge=std::max(NSMinY(area)+2+panelPoints(6),round(NSMaxY(area)-.122*area.size.height)-40);
    resizeDeck(0);configureSurface();
}
static size_t bytes(NSString *s,NSUInteger index){
    return [[s substringToIndex:std::min(index,s.length)] lengthOfBytesUsingEncoding:NSUTF8StringEncoding];
}
static NSUInteger units(const string &s,size_t n){
    return ns(s.substr(0,scalarStart(s,n))).length;
}
static void syncEditor(bool user){
    if(!panel||finishing||syncing||dragging||writer.hasMarkedText)return;
    bool atTail=false;
    auto text=transcript(demo?demoSession:engine.session,mode,&atTail);
    if(!atTail)manual=false;
    auto fresh=text.string;
    auto old=writer.string;
    auto sel=writer.selectedRange;
    bool follow=!sel.length && NSMaxRange(sel)==old.length;
    NSClipView *clip=scroll.contentView;
    auto origin=clip.bounds.origin;
    bool atBottom=NSMaxY(clip.bounds)>=NSHeight(writer.frame)-2;
    syncing=true;
    if(![old isEqual:fresh]){
        if(follow)sel=NSMakeRange(fresh.length,0);
        else{
            Revision pos{utf(old),bytes(old,sel.location),bytes(old,NSMaxRange(sel)),{}};
            auto now=utf(fresh);auto [l,r]=pos.range(now);
            sel=NSMakeRange(units(now,l),units(now,r)-units(now,l));
        }
        if(!user)[writer.undoManager removeAllActions];
    }
    if(![writer.textStorage isEqualToAttributedString:text]){
        auto storage=writer.textStorage;
        NSUInteger begin=0,limit=std::min(old.length,fresh.length);
        if(limit>64){
            begin=[old commonPrefixWithString:fresh options:NSLiteralSearch].length;
            if(begin && begin<old.length && CFStringIsSurrogateLowCharacter([old characterAtIndex:begin]))--begin;
            for(NSUInteger k=0;k<begin;){
                NSRange a,b;
                auto left=[storage attributesAtIndex:k effectiveRange:&a];
                auto right=[text attributesAtIndex:k effectiveRange:&b];
                if(![left isEqualToDictionary:right]){begin=k;break;}
                k=std::min(NSMaxRange(a),NSMaxRange(b));
            }
        }
        if(begin){
            auto tail=[text attributedSubstringFromRange:NSMakeRange(begin,fresh.length-begin)];
            [storage replaceCharactersInRange:NSMakeRange(begin,old.length-begin) withAttributedString:tail];
        }else [storage setAttributedString:text];
        [writer setSelectedRange:sel];
    }
    if(![editorSource isEqual:fresh])authored={};
    editorSource=[fresh copy];
    if(writer.editable!=live())writer.editable=live();
    if(writer.selectable!=live())writer.selectable=live();
    scroll.hidden=message!=nil||(demo&&text.length==0);
    panel.ignoresMouseEvents=bench||!live();
    auto lm=writer.layoutManager;
    [lm ensureLayoutForTextContainer:writer.textContainer];
    double needed=NSHeight([lm usedRectForTextContainer:writer.textContainer]);
    if([fresh hasSuffix:@"\n"])needed+=lineStep;
    unsigned count=message?0:unsigned(ceil(needed/lineStep));
    if(rows(count)!=lineCount)resizeDeck(count);
    [writer setFrameSize:NSMakeSize(editorWidth(),std::max(needed,lineCount*lineStep))];
    if((follow && atBottom)||user)[writer scrollRangeToVisible:sel];
    else {
        [clip scrollToPoint:NSMakePoint(0,std::clamp(origin.y,0.,std::max(0.,NSHeight(writer.frame)-NSHeight(clip.bounds))))];
        [scroll reflectScrolledClipView:clip];
    }
    syncing=false;
    paint();
}
static void textChange(NSString *text){
    auto note=std::exchange(authored,AuthoredChange{});
    if(!live())return;
    NSString *old=editorSource;
    bool direct=note.take==engine.session.gate.token&&[note.source isEqual:old]&&
        note.range.location<=old.length&&note.range.length<=old.length-note.range.location;
    NSUInteger n=std::min(old.length,text.length),p=0,q=0;
    if(direct){
        p=note.range.location;q=old.length-NSMaxRange(note.range);
        direct=p+q<=text.length&&(!p||[text hasPrefix:[old substringToIndex:p]])&&(!q||[text hasSuffix:[old substringFromIndex:old.length-q]]);
        if(direct&&!note.marked)direct=[note.literal isEqual:[text substringWithRange:NSMakeRange(p,text.length-p-q)]];
    }
    if([old isEqual:text]&&(!direct||note.marked||!note.range.length))return;
    if(!direct){
        p=q=0;
        while(p<n&&[old characterAtIndex:p]==[text characterAtIndex:p])++p;
        if(p&&p<old.length&&CFStringIsSurrogateLowCharacter([old characterAtIndex:p]))--p;
        while(q<n-p&&[old characterAtIndex:old.length-q-1]==[text characterAtIndex:text.length-q-1])++q;
        if(q&&CFStringIsSurrogateLowCharacter([old characterAtIndex:old.length-q]))--q;
    }
    auto &s=engine.session;
    string insert=utf([text substringWithRange:NSMakeRange(p,text.length-p-q)]);
    if(!manual && p==old.length && !insert.empty()){
        if(!drainInput())return;
        string prior;
        if(engine.tape.typing && !s.runs.empty() && s.runs.back().typed)prior=s.runs.back().literal;
        engine.typed(prior+insert);
    }else{
        if(engine.tape.waiting)engine.tape.key();
        manual=true;
        auto base=s.output(false);
        Revision selection{utf(old),bytes(old,p),bytes(old,old.length-q),{}};
        auto [a,b]=selection.range(base);
        s.replace(s.gate.token,a,b,std::move(insert));
    }
    diagnostics::edit(engine);
    mode=Typing;
    syncEditor(true);
}
static void panelSetup(){
    panel=[[DeckPanel alloc] initWithContentRect:NSMakeRect(0,0,frameWidth,panelPoints(5)) styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
    panel.title=@"Yap";panel.animationBehavior=NSWindowAnimationBehaviorNone;
    panel.opaque=NO;panel.backgroundColor=NSColor.clearColor;
    panel.floatingPanel=YES;panel.level=NSStatusWindowLevel;
    panel.hasShadow=NO;panel.hidesOnDeactivate=NO;panel.ignoresMouseEvents=YES;
    panel.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary|NSWindowCollectionBehaviorStationary|NSWindowCollectionBehaviorIgnoresCycle;
    panel.contentView=[[DeckRoot alloc]initWithFrame:NSMakeRect(0,0,frameWidth,panelPoints(5))];
    underlay=[[NSPanel alloc]initWithContentRect:NSInsetRect(panel.frame,-halo,-halo) styleMask:NSWindowStyleMaskBorderless|NSWindowStyleMaskNonactivatingPanel backing:NSBackingStoreBuffered defer:NO];
    underlay.animationBehavior=NSWindowAnimationBehaviorNone;
    underlay.excludedFromWindowsMenu=YES;
    underlay.releasedWhenClosed=NO;
    underlay.opaque=NO;
    underlay.backgroundColor=NSColor.clearColor;
    underlay.ignoresMouseEvents=YES;
    underlay.hidesOnDeactivate=NO;
    underlay.level=panel.level;
    underlay.hasShadow=NO;
    underlay.collectionBehavior=panel.collectionBehavior;
    underlay.accessibilityElement=NO;
    underlay.contentView=[[DeckRoot alloc]initWithFrame:NSMakeRect(0,0,frameWidth+2*halo,panelPoints(5)+2*halo)];
    underlay.contentView.layer=[CALayer layer];
    underlay.contentView.layer.contentsScale=shadeScale;
    underlay.contentView.wantsLayer=YES;
    [panel addChildWindow:underlay ordered:NSWindowBelow];
    casing=[[CasePlate alloc]initWithFrame:NSZeroRect];
    casing.layer=[CALayer layer];casing.layer.contentsScale=2;
    casing.wantsLayer=YES;
    [panel.contentView addSubview:casing];
    face=[[DeckView alloc]initWithFrame:panel.contentView.bounds];
    face.wantsLayer=YES;
    [panel.contentView addSubview:face];
    face.layerContentsRedrawPolicy=NSViewLayerContentsRedrawOnSetNeedsDisplay;
    if(scope::prepare()){
        scopeView=[[NSView alloc]initWithFrame:NSMakeRect(scope::x,scope::y,scope::w,scope::h)];
        driver=[ScopeDriver new];
        surface=[CAMetalLayer layer];surface.device=scope::gpu;
        surface.pixelFormat=MTLPixelFormatBGRA8Unorm;
        surface.opaque=NO;surface.displaySyncEnabled=YES;
        auto srgb=CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        surface.colorspace=srgb;CGColorSpaceRelease(srgb);
        scopeView.layer=surface;scopeView.wantsLayer=YES;
        [panel.contentView addSubview:scopeView];
    }
    scroll=[[NSScrollView alloc]initWithFrame:NSMakeRect(editorX(),editorY(),editorWidth(),lineStep*rows(0))];
    scroll.borderType=NSNoBorder;scroll.focusRingType=NSFocusRingTypeNone;
    scroll.drawsBackground=NO;scroll.hasVerticalScroller=NO;scroll.hasHorizontalScroller=NO;
    recorder=[EditRecorder new];
    writer=[[Writer alloc]initWithFrame:NSMakeRect(0,0,editorWidth(),lineStep*rows(0))];
    writer.delegate=recorder;
    writer.focusRingType=NSFocusRingTypeNone;writer.richText=NO;writer.allowsUndo=YES;
    writer.automaticQuoteSubstitutionEnabled=NO;writer.automaticDashSubstitutionEnabled=NO;
    writer.automaticSpellingCorrectionEnabled=NO;writer.automaticTextReplacementEnabled=NO;
    writer.automaticTextCompletionEnabled=NO;writer.continuousSpellCheckingEnabled=NO;
    writer.smartInsertDeleteEnabled=NO;writer.drawsBackground=NO;writer.usesFindBar=NO;
    writer.textContainerInset=NSZeroSize;writer.textContainer.lineFragmentPadding=0;
    writer.verticallyResizable=YES;writer.horizontallyResizable=NO;
    writer.minSize=NSMakeSize(0,0);writer.maxSize=NSMakeSize(editorWidth(),CGFLOAT_MAX);
    writer.textContainer.containerSize=NSMakeSize(editorWidth(),CGFLOAT_MAX);
    writer.textContainer.widthTracksTextView=YES;
    writer.font=mono(bodySize,NSFontWeightRegular);writer.textColor=ink(phosphor);
    writer.insertionPointColor=ink(bright);
    writer.selectedTextAttributes=@{NSBackgroundColorAttributeName:ink(0x35516e),NSForegroundColorAttributeName:ink(paper)};
    [writer setAccessibilityLabel:@"Live transcript"];
    scroll.documentView=writer;[panel.contentView addSubview:scroll];
    cover=[[CoverGlass alloc]initWithFrame:panel.contentView.bounds];
    cover.wantsLayer=YES;
    cover.layerContentsRedrawPolicy=NSViewLayerContentsRedrawOnSetNeedsDisplay;
    [panel.contentView addSubview:cover];
    for(unsigned lines:{5,6})(void)baked(panelHeight(lines));
    place();
    [panel.contentView layoutSubtreeIfNeeded];
    [panel display];

}
static void later(double seconds,void (^body)(void)){
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,int64_t(seconds*NSEC_PER_SEC)),dispatch_get_main_queue(),body);
}

static void hide(){
    if(takeClock.token)diagnostics::record(engine,takeClock,mode,practice!=0);
    if(takeClock.token&&takeClock.stop)lastClock=takeClock;
    takeClock={};++frameEpoch;stampFrame=false;
    follow::halt();
    ++viewID;stopClock();[panel orderOut:nil];lastPhase=0;
    clearWriter();demo=false;message=nil;
    engine.session.runs.clear();engine.session.edits.clear();
    cursor.close(finishing);payload=rendered=nil;
    ++preparation;preparedWindow=preparedField=nil;
    engine.tape={};target=external=nil;rememberedField=rememberedWindow=nil;finishing=0;
}
static NSString *controlName(){
    return NSProcessInfo.processInfo.operatingSystemVersion.majorVersion>=27?@"Device Control and Data Access":@"Accessibility";
}
static void status(NSString *reason){
    notice=reason;
    item.button.image=reason?[NSImage imageWithSystemSymbolName:@"exclamationmark.bubble" accessibilityDescription:reason]:deckIcon;
    item.button.toolTip=reason?:(follow::active()?@"Yap · Mac + OpenAI":@"Yap · On this Mac");
}
static void settle(Mode m,NSString *reason=nil){
    mode=m;
    status(reason);
    hide();
}
static void timed(Mode m,NSString *line,double duration) {
    if(finishing){settle(m,line);return;}
    stopClock();
    mode=m;message=line;
    if(!panel.visible){place();[panel orderFrontRegardless];}
    syncEditor();
    auto idNow=++viewID;
    later(duration,^{if(viewID==idNow)hide();});
}
static bool priming=false;
static void checkRelease();
static void interruptOption();
#include "capture.hpp"
static bool drainInput(){
    if(!mic||drainAudio(mic))return true;
    fail(@"Audio interrupted · Check Copy Last Transcript");
    return false;
}
static void discardTake(){
    diagnostics::current.result=diagnostics::Cancelled;
    stopping=true;stopAudio();engine.abort();hide();
    if(practice)cancelReading(@"Cancelled. You can read this line again.");
    stopping=false;
}
static void fail(NSString *why){
    if(diagnostics::current.result==diagnostics::Pending)diagnostics::current.result=diagnostics::Interrupted;
    follow::halt();
    if(practice){
        stopping=true;stopAudio();engine.abort();hide();
        cancelReading(@"Speech interrupted. Check the mic and speech model, then try again.");
        stopping=false;return;
    }
    if(engine.session.gate.phase==Live||engine.session.gate.phase==Drain){
        string partial=engine.session.output(false);
        if(!partial.empty())last=ns(partial);
    }
    stopping=true;stopAudio();engine.abort();
    if(panel.keyWindow)[panel orderOut:nil];
    timed(Trouble,why,3.4);stopping=false;
}
static id focused(NSString *name){
    if(!target||!AXIsProcessTrusted())return nil;
    AXUIElementRef ax=AXUIElementCreateApplication(target.processIdentifier);
    AXUIElementSetMessagingTimeout(ax,.09);
    CFTypeRef v=nullptr;
    AXUIElementCopyAttributeValue(ax,(__bridge CFStringRef)name,&v);
    CFRelease(ax);
    return CFBridgingRelease(v);
}
static NSRunningApplication *outside(){
    NSRunningApplication *front=NSWorkspace.sharedWorkspace.frontmostApplication;
    if(!front||front.terminated||front.processIdentifier==NSRunningApplication.currentApplication.processIdentifier)return nil;
    if(bench||(testing&&(!fixturePID||front.processIdentifier!=fixturePID)))return nil;
    return front;
}
static void prepareInput(){
    auto ticket=++preparation;preparedWindow=preparedField=nil;
    NSRunningApplication *app=outside();
    if(!app||!AXIsProcessTrusted())return;
    external=app;
    auto pid=app.processIdentifier;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        auto ax=AXUIElementCreateApplication(pid);
        AXUIElementSetMessagingTimeout(ax,.09);
        CFTypeRef element=nullptr;
        AXUIElementCopyAttributeValue(ax,kAXFocusedUIElementAttribute,&element);
        if(element){
            id field=CFBridgingRelease(element);
            CFTypeRef win=nullptr;
            AXUIElementCopyAttributeValue(ax,kAXFocusedWindowAttribute,&win);
            id window=CFBridgingRelease(win);
            dispatch_async(dispatch_get_main_queue(),^{
                if(ticket==preparation&&!finishing&&external==app){
                    preparedWindow=window;preparedField=field;
                }
            });
        }
        else{
            Boolean can=false;
            auto name=CFSTR("AXManualAccessibility");
            if(AXUIElementIsAttributeSettable(ax,name,&can)==kAXErrorSuccess&&can){
                CFTypeRef active=nullptr;
                AXUIElementCopyAttributeValue(ax,name,&active);
                if(!active||!CFEqual(active,kCFBooleanTrue))AXUIElementSetAttributeValue(ax,name,kCFBooleanTrue);
                if(active)CFRelease(active);
            }
        }
        CFRelease(ax);
    });
}
static void refusal(int code){
    if(diagnostics::current.delivery<13)diagnostics::current.delivery=code;
    else if(diagnostics::current.delivery==13)diagnostics::current.partialStage=code;
}
static auto inputActivity(){
    std::array<uint32_t,4> counts{};
    unsigned i=0;
    for(auto event:{kCGEventKeyDown,kCGEventLeftMouseDown,kCGEventRightMouseDown,kCGEventOtherMouseDown})
        counts[i++]=CGEventSourceCounterForEventType(kCGEventSourceStateHIDSystemState,event);
    return counts;
}
static decltype(inputActivity()) stopActivity;
static auto slackComposer=+[](){return [target.bundleIdentifier isEqualToString:@"com.tinyspeck.slackmacgap"];};
static bool same(bool *missing=nullptr){
    if(missing)*missing=false;
    if(panel.keyWindow||panel.visible){refusal(5);return false;}
    if(!target||target.terminated||outside().processIdentifier!=target.processIdentifier){refusal(2);return false;}
    if(!rememberedWindow||![rememberedWindow isEqual:focused(NSAccessibilityFocusedWindowAttribute)]){refusal(3);return false;}
    id field=focused(NSAccessibilityFocusedUIElementAttribute);
    if(!rememberedField||![rememberedField isEqual:field]){
        if(missing&&rememberedField&&!field&&outside().processIdentifier==target.processIdentifier)*missing=true;
        if(diagnostics::current.delivery!=11)refusal(4);
        return false;
    }
    if(outside().processIdentifier!=target.processIdentifier){refusal(2);return false;}
    return true;
}
static id readAX(id element,CFStringRef attribute){
    if(!element)return nil;
    CFTypeRef val=nullptr;
    AXUIElementCopyAttributeValue((__bridge AXUIElementRef)element,attribute,&val);
    return CFBridgingRelease(val);
}
struct Caret {
    CFRange range={-1,-1};
    NSInteger count=-1;
};
static Caret beforeInsert,stopCaret;
static Caret caret(id field){
    Caret state;
    id range=readAX(field,kAXSelectedTextRangeAttribute);
    if(range&&CFGetTypeID((__bridge CFTypeRef)range)==AXValueGetTypeID())
        AXValueGetValue((__bridge AXValueRef)range,kAXValueTypeCFRange,&state.range);
    id length=readAX(field,kAXNumberOfCharactersAttribute);
    if([length isKindOfClass:NSNumber.class])state.count=[length integerValue];
    return state;
}
static bool secure(id field){
    return [readAX(field,kAXSubroleAttribute) isEqual:(__bridge NSString*)kAXSecureTextFieldSubrole]||IsSecureEventInputEnabled();
}
static bool webField(id field){
    if(!field)return false;
    for(unsigned depth=0;field&&depth<64;depth++){
        field=readAX(field,kAXParentAttribute);
        id role=readAX(field,kAXRoleAttribute);
        if([role isEqual:@"AXWebArea"])return true;
        if([role isEqual:NSAccessibilityWindowRole]||[role isEqual:NSAccessibilityApplicationRole])break;
    }
    return false;
}
static NSString *rangeText(id field,CFRange range){
    if(!field||range.location<0||range.length<=0||range.location>LONG_MAX-range.length)return nil;
    AXValueRef input=AXValueCreate(kAXValueTypeCFRange,&range);
    if(!input)return nil;
    CFTypeRef result=nullptr;
    auto err=AXUIElementCopyParameterizedAttributeValue((__bridge AXUIElementRef)field,kAXStringForRangeParameterizedAttribute,input,&result);
    CFRelease(input);
    id value=CFBridgingRelease(result);
    if(err!=kAXErrorSuccess||![value isKindOfClass:NSString.class]||[value length]!=NSUInteger(range.length))return nil;
    return value;
}
static bool emptyLeaf(AXError err,id nodes){
    return err==kAXErrorSuccess&&[nodes isKindOfClass:NSArray.class]&&[nodes count]==0;
}
static bool blankParagraph(id field){
    if(![readAX(field,kAXRoleAttribute) isEqual:NSAccessibilityTextAreaRole]||
       ![readAX(field,kAXValueAttribute) isEqual:@"\n"])return false;
    for(int i=0;i<3;i++){
        CFTypeRef raw=nullptr;
        auto err=AXUIElementCopyAttributeValue((__bridge AXUIElementRef)field,kAXChildrenAttribute,&raw);
        id nodes=CFBridgingRelease(raw);
        if(i>0&&emptyLeaf(err,nodes))return true;
        if(i==2)return false;
        if(err!=kAXErrorSuccess||![nodes isKindOfClass:NSArray.class])return false;
        if([nodes count]!=1)return false;
        field=[nodes firstObject];
        if(CFGetTypeID((__bridge CFTypeRef)field)!=AXUIElementGetTypeID()||
           ![readAX(field,kAXRoleAttribute) isEqual:NSAccessibilityGroupRole])return false;
    }
    return false;
}
#include "deliver.hpp"
static void changed(){
    if(stopping)return;
    syncEditor();
    auto &s=engine.session;
    if(engine.fault){
        if(live()&&recovery::current){status(@"Speech unavailable · Finish to save audio");return;}
        auto msg=engine.fault==3?@"Get the speech model from the Yap menu":@"Speech unavailable · Try again";
        fail(msg);return;
    }
    if(s.gate.phase!=Polish)return;
    auto text=ns(s.output());
    auto choice=engine.finishIntent(practice!=0,text.length!=0);
    if(!choice.accepted)return;
    if(takeClock.token==s.gate.token){
        takeClock.final=CACurrentMediaTime();
        takeClock.parakeet=engine.nativeFinals>0;
    }
    if(practice){finishedReading(s.gate.token,text);return;}
    follow::halt();
    diagnostics::current.empty=!text.length;
    if(!text.length){diagnostics::current.result=diagnostics::Empty;timed(Trouble,@"No speech detected",2);return;}
    last=text;
    if(!choice.send){diagnostics::current.result=diagnostics::Noise;settle(Hold,@"Possible background noise · Copy Last Transcript");return;}
    auto t=s.gate.token;
    if(!cursor.begin(t,text.length)){refusal(12);settle(Hold,@"Insertion unavailable · Copy Last Transcript");return;}
    payload=[text copy];
    post(t,payload,0);
}
static void finish(double release){
    if(!live()||bench)return;
    stopActivity=inputActivity();
    if(takeClock.token){
        takeClock.stop=CACurrentMediaTime();
        if(release>=takeClock.key)takeClock.release=Timings::event(release,takeClock.stop);
    }
    if(writer.hasMarkedText)[writer unmarkText];
    stopping=true;
    auto t=engine.session.gate.token;
    finishing=t;
    if(!stopAudio(true)){fail(@"Audio interrupted · Check Copy Last Transcript");return;}
    engine.seal();
    if(!practice){
        target=outside();
        if(!target&&NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier==NSRunningApplication.currentApplication.processIdentifier)
            target=external;
    }
    [panel orderOut:nil];
    if(latency)hiddenAt=CACurrentMediaTime();
    if(takeClock.token)takeClock.hidden=CACurrentMediaTime();
    stopClock();
    if(!practice){
        rememberedWindow=focused(NSAccessibilityFocusedWindowAttribute);
        rememberedField=focused(NSAccessibilityFocusedUIElementAttribute);
        bool fallback=!rememberedField&&preparedField&&[target isEqual:external]&&[preparedWindow isEqual:rememberedWindow];
        if(fallback)rememberedField=preparedField;
        stopCaret=caret(rememberedField);
        if(fallback&&(stopCaret.range.location<0||stopCaret.range.length<0||stopCaret.count<0)){
            rememberedField=nil;
            refusal(11);
        }
    }
    mode=Working;
    dispatch_async(dispatch_get_main_queue(),^{
        if(!resumeStop(engine.session.gate,t,finishing,stopping))return;
        stopping=false;changed();
        later(12,^{
            auto &s=engine.session;
            if(s.gate.token==t&&s.gate.phase==Drain){
                if(!practice&&!s.output(false).empty())last=ns(s.output(false));
                fail(@"Speech timed out · Check Copy Last Transcript");
            }
        });
    });
}
static void resetEditorOnSpeech(){
    manual=false;mode=Rec;
}
static void receivePCM(Token t,std::span<const float> pcm,const Ingress<>* input){
    if(engine.session.gate.token!=t||engine.session.gate.phase!=Live)return;
    lastAudio=CACurrentMediaTime();
    if(takeClock.token==t&&!takeClock.mic){
        auto host=input?input->firstHost.load(std::memory_order_relaxed):0;
        takeClock.input(input?input->requested:0,host?[AVAudioTime secondsForHostTime:host]:0,lastAudio);
    }
    if(t&&practice==t)for(float q:pcm)takeClock.energy+=double(q)*q;
    bool resumed=t&&practice==t?voice::readOpening(engine.tape,pcm,takeClock.entry,[](auto x){return engine.feed(x);}):engine.feed(pcm);
    if(resumed&&live()){resetEditorOnSpeech();paint();}
    if(display)signal(engine.tape,lastAudio);
    static int shown=-1;
    int tick=int(engine.tape.seconds()*10);
    if(tick!=shown){
        shown=tick;
        [face setNeedsDisplayInRect:NSMakeRect(206,6,114,34)];
    }
}
static AVAuthorizationStatus fixtureAuth=AVAuthorizationStatusAuthorized;
static void start(bool held=false,bool late=false,double key=0){
    if(updateExiting||requesting||opening||stopping||finishing||studyBlocked())return;
    auto pressed=CACurrentMediaTime();
    auto authorization=testing?fixtureAuth:[AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio];
    auto attempt=diagnostics::begin(pressed,held,key,authorization,late,priming);
    if(authorization==AVAuthorizationStatusNotDetermined){
        diagnostics::end(attempt,diagnostics::Permission,pressed);
        requesting=true;
        [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL granted){
            dispatch_async(dispatch_get_main_queue(),^{
                requesting=false;
                auto resolved=attempt;resolved.permissionResult=granted;diagnostics::end(resolved,diagnostics::Permission,pressed);
                timed(Trouble,granted?@"Microphone ready · Tap Option to dictate":@"Allow Microphone in System Settings",3);
            });
        }];return;
    }
    if(authorization!=AVAuthorizationStatusAuthorized){diagnostics::end(attempt,diagnostics::Permission,pressed);timed(Trouble,@"Allow Microphone in System Settings",3);return;}
    bool study=studyActive();
    hide();opening=true;if(!study)prepareInput();status(nil);
    if(!engine.start(48000)){diagnostics::end(attempt,diagnostics::EngineFailure,pressed);opening=false;return;}
    diagnostics::current=attempt;diagnostics::attach(engine.session.gate.token);
    auto t=engine.session.gate.token;
    practice=study?t:0;
    recovery::interrupt();
    recovery::arm(attempt.id,!testing&&!study);
    if(practice)beganReading(t);
    takeClock={t,pressed};takeClock.held=held;takeClock.key=Timings::event(key,pressed);++frameEpoch;stampFrame=true;
    bool prepared=priming&&mic;
    priming=false;
    if(!prepared){
        if(!testing)openAudio(t);
        else lastAudio=CACurrentMediaTime();
    }
    mode=Rec;
    if(late){opening=false;return;}
    place();syncEditor();[panel orderFrontRegardless];
    if(!held){[panel makeKeyWindow];[panel makeFirstResponder:writer];}
    takeClock.order=CACurrentMediaTime();
    opening=false;
    startClock();
    if(!testing)follow::begin(t);
    timer=[NSTimer scheduledTimerWithTimeInterval:.008 repeats:YES block:^(NSTimer *){
        if(t!=engine.session.gate.token||!live())return;
        checkRelease();
        if(!live()||!drainInput())return;
        if(CACurrentMediaTime()-lastAudio>2){diagnostics::current.result=diagnostics::Timeout;fail(@"Microphone interrupted · Start again");return;}
        if(engine.tape.seconds()>=600){finish();return;}
    }];
    [NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
    paint();
}
static void toggle(){
    if(demo){hide();return;}
    if(live())finish();
    else if(engine.session.gate.phase!=Drain && engine.session.gate.phase!=Polish)start();
}
static void asset(bool ok){
    timed(Trouble,ok?@"Speech model ready":@"Speech model unavailable for this language",3);
    requesting=false;
}
static void showDemo(){
    if(demo){hide();return;}
    if(live()||stopping||finishing||engine.session.gate.phase==Drain||requesting)return;
    hide();demo=true;place();[panel orderFrontRegardless];
    demoSession={};demoTape={};mode=Demo;syncEditor();
    startClock();
    timer=[NSTimer scheduledTimerWithTimeInterval:.10 repeats:YES block:^(NSTimer *){
        double elapsed=CACurrentMediaTime()-began;
        if(elapsed>=7.4){hide();return;}
        mock(demoTape,demoSession,std::min(5.8,elapsed));
        if(elapsed>5.8)demoSession.hear(demoSession.gate.token,2,"and check the spelling before we ship it.","",true);
        mode=Demo;message=nil;
        if(elapsed<.65)demoSession.runs.clear();
        syncEditor();
    }];
}
#include "dictionary_host.hpp"
#include "voice_host.hpp"
#include "option_host.hpp"
#include "recovery_ui.hpp"
#if YAP_SPARKLE
#include "updates.hpp"
#endif
@interface App : NSObject<NSApplicationDelegate,NSMenuDelegate>
@end
static NSMenu *timingMenu(const Timings& sample){
    auto m=[NSMenu new];m.autoenablesItems=NO;
    auto line=[&](NSString *label,double end,double start){
        if(!(start>0&&end>=start&&std::isfinite(end)))return;
        auto title=[NSString stringWithFormat:@"%@   %.1f ms",label,(end-start)*1000];
        auto i=[m addItemWithTitle:title action:nil keyEquivalent:@""];
        i.enabled=NO;
    };
    line(@"Option down → start",sample.start,sample.key);
    line(@"Start → show request",sample.order,sample.start);
    line(@"Start → first Metal timestamp",sample.display,sample.start);
    line(@"Option down → mic request",sample.requested,sample.key);
    if(sample.key){
        line(@"Option down → audio timestamp",sample.render,sample.key);
        line(@"Option down → audio read",sample.mic,sample.key);
    }else{
        line(@"Mic request → audio timestamp",sample.render,sample.requested);
        line(@"Start → audio read",sample.mic,sample.start);
    }
    line(@"Audio timestamp → read",sample.mic,sample.render);
    line(@"Audio read → local words",sample.text,sample.mic);
    line(@"Audio read → OpenAI words",sample.network,sample.mic);
    [m addItem:NSMenuItem.separatorItem];
    line(@"Option up → finish",sample.stop,sample.release);
    line(@"Finish → hide request",sample.hidden,sample.stop);
    line(@"Finish → text ready",sample.final,sample.stop);
    line(@"Finish → handoff",sample.handed,sample.stop);
    if(sample.text&&sample.final){
        auto i=[m addItemWithTitle:sample.parakeet?@"Parakeet on this Mac":@"Apple Speech" action:nil keyEquivalent:@""];
        i.enabled=NO;
    }
    return m;
}
@implementation App
-(void)toggle:(id)sender{toggle();}
-(void)demo:(id)sender{showDemo();}
-(void)copyLast:(id)sender{
    if(last){status(nil);auto p=NSPasteboard.generalPasteboard;[p clearContents];[p setString:last forType:NSPasteboardTypeString];}
}
-(void)access:(id)sender{
    AXIsProcessTrustedWithOptions((__bridge CFDictionaryRef)@{(__bridge NSString*)kAXTrustedCheckOptionPrompt:@YES});
    __block int retries=0;
    [NSTimer scheduledTimerWithTimeInterval:1 repeats:YES block:^(NSTimer *timer){
        if(AXIsProcessTrusted()){[timer invalidate];installOptions();}
        else if(++retries>=90)[timer invalidate];
    }];
}
-(void)voiceCheck:(id)sender{
    if(live()||opening||stopping||finishing||demo)return;
    interruptOption();
    if(!checkWindow)checkWindow=[[VoiceWindow alloc]initAt:readings::location()];
    if(!checkWindow.window.visible){
        auto screen=NSScreen.mainScreen;
        for(NSScreen *s in NSScreen.screens)if(NSPointInRect(NSEvent.mouseLocation,s.frame)){screen=s;break;}
        NSRect area=screen.visibleFrame,box=checkWindow.window.frame;
        auto top=std::max(NSMinY(area)+NSHeight(box),round(NSMaxY(area)-.122*NSHeight(area))-40-panelPoints(6)-16);
        [checkWindow.window setFrameTopLeftPoint:NSMakePoint(round(NSMidX(area)-NSWidth(box)*.5),top)];
    }
    [checkWindow displayPrompt];[NSApp activate];[checkWindow showWindow:self];
    [checkWindow.window makeKeyAndOrderFront:self];
}
-(void)openDictionary:(id)sender{
    if(live()||opening||stopping||finishing||demo)return;
    if(!dictionaryWindow)dictionaryWindow=[[DictionaryWindow alloc]initAt:terms::location()];
    else if(!dictionaryWindow.window.visible)[dictionaryWindow reloadData];
    [NSApp activate];
    [dictionaryWindow showWindow:self];
    [dictionaryWindow.window makeFirstResponder:dictionaryWindow.editor];
}
-(void)install:(id)sender{
    if(!requesting){requesting=true;speech_install();}
}
-(void)model:(id)sender{
    if(live()||opening||stopping||finishing||local::loading)return;
    auto on=!(local::enabled&&local::ready);
    [NSUserDefaults.standardUserDefaults setBool:!on forKey:@"DisableParakeet"];
    local::prepare(engine,on);status(nil);
}
-(void)cloud:(id)sender{
    if(live()||opening||stopping||finishing)return;
    if(follow::requested&&follow::credential.length)follow::requested=false;
    else if(follow::readKey(true))follow::requested=true;
    else{status(@"No OpenAI key · Running locally");return;}
    readings::closeScore();follow::failed=false;
    [NSUserDefaults.standardUserDefaults setBool:follow::requested forKey:@"OpenAIFollow"];
    if(studyActive())[checkWindow displayPrompt];
    status(nil);
}
-(void)recoverAudio:(id)sender{if(!recovery::busy())recovery::show();}
-(NSApplicationTerminateReply)applicationShouldTerminate:(NSApplication *)sender{
#if YAP_SPARKLE
    if(updateExiting&&updateBusy()){updateExiting=false;return NSTerminateCancel;}
#endif
    recovery::interrupt();
    dispatch_async(recovery::io,^{dispatch_async(dispatch_get_main_queue(),^{[NSApp replyToApplicationShouldTerminate:YES];});});
    return NSTerminateLater;
}
-(void)menuNeedsUpdate:(NSMenu *)menu {
#if YAP_SPARKLE
    [updates refresh];
#endif
    bool busy=requesting||stopping||finishing||demo||engine.session.gate.phase==Drain;
    recovery::menuItem.enabled=!recovery::busy();
    timeItem.hidden=lastClock.token==0;
    if(!timeItem.hidden)timeItem.submenu=timingMenu(lastClock);
    cloudItem.state=follow::requested&&follow::credential.length?NSControlStateValueOn:NSControlStateValueOff;
    cloudItem.enabled=!busy&&!live()&&!opening;
    modelItem.state=local::enabled&&(local::ready||local::loading)?NSControlStateValueOn:NSControlStateValueOff;
    modelItem.enabled=!busy&&!live()&&!opening&&!local::loading;
    modelItem.hidden=!local::installed();
    modelItem.title=local::loading?@"Preparing Parakeet…":@"Use Parakeet on This Mac";
    NSString *name=local::ready?@"Parakeet":@"Apple Speech";
    NSString *backend=follow::active()?[name stringByAppendingString:@" + OpenAI"]:follow::requested?[name stringByAppendingString:@" · OpenAI unavailable"]:name;
    stateItem.title=requesting?@"Preparing…":finishing?@"Finishing…":!AXIsProcessTrusted()?[@"Allow " stringByAppendingString:controlName()]:live()?(follow::active()?@"Recording · Mac + OpenAI":@"Recording · On this Mac"):notice?:backend;
    toggleItem.title=live()?@"Finish Dictation     ⌥":@"Start Dictation     ⌥";
    toggleItem.enabled=!busy;copyItem.enabled=last!=nil;
    accessItem.hidden=AXIsProcessTrusted();
    [menu itemWithTag:11].enabled=!busy&&!live();
    [menu itemWithTag:12].enabled=!busy&&!live();
    [menu itemWithTag:13].enabled=!busy&&!live();
    [menu itemWithTag:14].enabled=!busy&&!live();
}
-(void)applicationDidFinishLaunching:(NSNotification *)note{
    panelSetup();
    follow::configure();
    auto english=[NSLocale.currentLocale.languageCode isEqual:@"en"];
    local::prepare(engine,english&&![NSUserDefaults.standardUserDefaults boolForKey:@"DisableParakeet"]);
    item=[NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
    item.button.image=[NSImage imageWithSystemSymbolName:@"recordingtape" accessibilityDescription:@"Yap"]?:[NSImage imageWithSystemSymbolName:@"waveform" accessibilityDescription:@"Yap"];
    deckIcon=item.button.image;status(terms::load(terms::location())?nil:@"Check your dictionary · Built-in words active");
    auto menu=[NSMenu new];menu.delegate=self;menu.autoenablesItems=NO;
    auto add=[&](NSString *label,SEL sel){
        auto m=[menu addItemWithTitle:label action:sel keyEquivalent:@""];
        m.target=self;return m;
    };
    stateItem=add(@"Yap",nil);stateItem.enabled=NO;
    [menu addItem:NSMenuItem.separatorItem];
    toggleItem=add(@"Start Dictation",@selector(toggle:));
    copyItem=add(@"Copy Last Transcript",@selector(copyLast:));
    recovery::menuItem=add(@"Audio Recovery…",@selector(recoverAudio:));
    recovery::setup(NSUserDefaults.standardUserDefaults,recovery::location());
    recovery::refresh();
    timeItem=add(@"Last Take Timings",nil);
    timeItem.hidden=YES;timeItem.enabled=YES;
    [menu addItem:NSMenuItem.separatorItem];
    add(@"Dictionary…",@selector(openDictionary:)).tag=13;
    add(@"Voice Check…",@selector(voiceCheck:)).tag=14;
    add(@"Preview Tape Deck",@selector(demo:)).tag=11;
    [menu addItem:NSMenuItem.separatorItem];
    accessItem=add([NSString stringWithFormat:@"Allow %@…",controlName()],@selector(access:));
    modelItem=add(@"Use Parakeet on This Mac",@selector(model:));
    modelItem.toolTip=@"Uses an existing local English model. Apple Speech is the fallback.";
    cloudItem=add(@"Live OpenAI Corrections",@selector(cloud:));
    cloudItem.toolTip=@"Stream speech from new takes to OpenAI. Typed text stays on this Mac.";
    add(@"Prepare Apple Speech Model",@selector(install:)).tag=12;
    [menu addItem:NSMenuItem.separatorItem];
#if YAP_SPARKLE
    [menu addItemWithTitle:@"About Yap" action:@selector(orderFrontStandardAboutPanel:) keyEquivalent:@""].target=NSApp;
    updates=[YapUpdates new];[updates attach:menu];
    [menu addItem:NSMenuItem.separatorItem];
#endif
    [menu addItemWithTitle:@"Quit Yap" action:@selector(terminate:) keyEquivalent:@"q"];
    item.menu=menu;
    installOptions();
    [NSWorkspace.sharedWorkspace.notificationCenter addObserverForName:NSWorkspaceDidActivateApplicationNotification object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *){
        interruptOption();
        if(live()&&!practice)prepareInput();
        if(finishing&&target&&outside().processIdentifier!=target.processIdentifier)target=nil;
    }];
    for(NSNotificationName event in @[NSWorkspaceWillSleepNotification,NSWorkspaceScreensDidSleepNotification,NSWorkspaceSessionDidResignActiveNotification]){
        [NSWorkspace.sharedWorkspace.notificationCenter addObserverForName:event object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *){
            interruptOption();
            if(live()||finishing)discardTake();
        }];
    }
    [NSNotificationCenter.defaultCenter addObserverForName:AVAudioEngineConfigurationChangeNotification object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *note){
        if(audio&&note.object==audio&&priming)interruptOption();
        else if(audio&&note.object==audio&&live())fail(@"Microphone changed · Start again");
    }];
    [NSWorkspace.sharedWorkspace.notificationCenter addObserverForName:NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *){
        reduceMotion=NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
        [casing refresh];
    }];
    [NSNotificationCenter.defaultCenter addObserverForName:NSApplicationDidChangeScreenParametersNotification object:nil queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification *){
        if(panel.visible){place();syncEditor();}
    }];
}
-(void)applicationWillTerminate:(NSNotification *)note{
    interruptOption();
    if(localMonitor)[NSEvent removeMonitor:localMonitor];
    if(externalMonitor)[NSEvent removeMonitor:externalMonitor];
    discardTake();diagnostics::flush();
}
@end
#if !YAP_DISTRIBUTION
static void captureEditor(NSString *name){
    if(![NSFileManager.defaultManager fileExistsAtPath:@"build/shots"])return;
    png([@"build/shots/" stringByAppendingFormat:@"%@.png",name],frameWidth,NSHeight(panel.frame),2,^{
        draw(engine.tape,engine.session,mode,nil,NSMakeRange(NSNotFound,0),NSHeight(face.frame),YES);
        auto rep=scope::frame(engine.tape,true);
        [rep drawInRect:NSMakeRect(scope::x,scope::y,scope::w,scope::h) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
        auto clip=scroll.contentView;
        [NSGraphicsContext saveGraphicsState];
        NSRectClip(scroll.frame);
        auto transform=[NSAffineTransform transform];
        [transform translateXBy:editorX() yBy:editorY()-clip.bounds.origin.y];[transform concat];
        [writer drawRect:clip.bounds];
        [NSGraphicsContext restoreGraphicsState];
        optics::plate(W,NSHeight(face.frame),true);
    });
}
static bool dragRange(NSRange range){
    NSPoint (^at)(NSUInteger)=^NSPoint(NSUInteger i){
        auto rect=[writer firstRectForCharacterRange:NSMakeRange(i,0) actualRange:nil];
        return [panel convertPointFromScreen:NSMakePoint(NSMinX(rect)+.2,NSMidY(rect))];
    };
    auto a=at(range.location),b=at(NSMaxRange(range));
    auto event=[&](NSEventType kind,NSPoint pt){
        return [NSEvent mouseEventWithType:kind location:pt modifierFlags:0 timestamp:NSProcessInfo.processInfo.systemUptime windowNumber:panel.windowNumber context:nil eventNumber:0 clickCount:1 pressure:1.];
    };
    [NSApp postEvent:event(NSEventTypeLeftMouseUp,b) atStart:YES];
    [NSApp postEvent:event(NSEventTypeLeftMouseDragged,b) atStart:YES];
    [panel sendEvent:event(NSEventTypeLeftMouseDown,a)];
    printf("Drag target %s, actual %s\n",NSStringFromRange(range).UTF8String,NSStringFromRange(writer.selectedRange).UTF8String);
    return NSEqualRanges(range,writer.selectedRange);
}
static int interactionCheck(){
    if(!scopeView || !scope::pipeline)return 12;
    if(!casing.layer.contents||CGImageGetHeight((__bridge CGImageRef)casing.layer.contents)!=2*panelPoints(5))return 61;
    if(!underlay||underlay.parentWindow!=panel||underlay.visible||underlay.hasShadow||panel.hasShadow||
       !underlay.ignoresMouseEvents||underlay.canBecomeKeyWindow||underlay.accessibilityElement)return 181;
    if(!checkFaces())return 59;
    NSImageRep *board=boardImage.representations.firstObject;
    if(!board||board.pixelsWide!=W*4||board.pixelsHigh!=restHeight*4)return 56;
    auto rim=rimImage.representations.firstObject;
    if(!rim||rim.pixelsWide!=4*frameWidth||rim.pixelsHigh!=4*panelPoints(5))return 100;
    for(unsigned row:{5,6}){
        int h=panelHeight(row);
        auto shell=[&](bool solid){return frost(bitmap(frameWidth,panelPoints(row),2,^{baseTint(h,false,solid);housing(h);}),false,solid);};
        auto regular=shell(false),accessible=shell(true);
        auto alpha=[](NSBitmapImageRep *b,int x,int y){return b.bitmapData[y*b.bytesPerRow+x*4+3];};
        unsigned visible=0;
        for(int y=5;y<9;++y)for(int x=240;x<768;++x){
            if(alpha(regular,x,y)>48&&alpha(regular,x,y)<207)++visible;
            if(alpha(accessible,x,y)!=255)return 102;
        }
        if(visible<1160)return 103;
        int extra=(row-5)*pitch*2;
        for(auto picture:{regular,accessible}){
            if(alpha(picture,1,1)||alpha(picture,1081,177)||alpha(picture,1062,429+extra)>4)return 106;
            if(alpha(picture,1079,430+extra)<40)return 107;
        }
        for(int y=244;y<2*h-36;y+=3)for(int x=62;x<1006;x+=5)
            if(alpha(regular,x,y)!=255)return 104;
        for(int y=34;y<199;y+=3)for(int x=254;x<821;x+=5)
            if(alpha(regular,x,y)!=255)return 105;
    }
    puts("Clear rim, opaque screens and Reduce Transparency passed");
    if(writer.font.pointSize!=13.)return 57;
    if(panel.contentView.subviews.lastObject!=cover||[cover hitTest:NSMakePoint(65,135)])return 58;
    {
        if(panelHeight()!=232||panelHeight(5)!=232||panelHeight(6)!=249)return 54;
        auto fixed=[](int height){
            return bitmap(W,height,2,^{
                draw(engine.tape,engine.session,Rec,nil,NSMakeRange(NSNotFound,0),height,true,false);
            });
        };
        auto first=fixed(H);
        for(int n:{210,232,249,254,276}){
            auto next=fixed(n);
            if(first.bytesPerRow!=next.bytesPerRow)return 47;
            if(memcmp(first.bitmapData,next.bitmapData,first.bytesPerRow*240)){
                for(int i=0;i<first.bytesPerRow*240;i++)if(first.bitmapData[i]!=next.bitmapData[i]){
                    printf("Mismatch height=%d x=%ld y=%ld %d/%d\n",n,i%first.bytesPerRow/4,i/first.bytesPerRow,int(first.bitmapData[i]),int(next.bitmapData[i]));break;
                }
                return 48;
            }
            if(memcmp(first.bitmapData+(first.pixelsHigh-50)*first.bytesPerRow,
                next.bitmapData+(next.pixelsHigh-50)*next.bytesPerRow,first.bytesPerRow*50))return 49;
        }
        puts("Case geometry fixed across five stretch heights, top 120 pt and bottom 25 pt");
    }
    printf("Transcript font %s, %.1f pt, %.1f pt line height\n",writer.font.fontName.UTF8String,writer.font.pointSize,lineStep);
    auto framesDiffer=[](const Tape &a,const Tape &b){
        auto x=scope::frame(a,true),y=scope::frame(b,true);
        if(!x||!y)return false;
        int delta=0;
        for(int j=62;j<146;j++)for(int i=236;i<782;i++){
            auto k=(j*int(scope::w)*2+i)*4+2;
            if(x.bitmapData[k]>x.bitmapData[k+1]||y.bitmapData[k]>y.bitmapData[k+1])return false;
            delta+=std::abs(int(x.bitmapData[k])-int(y.bitmapData[k]))>30;
        }
        printf("Audio changes %d waveform pixels at fixed phase\n",delta);
        return delta>500;
    };
    Tape sound;
    mock(sound,demoSession,1.95);
    auto quiet=sound;quiet.bars={};
    if(!framesDiffer(quiet,sound))return 26;
    {
        scope::Motion m;
        m.update(sound,0,false);
        auto a=scope::image(m.at(0,1.,true,false));
        auto b=scope::image(m.at(0,1.+1./120.,true,false));
        if(!a||!b)return 52;
        int left=0,right=0,wave=0;
        for(int y=62;y<146;y++)for(int x=236;x<782;x++){
            auto k=a.bytesPerRow*y+x*4;
            wave+=std::abs(int(a.bitmapData[k])-int(b.bitmapData[k]))>8;
        }
        printf("Successive 120 Hz waveform frames change %d pixels\n",wave);
        if(wave<80)return 53;
        for(int y=30;y<163;y++)for(int x=30;x<170;x++){
            auto i=a.bytesPerRow*y+x*4+3;
            left+=std::abs(int(a.bitmapData[i])-int(b.bitmapData[i]))>25;
            right+=std::abs(int(a.bitmapData[i+811*4])-int(b.bitmapData[i+811*4]))>25;
        }
        printf("Successive 120 Hz reel frames change %d / %d edge pixels\n",left,right);
        if(left<100||right<100)return 50;
    }
    if(!engine.start(48000))return 13;
    mode=Rec;place();syncEditor();[panel orderFrontRegardless];[panel makeKeyWindow];[panel makeFirstResponder:writer];
    auto start=NSMaxY(panel.frame);
    auto &s=engine.session;
    int i=s.voice(0);
    auto token=s.gate.token;
    mock(engine.tape,demoSession,5.7);
    NSArray<NSString *> *lines=@[@"Bring the green folder to the studio on Monday.",
        @"I left it on the shelf underneath the tape deck.",
        @"There are three different takes of the last song.",
        @"The first one has a little noise at the beginning.",
        @"Let’s listen to the second one before we decide.",
        @"I think it has the best ending.",
        @"If you have time, bring the spare cables too.",
        @"I’ll meet you there at ten."];
    NSString *para=lines.firstObject;
    for(int row=1;row<=8;row++){
        if(row>1)para=[para stringByAppendingFormat:@"\n%@",lines[row-1]];
        s.hear(token,i,"",utf(para),false);syncEditor();pump(.02);
        printf("lines %d: top %.0f, height %.0f, scroll %.0f\n",row,NSMaxY(panel.frame),NSHeight(panel.frame),NSMinY(scroll.contentView.bounds));
        auto plane=(__bridge CGImageRef)underlay.contentView.layer.contents;
        if(!plane||CGImageGetHeight(plane)!=shadeScale*(panelPoints(row)+2*halo)||
           CGImageGetWidth(plane)!=shadeScale*(frameWidth+2*halo)||!underlay.visible||
           !NSEqualRects(underlay.frame,NSInsetRect(panel.frame,-halo,-halo)))return 182;
        if(NSMaxY(panel.frame)!=start||lineCount!=rows(row))return 14;
        if(NSHeight(panel.frame)!=panelPoints(row)||NSHeight(face.frame)!=panelHeight(row)||NSHeight(scroll.contentView.bounds)!=lineStep*rows(row))return 15;
        if(!NSEqualRects(cover.frame,face.frame)||!NSEqualRects(casing.frame,panel.contentView.bounds)||
           !NSEqualRects(face.frame,NSMakeRect(0,0,W,panelHeight(row)))||
           NSMinX(scroll.frame)!=editorX()||NSMinY(scroll.frame)!=editorY()||
           NSMinX(scopeView.frame)!=scope::x||NSMinY(scopeView.frame)!=scope::y)return 101;
        if(std::abs(NSMinY(scroll.contentView.bounds)-std::max(0,row-6)*lineStep)>.5)return 16;
        if(row==5){
            captureEditor(@"five-lines");
            if(!dragRange([writer.string rangeOfString:@"decide"]))return 55;
            [writer setSelectedRange:NSMakeRange(writer.string.length,0)];
        }
        if(row==6)captureEditor(@"six-lines");
    }
    captureEditor(@"scrolled");
    [writer scrollRangeToVisible:NSMakeRange(0,0)];pump(.02);
    if(!dragRange([writer.string rangeOfString:@"green"]))return 17;
    captureEditor(@"selected");
    para=[para stringByAppendingString:@" See you soon."];
    s.hear(token,i,"",utf(para),false);syncEditor();pump(.02);
    if(![[writer.string substringWithRange:writer.selectedRange] isEqual:@"green"])return 18;
    [writer insertText:@"blue" replacementRange:NSMakeRange(NSNotFound,0)];
    captureEditor(@"corrected");
    if(![writer.string hasPrefix:@"Bring the blue folder"])return 19;
    [panel orderOut:nil];pump(.02);
    if(underlay.visible)return 183;
    if(!live())return 20;
    [panel orderFrontRegardless];
    s.closeVoice();
    s.hear(token,i,utf([para stringByReplacingOccurrencesOfString:@"green" withString:@"grey"]),"",true);
    syncEditor();
    if(![writer.string hasPrefix:@"Bring the blue folder"]||![writer.string hasSuffix:@"See you soon."])return 21;
    discardTake();
    if(!engine.start(48000))return 27;
    mode=Rec;place();syncEditor();[panel orderFrontRegardless];[panel makeKeyWindow];[panel makeFirstResponder:writer];
    i=s.voice(0);token=s.gate.token;
    s.hear(token,i,"","Open the folder",false);
    syncEditor();
    [writer setSelectedRange:NSMakeRange(9,6)];
    for(NSString *key in @[@"f",@"i",@"l",@"e"])[writer insertText:key replacementRange:NSMakeRange(NSNotFound,0)];
    if(![writer.string isEqual:@"Open the file"]||s.active!=i)return 28;
    s.hear(token,i,"","Open the folder on the left",false);syncEditor();
    if(![writer.string isEqual:@"Open the file on the left"])return 29;
    [writer setSelectedRange:NSMakeRange(0,writer.string.length)];
    [writer deleteBackward:nil];
    if(writer.string.length || !s.output(false).empty())return 30;
    s.closeVoice();s.hear(token,i,"Open the folder on the left.","",true);
    if(!s.output().empty())return 31;
    discardTake();
    puts("Trailing word edits, growing speech and select-all delete passed");
    puts("Top edge, growth, tail scrolling, drag, edit, late recognition and external focus passed");
    return 0;
}
static int wireCheck(){
    auto &c=follow::link;
    if(engine.relay||c.socket||follow::active())return 70;
    if(!engine.start(48000))return 71;
    auto &s=engine.session;
    auto t=c.epoch=s.gate.token;
    auto a=s.voice(1);s.closeVoice();
    s.edit("File/Ω.swift",4);
    auto b=s.voice(9);s.closeVoice();
    s.hear(t,a,"Please open the reeforge project and check this","",false);
    s.hear(t,b,"And send it to me tomorrow","",false);
    auto chunk=[](NSString *key,NSString *line,bool done){
        follow::event(@{@"type":done?@"conversation.item.input_audio_transcription.completed":@"conversation.item.input_audio_transcription.delta",
                        @"item_id":key,done?@"transcript":@"delta":line});
    };
    auto ack=[&](unsigned slot,NSString *key){
        c.committing=slot;c.waiting=true;
        follow::event(@{@"type":@"input_audio_buffer.committed",@"item_id":key});
    };
    c.slots.push_back({unsigned(a),nil,{},0,false,false});
    chunk(@"first",@"Please open the Reforge project",false);
    chunk(@"first",@" and check",false);
    ack(a,@"first");
    c.slots.push_back({unsigned(b),nil,{},0,false,false});
    chunk(@"second",@"And send it to me tomorrow.",true);
    chunk(@"second",@"duplicate",false);
    chunk(@"first",@"Please open the Reforge project and check this.",true);
    ack(b,@"second");
    chunk(@"first",@"late",true);
    if(c.complete!=2||c.waiting||!c.slots.empty()||s.runs[1].follow.size()||s.runs[b].follow!="And send it to me tomorrow.")return 72;
    if(s.output(false)!="Please open the Reforge project and check this File/Ω.swift and send it to me tomorrow.")return 73;
    follow::event(@{@"type":@"error"});
    if(c.socket||engine.relay||c.epoch||!s.apply(Seal,t))return 74;
    if(!s.hear(t,a,s.runs[a].stable,"",true)||!s.hear(t,b,s.runs[b].stable,"",true)||!s.issue()||s.issue())return 75;
    if(s.output()!="Please open the Reforge project and check this File/Ω.swift and send it to me tomorrow.")return 76;
    hide();
    if(!engine.start(48000))return 77;
    c.epoch=s.gate.token;
    c.slots.push_back({0,nil,{},0,false,false});
    s.voice(0);
    chunk(@"unknown",@"unconfirmed",false);
    ack(0,@"different");
    if(c.epoch||s.runs[0].complete||!s.output(false).empty())return 78;
    discardTake();
    if(!engine.start(48000))return 79;
    mic=std::make_shared<Ingress<>>();mic->hz.store(44100);
    auto sink=receiver(mic);
    auto p=mic;
    engine.typed("Early insert");
    float silence[441]={};
    AudioBufferList list={1,{{1,sizeof(silence),silence}}};
    AudioTimeStamp at={};
    at.mHostTime=101;
    if(sink(&at,441,&list)||!stopAudio(true)||p->firstHost.load())return 80;
    if(engine.tape.frames!=441||engine.tape.hz!=44100||engine.tape.width!=441||!engine.tape.typing||s.output(false)!="Early insert")return 81;
    if(sink(nullptr,441,&list)||!p->drain([](auto){abort();}))return 82;
    discardTake();
    if(Timings::event(NAN,8)||Timings::event(0,8)||Timings::event(1,8)||Timings::event(9,8)||
        Timings::event(7.8,8)!=7.8)return 229;
    for(double invalid:{0.,1.,5.99,7.,double(NAN),double(INFINITY)}){
        Timings r{7,6.3};r.key=6.;r.input(6.065,invalid,6.31);
        if(r.render||r.mic!=6.31||r.requested!=6.065)return 230;
        r.input(6.065,6.15,6.34);
        if(r.render||r.mic!=6.31)return 231;
        auto menu=timingMenu(r);
        for(NSMenuItem *item in menu.itemArray)if([item.title containsString:@"timestamp"])return 232;
    }
    if(!engine.start(48000))return 233;
    auto command=CACurrentMediaTime();
    mic=std::make_shared<Ingress<>>();mic->hz.store(48000);
    takeClock={s.gate.token,command};takeClock.key=command-.3;
    mic->requested=takeClock.key+.065;
    auto other=receiver(mic);
    auto stamp=[AVAudioTime hostTimeForSeconds:takeClock.key+.126];
    at.mFlags=kAudioTimeStampHostTimeValid;at.mHostTime=stamp;
    if(other(&at,0,nullptr)||other(&at,441,&list))return 234;
    at.mHostTime+=10000;
    if(other(&at,441,&list)||!stopAudio(true))return 235;
    if(std::abs(takeClock.render-takeClock.key-.126)>.000001||takeClock.mic<command||takeClock.render>=command||
        takeClock.requested!=takeClock.key+.065||engine.tape.frames!=882)return 236;
    takeClock.display=command+.054;
    NSArray *names=[timingMenu(takeClock).itemArray valueForKey:@"title"];
    if(![names containsObject:@"Option down → audio timestamp   126.0 ms"]||
       ![names containsObject:@"Start → first Metal timestamp   54.0 ms"]||
       ![names containsObject:@"Option down → start   300.0 ms"])return 237;
    discardTake();
    if(takeClock.token||takeClock.render||takeClock.requested||takeClock.key||takeClock.release)return 238;
    puts("First input timestamp, primed audio, invalid times, missing host flag and stale event checks passed");
    puts("Offline event ordering, invalid IDs, duplicate completion, fallback and pre-audio typing passed");
    return 0;
}
static int gestureCheck(){
    auto down=[](unsigned k){optionFlags(k,NSEventModifierFlagOption,4.);};
    auto up=[](unsigned k,unsigned elapsed){optionFlags(k,0,4.+elapsed*.001);};
    auto prime=[](){
        priming=true;
        mic=std::make_shared<Ingress<>>();mic->hz.store(48000);
        float zero[480]={};mic->push(zero,480);
        lastAudio=CACurrentMediaTime();
        return mic;
    };
    for(unsigned k:{kVK_Option,kVK_RightOption}){
        auto first=engine.session.gate.token;
        down(k);
        auto p=prime();interruptOption();up(k,401);
        if(priming||mic||!p->ended()||live()||engine.session.gate.token!=first)return 110;
        optionFlags(k,NSEventModifierFlagOption|NSEventModifierFlagCommand,4.);up(k,81);
        down(k);up(k==kVK_Option?kVK_RightOption:kVK_Option,81);
        if(live()||engine.session.gate.token!=first)return 111;
        down(k);p=prime();up(k,299);
        if(!live()||priming||mic!=p||!panel.keyWindow||panel.firstResponder!=writer)return 112;
        [writer insertText:@"Tapping" replacementRange:NSMakeRange(NSNotFound,0)];
        down(k);interruptOption();up(k,415);
        if(!live())return 113;
        down(k);up(k,60);pump(.04);
        if(live()||mic||!p->ended()||panel.visible||![last isEqual:@"Tapping"]||engine.session.gate.phase!=Issued)return 114;
        down(k);p=prime();optionAction(true,false,300);
        if(!holding()||!live()||priming||mic!=p||!panel.visible||panel.keyWindow)return 115;
        engine.typed("Holding");up(k,300);up(k,303);pump(.04);
        if(live()||!p->ended()||panel.visible||![last isEqual:@"Holding"]||engine.session.gate.phase!=Issued)return 116;
        down(k);p=prime();optionAction(true,false,300);interruptOption();up(k,681);pump(.008);
        if(live()||!p->ended()||panel.visible||![last isEqual:@"Holding"]||engine.session.gate.phase!=Aborted)return 117;
        down(k);p=prime();optionAction(true,false,300);up(k,298);
        if(!live()||!panel.keyWindow||!p||holding())return 118;
        discardTake();
        auto count=revealed;
        down(k);p=prime();up(k,352);pump(.04);
        if(live()||!p->ended()||panel.visible||count!=revealed||engine.session.gate.phase!=Issued)return 119;
        down(k);up(k,8);auto current=engine.session.gate.token;
        press={Trigger::Pressed,current-1};optionAction(true,true,500);
        if(!live()||engine.session.gate.token!=current||mic)return 120;
        discardTake();
    }
    for(bool hold:{false,true}){
        auto base=CACurrentMediaTime()-.4;
        optionFlags(kVK_Option,NSEventModifierFlagOption,base);
        auto p=prime();
        if(hold)optionAction(true,false,300);else optionFlags(kVK_Option,0,base+.08);
        if(!live()||takeClock.key!=base||takeClock.release||takeClock.render)return 239;
        auto t=takeClock.token;
        engine.typed("Timing");
        if(!hold)optionFlags(kVK_Option,NSEventModifierFlagOption,base+.32);
        double end=CACurrentMediaTime();
        optionFlags(kVK_Option,0,end);
        pump(.04);
        auto &m=takeClock.token==t?takeClock:lastClock;
        if(live()||m.token!=t||m.key!=base||m.release!=end||m.render||m.mic<m.start||m.stop<end||!p->ended())return 240;
    }
    auto saved=last;
    for(unsigned i=0;i<3;i++){
        down(kVK_Option);auto p=prime();up(kVK_Option,85);
        auto noise=switches(48000,60+i,165+i*40);
        if(!live()||!p->push(noise.data(),unsigned(noise.size())))return 245;
        down(kVK_Option);up(kVK_Option,67);pump(.04);
        if(live()||panel.visible||finishing||engine.nativeOpens||!engine.streams.empty()||
           last!=saved||![notice isEqual:@"No speech detected"])return 246;
    }
    down(kVK_Option);auto p=prime();up(kVK_Option,82);
    auto &s=engine.session;
    if(!live()||s.voice(0)!=0||!s.hear(s.gate.token,0,"","Can we choose a better place",false))return 247;
    syncEditor();
    for(NSString *c in @[@"?",@" ",@"e",@"t",@"c"]){
        [writer insertText:c replacementRange:NSMakeRange(NSNotFound,0)];
        auto noise=switches(48000,75+[c characterAtIndex:0],168);
        if(!p->push(noise.data(),unsigned(noise.size()))||!drainInput()||!engine.tape.typing||
           !engine.streams.empty()||s.runs.size()!=2)return 248;
    }
    if(!s.hear(s.gate.token,0,"Can we choose a better place?","",true))return 249;
    syncEditor();
    if(![writer.string isEqual:@"Can we choose a better place? etc"]||!engine.tape.candidates)return 250;
    captureEditor(@"typing-noise");
    down(kVK_Option);up(kVK_Option,67);pump(.04);
    if(panel.visible||finishing||![last isEqual:@"Can we choose a better place? etc"])return 251;
    puts("Three silent Option takes and question mark + etc with generated key sounds passed");
    puts("Left and right Option tap, hold, release, interrupted primer, late keyup and stale release passed");
    return 0;
}
#include "dictionary_test.hpp"
#include "voice_test.hpp"
#include "edit_test.hpp"
static int hostcheck(){
    testing=true;
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [NSApp finishLaunching];
    panelSetup();
    panel.alphaValue=underlay.alphaValue=0;
    if(!engine.start(48000))return 2;
    place();syncEditor();
    NSRect origin=panel.frame;
    [panel orderFrontRegardless];[panel makeKeyWindow];
    if(![panel makeFirstResponder:writer]){puts("First responder failed");return 3;}
    pump(.05);
    printf("key=%i writer=%i size=%.0fx%.0f\n",panel.keyWindow,panel.firstResponder==writer,panel.frame.size.width,panel.frame.size.height);
    if(!panel.keyWindow||panel.firstResponder!=writer)return 4;
    [writer insertText:@"🧭/Foo.CPPX" replacementRange:NSMakeRange(NSNotFound,0)];
    [writer deleteBackward:nil];
    pump(.01);
    if(engine.session.output()!="🧭/Foo.CPP"){printf("writer: %s\n",engine.session.output().c_str());return 5;}
    if(!NSEqualRects(origin,panel.frame))return 6;
    [writer cancelOperation:nil];pump(.05);
    if(panel.visible||engine.session.gate.phase!=Aborted||engine.session.issue())return 7;
    if(!engine.start(48000))return 8;
    syncEditor();[panel orderFrontRegardless];[panel makeKeyWindow];[panel makeFirstResponder:writer];
    [writer insertText:@"Src/Hello.cpp" replacementRange:NSMakeRange(NSNotFound,0)];
    [writer insertNewline:nil];pump(.2);
    printf("target absent: stage=%u mode=%d copy=%s\n",engine.session.gate.phase,mode,last.UTF8String);
    if(panel.visible||mode!=Hold||![last isEqual:@"Src/Hello.cpp"]||engine.session.issue())return 9;
    hide();
    showDemo(); pump(.15);
    if(!demo||!panel.visible||panel.keyWindow||!NSEqualRects(origin,panel.frame))return 10;
    hide();
    if(engine.session.gate.token!=2)return 11;
    if(int code=interactionCheck())return code;
    if(int code=wireCheck())return code;
    {
        diagnostics::Fixture fixture;
        if(int code=gestureCheck())return code;
        diagnostics::flush();
        std::vector<diagnostics::Row> rows;
        if(!diagnostics::readRows(rows)||rows.size()<2||rows.front().editCount!=5||rows.front().restarts||
           !rows.front().editGateHits||rows[1].result!=diagnostics::Empty)return 218;
        for(int i=0;i<3;i++){
            start();if(!live())return 219;
            mic=std::make_shared<Ingress<>>();mic->hz.store(48000);
            if(i==1){float z[480]={};mic->push(z,480);}
            if(i==2)discardTake();else{finish();pump(.05);}
        }
        diagnostics::flush();rows.clear();
        if(!diagnostics::readRows(rows)||rows.size()<3||rows[0].result!=diagnostics::Cancelled||
           rows[1].result!=diagnostics::Empty||rows[1].drainedFrames!=480||rows[1].peakPpm||
           rows[2].result!=diagnostics::Empty||rows[2].capturedFrames||rows[2].inputMs!=-1)return 220;
        fixtureAuth=AVAuthorizationStatusDenied;start();fixtureAuth=AVAuthorizationStatusAuthorized;
        auto token=engine.session.gate.token;engine.session.gate.token=~0ULL;
        start();engine.session.gate.token=token;
        diagnostics::flush();rows.clear();
        if(!diagnostics::readRows(rows)||rows.size()<2||rows.front().result!=diagnostics::EngineFailure||
           rows[1].result!=diagnostics::Permission||rows[1].permission!=AVAuthorizationStatusDenied||
           rows[1].take!=-1||rows.front().drainedFrames!=-1)return 227;
        puts("Pre-token permission denied and engine start failure passed");
        puts("Signed host diagnostics: no first buffer, zero signal, cancel and typing noise passed");
    }
    if(int code=diagnostics::check())return code;
    if(int code=revisionCheck())return code;
    if(int code=dictionaryCheck())return code;
    if(int code=voiceCheckTests())return code;
    printf("Panel, editor, Backspace, Escape, Return and no-target fallback passed\n");
    return 0;
}
#include "profile.hpp"
#include "delivery_test.hpp"
#include "pacing_test.hpp"
#include "recovery_test.hpp"
#endif
int main(int argc,const char **argv){
    @autoreleasepool{
        if(argc==2&&!strcmp(argv[1],"--version")){
            auto info=NSBundle.mainBundle.infoDictionary;
            printf("Yap %s (%s)\n",[info[@"CFBundleShortVersionString"] UTF8String],[info[@"CFBundleVersion"] UTF8String]);
            return 0;
        }
        if((argc==2||argc==3)&&!strcmp(argv[1],"--audio"))return recovery::lookup(argc==3?@(argv[2]):nil);
        if(argc>=2&&!strcmp(argv[1],"--takes")){diagnostics::prefs=NSUserDefaults.standardUserDefaults;return diagnostics::cli(argc-2,argv+2);}
        [NSApplication sharedApplication];
#if YAP_DISTRIBUTION
        if(!appearance())return 46;
        if(argc>1&&!strncmp(argv[1],"--",2))return 64;
#else
        if(argc==3&&!strcmp(argv[1],"--bake"))return storeFaces(@(argv[2]))?0:48;
        if(!appearance())return 46;
        if(argc>1&&!local::forTest(engine))return 47;
        if(argc==5&&!strcmp(argv[1],"--recovery-test"))return recovery::verifyHost(@(argv[2]),@(argv[3]),!strcmp(argv[4],"read"));
        if(argc==3&&!strcmp(argv[1],"--pacing"))return pacingTest(@(argv[2]));
        if(argc==2&&!strcmp(argv[1],"--summon"))return profile::summon();
        if(argc==2&&!strcmp(argv[1],"--costs"))return profile::costs();
        if(argc==2&&!strcmp(argv[1],"--fixture"))return fixture();
        if(argc==2&&!strcmp(argv[1],"--speech-receiver")){spokenFixture=@"receiver";return fixture();}
        if(argc==4&&!strcmp(argv[1],"--speech-latency")){
            spokenFixture=@(argv[2]);latency=true;
            if(!strcmp(argv[3],"native")){
                local::prepare(engine,true);
                auto deadline=CACurrentMediaTime()+30;
                while(local::loading&&CACurrentMediaTime()<deadline)pump(.01);
                if(!local::ready)return 47;
            }
            return deliveryTest();
        }
        if(argc==2&&!strcmp(argv[1],"--latency")){latency=true;return deliveryTest();}
        if(argc==2&&!strcmp(argv[1],"--delivery"))return deliveryTest();
        if(argc==2&&!strcmp(argv[1],"--backend")){
            follow::configure();
            printf("Live correction available: %d\n",follow::active());
            return 0;
        }
        if(argc==2&&!strcmp(argv[1],"--access")){
            printf("Accessibility available to this process: %d\n",AXIsProcessTrusted());
            return 0;
        }
        if(argc==2&&!strcmp(argv[1],"--voice-info"))return readings::inspect();
        if((argc==2&&!strcmp(argv[1],"--voice-check"))||(argc==3&&!strcmp(argv[1],"--voice-pair"))){
            testing=true;[NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];[NSApp finishLaunching];
            panelSetup();panel.alphaValue=underlay.alphaValue=0;
            int code=voiceCheckTests(argc==3?@(argv[2]):nil);
            if(code)printf("Voice Check failed %d\n",code);
            return code;
        }
        if(argc==2&&!strcmp(argv[1],"--dictionary-info")){
            if(!terms::load(terms::location()))return 169;
            printf("Dictionary contains %zu built-in spellings and %zu personal entries\n",standardDictionary().rules.size(),engine.session.dictionary->personal);
            return 0;
        }
        if(argc==2&&!strcmp(argv[1],"--dictionary-check")){
            testing=true;[NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];[NSApp finishLaunching];
            int code=dictionaryCheck();
            if(code)printf("Dictionary check failed %d\n",code);
            return code;
        }
        if(argc==2&&!strcmp(argv[1],"--hostcheck"))return hostcheck();
        if(argc==3&&!strcmp(argv[1],"--icon")){icon(@(argv[2]));return 0;}
        if(argc==3&&!strcmp(argv[1],"--shots"))return shots(@(argv[2]));
        if(argc==5&&!strcmp(argv[1],"--film"))return replay(@(argv[2]),@(argv[3]),@(argv[4]));
        if(argc==4&&!strcmp(argv[1],"--replay"))return replay(@(argv[2]),@(argv[3]));
#endif
        if([NSRunningApplication runningApplicationsWithBundleIdentifier:NSBundle.mainBundle.bundleIdentifier].count>1)return 0;
        diagnostics::setup(NSUserDefaults.standardUserDefaults);
        __attribute__((objc_precise_lifetime)) App *app=[App new];NSApp.delegate=app;[NSApp run];(void)app;return 0;
    }
}
