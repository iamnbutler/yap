#pragma once
#include "voice.hpp"
namespace readings {
static NSURL* location(){return [terms::location().URLByDeletingLastPathComponent URLByAppendingPathComponent:@"VoiceCheck.json"];}
static NSString *encode(const voice::Study &s){
    auto a=[NSMutableArray arrayWithCapacity:50];
    for(auto& r:s.rows){
        auto v=r.score;
        [a addObject:@[@(unsigned(r.state)),@(v.reads),@(v.words),@(v.base),@(v.local),@(v.delivered),
            @(v.first),@(v.tail),@(v.exact),@(v.terms),@(v.named)]];
    }
    auto b=[NSJSONSerialization dataWithJSONObject:@[@1,@(s.page),a] options:0 error:nil];
    return [[NSString alloc]initWithData:b encoding:NSUTF8StringEncoding];
}
static bool decode(NSString *text,voice::Study &s){
    if(!text)return false;
    if(!text.length){s={};return true;}
    id parsed=[NSJSONSerialization JSONObjectWithData:[text dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
    if(![parsed isKindOfClass:NSArray.class]||[parsed count]!=3)return false;
    NSArray *top=parsed;
    if(![top[0] isEqual:@1]||![top[1] isKindOfClass:NSNumber.class]||![top[2] isKindOfClass:NSArray.class]||[top[2] count]!=50)return false;
    voice::Study next;
    next.page=[top[1] unsignedIntValue];if(next.page>=50||[top[1] doubleValue]!=next.page)return false;
    NSArray *rows=top[2];
    for(unsigned k=0;k<50;k++){
        NSArray *r=rows[k];
        if(![r isKindOfClass:NSArray.class]||r.count!=11)return false;
        unsigned a[11];
        for(unsigned j=0;j<11;j++){
            if(![r[j] isKindOfClass:NSNumber.class]||[r[j] integerValue]<0||[r[j] doubleValue]>1000000||[r[j] doubleValue]!=[r[j] unsignedIntValue])return false;
            a[j]=[r[j] unsignedIntValue];
        }
        if(a[0]>unsigned(voice::State::Skipped)||a[1]>1||a[6]>1||a[7]>1||a[8]>1||a[9]>1||a[10]>a[9])return false;
        if(bool(a[1])!=(a[0]==1||a[0]==2))return false;
        if(a[1]&&(a[2]!=voice::tokens(voice::list[k].text).size()||a[9]!=!voice::list[k].term.empty()))return false;
        if(!a[1]&&std::any_of(a+2,a+11,[](auto v){return v!=0;}))return false;
        next.rows[k]={static_cast<voice::State>(a[0]),{a[1],a[2],a[3],a[4],a[5],a[6],a[7],a[8],a[9],a[10]}};
    }
    s=next;return true;
}
static NSString* row(NSString* group,voice::Score r){
    if(!r.words)return [NSString stringWithFormat:@"%-19s     —",group.UTF8String];
    return [NSString stringWithFormat:@"%-19s %4u %6u %6u %6u %6u %6.1f%%",group.UTF8String,r.reads,r.words,r.base,r.local,r.delivered,100.*r.delivered/r.words];
}
static NSString* report(const voice::Study& s){
    auto all=s.total();
    auto out=[NSMutableString stringWithString:@"Set                 Read  Words    Raw  Terms  Final    WER\n"];
    for(int i=0;i<5;i++)[out appendFormat:@"%@\n",row(ns(string(voice::groups[i])),s.total(i))];
    [out appendFormat:@"\n%@\n%@\n%@\n",row(@"All readings",all),row(@"Development",s.total(-1,0)),row(@"Held out",s.total(-1,1))];
    if(all.reads)[out appendFormat:@"\nFirst word misses %u    Last word misses %u\nExact sentences %u/%u    Exact names %u/%u",all.first,all.tail,all.exact,all.reads,all.named,all.terms];
    return out;
}
static int inspect(){
    voice::Study s;
    if(!decode(terms::read(location(),true),s))return 171;
    printf("%s\n",report(s).UTF8String);return 0;
}
}
@interface VoiceWindow : NSWindowController<NSWindowDelegate>{
@public
    voice::Study study;
    Token pendingTake;
    unsigned line;
    bool summary;
}
@property(strong) NSURL *file;
@property(copy) NSString *prior;
@property(strong) NSPopUpButton *group;
@property(strong) NSTextField *count;
@property(strong) NSTextField *cue;
@property(strong) NSTextField *headline;
@property(strong) NSTextField *heard;
@property(strong) NSTextField *score;
@property(strong) NSTextField *privacy;
@property(strong) NSTextField *metrics;
@property(strong) NSProgressIndicator *progress;
@property(strong) NSButton *omit;
@property(strong) NSButton *previous;
@property(strong) NSButton *next;
@property(strong) NSButton *showTotals;
@property(strong) NSButton *record;
@property(strong) NSButton *exportScores;
@property(strong) NSButton *reset;
@property BOOL failedSave;
-(instancetype)initAt:(NSURL*)url;
-(void)displayPrompt;
-(void)received:(NSString*)text;
-(void)begin:(Token)take;
-(void)interrupted:(NSString*)reason;
-(void)chooseIndex:(unsigned)index;
-(void)persist;
@end
static VoiceWindow *checkWindow;
static bool studyActive(){return checkWindow&&checkWindow.window.visible;}
static bool studyBlocked(){return studyActive()&&(checkWindow->summary||checkWindow.window.attachedSheet!=nil);}
@implementation VoiceWindow
-(instancetype)initAt:(NSURL*)url{
    auto w=[[NSWindow alloc]initWithContentRect:NSMakeRect(0,0,626,416)
        styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
    if(!(self=[super initWithWindow:w]))return nil;
    w.title=@"Yap Voice Check";w.delegate=self;w.releasedWhenClosed=NO;
    auto v=w.contentView;
    self.file=url;self.prior=terms::read(url,true);self.failedSave=!readings::decode(self.prior,study);
    if(self.failedSave)self.prior=nil;
    auto label=[v](NSRect frame,NSFont *font,bool secondary=true){
        auto f=[NSTextField wrappingLabelWithString:@""];
        f.font=font;f.frame=frame;
        f.textColor=secondary?NSColor.secondaryLabelColor:NSColor.labelColor;
        [v addSubview:f];return f;
    };
    auto mono=[](CGFloat n){return [NSFont monospacedSystemFontOfSize:n weight:NSFontWeightRegular];};
    auto button=[&](NSString *title,SEL action,CGFloat x,CGFloat width){
        auto b=[NSButton buttonWithTitle:title target:self action:action];
        b.frame=NSMakeRect(x,17,width,34);
        [v addSubview:b];return b;
    };
    self.group=[[NSPopUpButton alloc]initWithFrame:NSMakeRect(20,365,205,32) pullsDown:NO];
    for(unsigned i=0;i<5;i++)[self.group addItemWithTitle:[NSString stringWithFormat:@"%u  ·  %@",i+1,ns(string(voice::groups[i]))]];
    self.group.target=self;self.group.action=@selector(changeGroup:);
    [v addSubview:self.group];
    self.count=label(NSMakeRect(232,370,367,22),mono(12));self.count.alignment=NSTextAlignmentRight;
    self.progress=[[NSProgressIndicator alloc]initWithFrame:NSMakeRect(24,350,578,7)];
    self.progress.indeterminate=NO;self.progress.minValue=0;self.progress.maxValue=10;self.progress.controlSize=NSControlSizeSmall;
    [v addSubview:self.progress];
    self.cue=label(NSMakeRect(25,308,577,32),[NSFont systemFontOfSize:13]);
    self.headline=label(NSMakeRect(23,202,580,105),[NSFont systemFontOfSize:26 weight:NSFontWeightMedium],false);
    self.heard=label(NSMakeRect(25,149,575,51),[NSFont systemFontOfSize:15],false);
    self.heard.maximumNumberOfLines=3;self.heard.lineBreakMode=NSLineBreakByTruncatingTail;
    self.score=label(NSMakeRect(25,120,578,24),mono(12));
    self.omit=[NSButton checkboxWithTitle:@"I rephrased this line" target:self action:@selector(label:)];
    self.omit.frame=NSMakeRect(22,97,229,23);[v addSubview:self.omit];
    self.privacy=label(NSMakeRect(24,52,579,39),[NSFont systemFontOfSize:12]);
    self.previous=button(@"Back",@selector(back:),175,79);
    self.next=button(@"Next",@selector(forward:),492,111);
    self.showTotals=button(@"View Scores",@selector(results:),20,129);
    self.record=button(@"Record",@selector(recordNow:),367,116);
    self.next.keyEquivalent=@"\r";self.next.keyEquivalentModifierMask=0;
    self.exportScores=button(@"Copy Scores",@selector(copyTable:),483,120);
    self.reset=button(@"Reset Scores…",@selector(resetStudy:),184,138);
    self.metrics=label(NSMakeRect(24,91,579,308),mono(14),false);self.metrics.selectable=YES;
    [self displayPrompt];[w center];
    return self;
}
-(void)persist{
    auto data=readings::encode(study);
    if([self.prior isEqual:data])return;
    self.failedSave=!terms::store(self.file,data,self.prior);
    if(!self.failedSave)self.prior=data;
}
-(void)displayPrompt{
    bool busy=pendingTake!=0;
    for(NSView *view in @[self.count,self.group,self.cue,self.headline,self.heard,self.progress,self.previous,self.record,self.next,self.omit,self.score])view.hidden=summary;
    self.metrics.hidden=self.exportScores.hidden=self.reset.hidden=!summary;
    self.showTotals.title=summary?@"Back to Reading":@"View Scores";self.showTotals.enabled=!busy;
    auto i=study.page;
    auto &r=study.rows[i];
    if(summary){
        self.metrics.stringValue=readings::report(study);
        self.privacy.stringValue=@"Raw, Terms and Final count word errors on the same take. WER is the final word error rate. Rephrased, edited and skipped lines are excluded.";
    }else{
        self.group.enabled=self.previous.enabled=self.next.enabled=!busy;
        self.previous.enabled=!busy&&i>0;
        [self.group selectItemAtIndex:i/10];
        self.cue.stringValue=ns(string(voice::tips[i/10]));
        self.headline.stringValue=ns(string(voice::list[i].text));
        self.count.stringValue=[NSString stringWithFormat:@"Line %u of 10    ·    %u of 50 scored",i%10+1,study.total().reads];
        self.progress.doubleValue=i%10+1;
        self.record.title=busy?@"Finish":r.state==voice::State::Empty?@"Record":@"Try Again";
        self.record.enabled=!busy||live();
        self.next.title=i==49?@"Scores":r.state==voice::State::Empty?@"Skip":i%10==9?@"Next Set":@"Next";
        self.omit.state=r.state==voice::State::Rephrased?NSControlStateValueOn:NSControlStateValueOff;
        self.omit.enabled=!busy&&(study.measured(i)||r.state==voice::State::Rephrased);
        auto totals=study.total(int(i/10));
        if(busy)self.score.stringValue=@"Finish with Option or click Finish.";
        else if(r.state==voice::State::Edited)self.score.stringValue=@"Edited during recording. Excluded from scores.";
        else if(r.state==voice::State::Rephrased)self.score.stringValue=@"Excluded from scores. You can try this line again.";
        else if(study.measured(i))self.score.stringValue=[NSString stringWithFormat:@"%u %@ in %u words   ·   Set WER %.1f%%",r.score.delivered,r.score.delivered==1?@"error":@"errors",r.score.words,100.*totals.delivered/totals.words];
        else self.score.stringValue=@"Tap Option to start and finish, or hold to talk.";
        auto path=follow::requested&&follow::credential.length?@"Speech goes to OpenAI.":@"Speech stays on this Mac.";
        self.privacy.stringValue=[NSString stringWithFormat:@"Option records here while this window is open. %@\nOnly scores and progress are saved locally. Close to return to dictation.",path];
    }
    if(self.failedSave)self.privacy.stringValue=[NSString stringWithFormat:@"Cannot save progress. Copy your scores before quitting.\n%@",follow::requested&&follow::credential.length?@"Speech goes to OpenAI. Close to return to dictation.":@"Speech stays on this Mac. Close to return to dictation."];
}
-(void)chooseIndex:(unsigned)i{
    if(pendingTake||i>=std::size(voice::list))return;
    study.page=i;self.heard.stringValue=@"";
    [self persist];[self displayPrompt];
}
-(void)changeGroup:(id)sender{
    unsigned n=unsigned(self.group.indexOfSelectedItem)*10;
    while(n%10<9&&study.rows[n].state!=voice::State::Empty)++n;
    [self chooseIndex:n];
}
-(void)recordNow:(id)sender{if(!summary&&(!pendingTake||live()))toggle();}
-(void)back:(id)sender{if(study.page)[self chooseIndex:study.page-1];}
-(void)forward:(id)sender{
    if(pendingTake||summary)return;
    auto &r=study.rows[study.page];if(r.state==voice::State::Empty)r.state=voice::State::Skipped;
    if(study.page==49){[self persist];[self results:self];return;}
    [self chooseIndex:study.page+1];
}
-(void)label:(id)sender{
    if(!pendingTake&&study.label(study.page,self.omit.state==NSControlStateValueOn)){[self persist];[self displayPrompt];}
}
-(void)results:(id)sender{if(!pendingTake){summary=!summary;[self displayPrompt];}}
-(void)copyTable:(id)sender{
    auto p=NSPasteboard.generalPasteboard;[p clearContents];[p setString:readings::report(study) forType:NSPasteboardTypeString];
}
-(void)resetStudy:(id)sender{
    auto alert=[NSAlert new];alert.messageText=@"Reset all 50 scores?";alert.informativeText=@"This removes the local scores and returns to the first line.";
    [alert addButtonWithTitle:@"Cancel"];[alert addButtonWithTitle:@"Reset"];
    [alert beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse response){
        if(response!=NSAlertSecondButtonReturn||pendingTake)return;
        study={};summary=false;[self chooseIndex:0];
    }];
}
-(void)begin:(Token)t{
    pendingTake=t;line=study.page;summary=false;
    self.heard.stringValue=@"Listening…";[self displayPrompt];
}
-(void)received:(NSString*)text{
    auto &s=engine.session;
    if(pendingTake!=s.gate.token||line!=study.page||line>=50)return;
    study.receive(line,s,utf(text));pendingTake=0;
    self.heard.stringValue=text.length?text:@"No words detected. Try the same line again.";
    [self persist];[self displayPrompt];
}
-(void)interrupted:(NSString*)reason{
    pendingTake=0;self.heard.stringValue=reason;[self displayPrompt];
}
-(void)windowWillClose:(NSNotification*)n{
    interruptOption();
    if(pendingTake)discardTake();
    self.heard.stringValue=@"";
}
@end
static void beganReading(Token t){[checkWindow begin:t];}
static void cancelReading(NSString *why){
    practice=0;
    [checkWindow interrupted:why];
}
static void finishedReading(Token t,NSString *text){
    bool shown=studyActive()&&checkWindow->pendingTake==t&&checkWindow->line==checkWindow->study.page;
    auto result=review(practice,t,shown?checkWindow->line:50,shown,engine.session.gate.phase==Issued);
    if(result==CheckResult::Score)[checkWindow received:text];
    else [checkWindow interrupted:@"Reading changed. Please try again."];
    practice=0;settle(Done);
}
