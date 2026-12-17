#pragma once
#include "voice.hpp"
namespace readings {
static NSURL* location(){return [terms::location().URLByDeletingLastPathComponent URLByAppendingPathComponent:@"VoiceCheck.json"];}
static NSString *encode(const voice::Study &s){
    auto a=[NSMutableArray arrayWithCapacity:50];
    for(auto& r:s.rows){
        auto v=r.score;auto measure=r.sample;
        [a addObject:@[@(unsigned(r.state)),@(v.reads),@(v.words),@(v.base),@(v.local),@(v.delivered),
            @(v.first),@(v.tail),@(v.exact),@(v.terms),@(v.named),
            @(measure.build),@(measure.source),@(measure.cloud),@(measure.audio),@(measure.level),@(measure.first),@(measure.finish),@(measure.apple),@(measure.elapsed),@(measure.onset),@(measure.drain),@(measure.entry),@(measure.remote),@(measure.lag)]];
    }
    auto b=[NSJSONSerialization dataWithJSONObject:@[@5,@(s.page),a] options:0 error:nil];
    return [[NSString alloc]initWithData:b encoding:NSUTF8StringEncoding];
}
static bool decode(NSString *text,voice::Study &s){
    if(!text)return false;
    if(!text.length){s={};return true;}
    id parsed=[NSJSONSerialization JSONObjectWithData:[text dataUsingEncoding:NSUTF8StringEncoding] options:0 error:nil];
    if(![parsed isKindOfClass:NSArray.class]||[parsed count]!=3)return false;
    NSArray *top=parsed;
    auto number=[](id x){return [x isKindOfClass:NSNumber.class]&&CFGetTypeID((__bridge CFTypeRef)x)!=CFBooleanGetTypeID();};
    if(!number(top[0])||!number(top[1]))return false;
    unsigned width=[top[0] isEqual:@5]?25:[top[0] isEqual:@4]?23:[top[0] isEqual:@3]?22:[top[0] isEqual:@2]?20:[top[0] isEqual:@1]?11:0;
    if(!width||![top[2] isKindOfClass:NSArray.class]||[top[2] count]!=50)return false;
    voice::Study next;
    next.page=[top[1] unsignedIntValue];if(next.page>=50||[top[1] doubleValue]!=next.page)return false;
    NSArray *rows=top[2];
    for(unsigned k=0;k<50;k++){
        NSArray *r=rows[k];
        if(![r isKindOfClass:NSArray.class]||r.count!=width)return false;
        unsigned a[25]{};
        for(unsigned j=0;j<width;j++){
            if(!number(r[j])||[r[j] integerValue]<0||[r[j] doubleValue]>1000000||[r[j] doubleValue]!=[r[j] unsignedIntValue])return false;
            a[j]=[r[j] unsignedIntValue];
        }
        if(a[0]>unsigned(voice::State::Skipped)||a[1]>1||a[6]>1||a[7]>1||a[8]>1||a[9]>1||a[10]>a[9])return false;
        if(bool(a[1])!=(a[0]==1||a[0]==2))return false;
        if(a[1]&&(a[2]!=voice::tokens(voice::list[k].text).size()||a[9]!=!voice::list[k].term.empty()))return false;
        if(!a[1]&&std::any_of(a+2,a+11,[](auto v){return v!=0;}))return false;
        next.rows[k]={static_cast<voice::State>(a[0]),{a[1],a[2],a[3],a[4],a[5],a[6],a[7],a[8],a[9],a[10]},
            {a[11],a[12],a[13],a[14],a[15],a[16],a[17],a[18],a[19],a[20],a[21],a[22],a[23],a[24]}};
        if(!next.rows[k].sample.valid(a[1]))return false;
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
    unsigned count[4]{},missed[4]{};
    for(unsigned i=0;i<s.rows.size();++i)if(s.measured(i)){
        const auto &r=s.rows[i];auto v=r.sample.entry;
        if(v>=voice::Early&&v<=voice::Unknown){++count[v];missed[v]+=r.score.first;}
    }
    if(count[1]||count[2]||count[3]){
        auto part=[&](unsigned i){
            return count[i]?[NSString stringWithFormat:@"%u/%u",missed[i],count[i]]:@"—";
        };
        [out appendFormat:@"\n\nFirst word misses by first strong sound\nFirst 40 ms %@     Later %@     Unclear %@",part(1),part(2),part(3)];
    }
    return out;
}
static NSString *paired(const voice::Study& s){
    struct Row{unsigned n=0,words=0,apple=0,raw=0,final=0;};
    Row table[6],cloud;
    std::vector<unsigned> apple,native,level,first,finish,onset,drain,lag;
    unsigned observed=0,available=0,assisted=0,attempts=0,primary=0;
    for(unsigned i=0;i<50;++i){
        if(!s.measured(i))continue;
        auto &r=s.rows[i];
        auto m=r.sample;
        if(!m.build)continue;
        ++observed;
        if(m.level)level.push_back(m.level-1);
        if(m.first)first.push_back(m.first-1);
        if(m.finish)finish.push_back(m.finish-1);
        if(m.onset)onset.push_back(m.onset-1);
        if(m.drain)drain.push_back(m.drain-1);
        if(m.remote&&m.lag){
            ++cloud.n;cloud.words+=r.score.words;
            cloud.raw+=m.remote-1;cloud.final+=r.score.delivered;
            lag.push_back(m.lag-1);
        }
        if(m.cloud)++attempts;
        if(m.cloud>=2)++available;
        if(m.cloud==3)++assisted;
        if(m.source==2)++primary;
        if(m.source!=2||!m.apple)continue;
        apple.push_back(m.elapsed-1);native.push_back(m.finish-1);
        for(unsigned k:{i/10,5u}){
            auto &e=table[k];++e.n;
            e.words+=r.score.words;e.apple+=m.apple-1;
            e.raw+=r.score.base;e.final+=r.score.delivered;
        }
    }
    auto median=[](auto& v,bool db=false)->NSString*{
        if(v.empty())return @"—";
        std::sort(v.begin(),v.end());
        double p=(v[(v.size()-1)/2]+v[v.size()/2])*.5;
        return [NSString stringWithFormat:db?@"−%.0f dBFS":@"%.0f ms",p];
    };
    auto out=[NSMutableString stringWithString:@"Same recording      Reads   Words   Apple   Parakeet   Final\n"];
    for(int i=0;i<6;++i){
        const auto &r=table[i];
        const char* name=i==5?"All pairs":voice::groups[i].data();
        if(!r.n)[out appendFormat:@"%-19s     —\n",name];
        else [out appendFormat:@"%-19s %5u %7u %7u %10u %7u\n",name,r.n,r.words,r.apple,r.raw,r.final];
    }
    if(apple.size())[out appendFormat:@"\nMedian after stop    Apple %@    Yap ready %@\n",median(apple),median(native)];
    else [out appendString:@"\nNo pairs yet. Read with Parakeet to compare.\n"];
    [out appendFormat:@"\nMeasured %u    Parakeet %u    Paired %u\n",observed,primary,table[5].n];
    [out appendFormat:@"Level %@    Read → words %@    Finish %@\n",median(level,true),median(first),median(finish)];
    if(drain.size())[out appendFormat:@"Option → audio %@ (%zu)    Option → read %@ (%zu)\n",median(onset),onset.size(),median(drain),drain.size()];
    [out appendFormat:@"Cloud on %u    Draft received %u    Changed %u",attempts,available,assisted];
    if(cloud.n)[out appendFormat:@"\n\nOpenAI final replies %u    After stop %@\nErrors on %u words    OpenAI %u    Yap %u",cloud.n,median(lag),cloud.words,cloud.raw,cloud.final];
    return out;
}
static NSString *both(const voice::Study& s){
    return [NSString stringWithFormat:@"%@\n\n%@",report(s),paired(s)];
}
#if !YAP_DISTRIBUTION
static int inspect(){
    voice::Study s;
    if(!decode(terms::read(location(),true),s))return 171;
    printf("%s\n",both(s).UTF8String);return 0;
}
#endif
}
@interface VoiceWindow : NSWindowController<NSWindowDelegate>{
@public
    voice::Study study;
    Token pendingTake;
    unsigned line;
    bool summary,comparison;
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
@property(strong) NSButton *compare;
@property(strong) NSButton *exportScores;
@property(strong) NSButton *reset;
@property BOOL failedSave;
-(instancetype)initAt:(NSURL*)url;
-(void)displayPrompt;
-(void)persist;
-(void)received:(NSString*)text;
-(void)begin:(Token)take;
-(void)interrupted:(NSString*)reason;
-(void)chooseIndex:(unsigned)index;
@end
static VoiceWindow *checkWindow;
static bool studyActive(){return checkWindow&&checkWindow.window.visible;}
static bool studyBlocked(){return studyActive()&&(checkWindow->summary||checkWindow.window.attachedSheet!=nil);}
namespace readings {
struct Reference {
    Token take=0;
    unsigned line=0,errors=0,elapsed=0;
    bool posted=false,online=false;
    unsigned cloudErrors=0,cloudLag=0;
    double stop=0;
    void *stream=nullptr;
};
static Reference reference;
static void release(){
    auto p=std::exchange(reference,Reference{});
    if(p.stream){
        speech_end(p.stream,true);
        speech_drop(p.stream);
    }
}
static unsigned milliseconds(double duration){
    if(!std::isfinite(duration)||duration<0)return 0;
    return 1+unsigned(lround(std::min(999.,duration)*1000.));
}
struct PendingScore {
    Token take=0;
    unsigned line=0,errors=0;
    double stop=0;
    bool committed=false;
    NSString *item=nil;
    NSURLSession *session=nil;
    NSURLSessionWebSocketTask *socket=nil;
};
static PendingScore scoring;
static void closeScore(){
    auto p=std::exchange(scoring,PendingScore{});
    [p.socket cancel];
    [p.session invalidateAndCancel];
}
static unsigned cost(unsigned line,const string& result){
    auto want=voice::tokens(voice::list[line].text);
    return 1+voice::errors(want,voice::tokens(spoken(result)));
}
static unsigned age(double stop){
    double elapsed=CACurrentMediaTime()-stop;
    return stop>0&&elapsed>=0&&elapsed<2?unsigned(elapsed*1e6):scoreLimit;
}
static Receipt applyScore(const PendingScore& p,voice::Readout& row,bool sealed,unsigned elapsed){
    auto &m=row.sample;
    auto result=remoteReading(engine.session.gate,p.take,p.line,studyActive(),follow::active(),
        row.state==voice::State::Read&&row.score.reads&&m.build&&m.cloud,m.remote,sealed,
        p.item.length>0,p.committed,p.errors,elapsed);
    if(result==Receipt::Score){
        m.remote=p.errors;m.lag=1+(elapsed+500)/1000;
    }
    return result;
}
static void scoreCloud(voice::Readout &row,const Session& s){
    auto &r=reference;
    auto &c=follow::link;
    if(!r.online||!r.take||r.take!=practice||r.take!=s.gate.token||r.take!=c.epoch||r.line>=50||
       !c.socket||!c.session||!c.ready||!s.edits.empty()||s.runs.size()!=1||s.runs.front().typed)return;
    PendingScore p{r.take,r.line,0,takeClock.stop};
    if(r.cloudErrors&&c.complete==1&&c.retired.size()==1&&c.slots.empty()&&c.pending.empty()&&
       !c.bytes&&c.current==-1&&!c.waiting&&c.committing==-1){
        p.item=ns(*c.retired.begin());p.committed=true;p.errors=r.cloudErrors;
        applyScore(p,row,true,r.cloudLag);
        return;
    }
    if(!c.retired.empty()||c.slots.size()!=1)return;
    auto &slot=c.slots.front();
    if(slot.slot||c.complete!=unsigned(slot.complete)||c.committing!=(c.waiting?0:-1))return;
    p.committed=slot.closed;p.item=slot.identifier;
    if(slot.complete)p.errors=cost(p.line,slot.text);
    bool sealed=sealedReading(unsigned(c.slots.size()),unsigned(c.pending.size()),c.bytes,c.current!=-1,slot.closed,c.waiting);
    if(applyScore(p,row,sealed,age(p.stop))!=Receipt::Listen)return;
    p.socket=c.socket;p.session=c.session;
    c.socket=nil;c.session=nil;engine.relay=nullptr;
    scoring=std::move(p);
    Token take=r.take;
    later(std::max(0.,takeClock.stop+2-CACurrentMediaTime()),^{if(scoring.take==take)closeScore();});
}
static bool response(NSDictionary *v){
    auto &p=scoring;
    if(!p.take||!checkWindow||p.line>=50||!studyActive()||p.take!=engine.session.gate.token||
        !follow::active()||!checkWindow->study.measured(p.line)||age(p.stop)>=scoreLimit)return false;
    NSString *type=v[@"type"];
    if(![type isKindOfClass:NSString.class]||[type isEqual:@"error"]||[type hasSuffix:@"transcription.failed"])return false;
    bool ack=[type isEqual:@"input_audio_buffer.committed"];
    bool done=[type isEqual:@"conversation.item.input_audio_transcription.completed"];
    bool delta=[type isEqual:@"conversation.item.input_audio_transcription.delta"];
    if(!ack&&!done&&!delta)return true;
    NSString *item=v[@"item_id"];
    if(!follow::identifier(item)||(p.item&&![p.item isEqual:item]))return false;
    p.item=item;
    if(ack){
        if(p.committed)return false;
        p.committed=true;
    }
    if(done){
        NSString *text=v[@"transcript"];
        if(p.errors||!follow::transcript(text))return false;
        p.errors=cost(p.line,utf(text));
    }
    auto result=applyScore(p,checkWindow->study.rows[p.line],true,age(p.stop));
    if(result==Receipt::Score){
        [checkWindow persist];
        if(checkWindow->summary&&checkWindow->comparison)[checkWindow displayPrompt];
    }
    return result==Receipt::Listen;
}
static void sampled(voice::Readout& row,const Session& s,const string& result){
    auto &r=reference;
    if(!row.score.reads||r.take!=s.gate.token||r.line>=50){release();return;}
    auto &m=row.sample;
    m.build=std::max(1,[NSBundle.mainBundle.infoDictionary[@"CFBundleVersion"] intValue]);
    m.source=engine.nativeFinals?2:!s.runs.empty()?1:0;
    m.cloud=r.online?1:0;
    if(!s.runs.empty()&&!s.runs[0].follow.empty()){
        auto plain=s;
        for(auto &v:plain.runs)v.follow.clear();
        m.cloud=plain.output()==result?2:3;
    }
    m.audio=unsigned(std::clamp(lround(engine.tape.seconds()*1000.),0l,1000000l));
    if(engine.tape.frames&&takeClock.energy>0&&std::isfinite(takeClock.energy))
        m.level=1+unsigned(std::clamp(lround(-10*std::log10(takeClock.energy/engine.tape.frames)),0l,120l));
    if(takeClock.token==s.gate.token&&practice==s.gate.token)
        m.entry=m.level&&m.audio>=300?(takeClock.entry?takeClock.entry:unsigned(voice::opening(engine.tape))):unsigned(voice::Unknown);
    if(takeClock.mic>0&&takeClock.text>0)m.first=milliseconds(takeClock.text-takeClock.mic);
    if(takeClock.token==s.gate.token&&takeClock.key>0&&takeClock.mic>0){
        m.onset=milliseconds(takeClock.render-takeClock.key);
        m.drain=milliseconds(takeClock.mic-takeClock.key);
    }
    m.finish=milliseconds(takeClock.final-takeClock.stop);
    if(!m.finish){m={};release();return;}
    scoreCloud(row,s);
    if(m.source==2&&r.errors){
        m.apple=r.errors;m.elapsed=r.elapsed;
    }
    if(m.source!=2||!r.stream||m.apple){release();return;}
    r.posted=true;r.stop=takeClock.stop;
    auto token=r.take;
    later(2,^{if(reference.take==token)release();});
}
}
static void finishedCloud(Token t,unsigned slot,const string& text){
    auto &r=readings::reference;
    auto &s=engine.session;
    bool clean=practice==t&&takeClock.token==t&&r.online&&follow::active()&&s.gate.token==t&&
        s.runs.size()==1&&!s.runs[0].typed&&s.edits.empty()&&takeClock.stop>0;
    if(!compareReading(r.take,t,r.line,slot,studyActive(),clean,r.cloudErrors))return;
    auto elapsed=readings::age(takeClock.stop);
    if(elapsed>=scoreLimit)return;
    r.cloudErrors=readings::cost(r.line,text);
    r.cloudLag=elapsed;
}
static void remainingCloud(NSURLSessionWebSocketTask *ws,NSURLSessionWebSocketMessage *msg,NSError *error){
    if(!ws||ws!=readings::scoring.socket)return;
    if(!error&&msg){
        auto data=msg.type==NSURLSessionWebSocketMessageTypeString?[msg.string dataUsingEncoding:NSUTF8StringEncoding]:msg.data;
        id event=data?[NSJSONSerialization JSONObjectWithData:data options:0 error:nil]:nil;
        if([event isKindOfClass:NSDictionary.class]&&readings::response(event)){
            [ws receiveMessageWithCompletionHandler:^(NSURLSessionWebSocketMessage *next,NSError *e){remainingCloud(ws,next,e);}];
            return;
        }
    }
    if(ws==readings::scoring.socket)readings::closeScore();
}
static void **sampleReading(Token t,int i,const string& words,int status){
    auto &r=readings::reference;
    if(!r.take||r.take!=t||r.line>=50||!checkWindow)return nullptr;
    auto &s=engine.session;
    auto &row=checkWindow->study.rows[r.line];
    bool first=!r.posted&&checkWindow->pendingTake==t&&practice==t&&checkWindow->study.page==r.line&&
        s.gate.token==t&&s.gate.phase==Drain&&s.runs.size()==1&&!s.runs[0].typed&&s.edits.empty()&&takeClock.stop>0;
    bool late=r.posted&&r.stream&&row.score.reads&&row.sample.source==2&&!row.sample.apple;
    if(!compareReading(r.take,t,r.line,unsigned(i),studyActive(),first||late,r.errors))return nullptr;
    if(status==5)return first?&r.stream:nullptr;
    if(status==1){
        double dt=CACurrentMediaTime()-(first?takeClock.stop:r.stop);
        unsigned elapsed=readings::milliseconds(dt);
        if(elapsed&&(!late||dt<=2)){
            r.errors=readings::cost(r.line,words);
            r.elapsed=elapsed;
            if(late){
                row.sample.apple=r.errors;row.sample.elapsed=elapsed;
                [checkWindow persist];
                [checkWindow displayPrompt];
            }
        }
    }
    if(late)readings::release();
    return nullptr;
}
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
    self.compare=button(@"Compare",@selector(compareResults:),340,128);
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
    self.metrics.hidden=self.compare.hidden=self.exportScores.hidden=self.reset.hidden=!summary;
    self.showTotals.title=summary?@"Back to Reading":@"View Scores";self.showTotals.enabled=!busy;
    auto i=study.page;
    auto &r=study.rows[i];
    if(summary){
        self.metrics.stringValue=comparison?readings::paired(study):readings::report(study);
        self.compare.title=comparison?@"Word Errors":@"Compare";
        self.privacy.stringValue=comparison?@"Final includes live corrections. OpenAI scores use completed replies on the same takes. Late replies only affect scores. Times and level are medians.":@"WER is the final word error rate. Edited, skipped and rephrased lines are excluded. Noise can count as strong sound.";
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
        auto path=follow::requested&&follow::credential.length?@"OpenAI receives speech.":@"Speech stays on this Mac.";
        self.privacy.stringValue=[NSString stringWithFormat:@"Option records here while this window is open. %@\nSaves scores, level and timing on this Mac. Close to resume dictation.",path];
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
-(void)compareResults:(id)sender{if(summary&&!pendingTake){comparison=!comparison;[self displayPrompt];}}
-(void)results:(id)sender{if(!pendingTake){comparison=false;summary=!summary;[self displayPrompt];}}
-(void)copyTable:(id)sender{
    auto p=NSPasteboard.generalPasteboard;[p clearContents];[p setString:readings::both(study) forType:NSPasteboardTypeString];
}
-(void)resetStudy:(id)sender{
    auto alert=[NSAlert new];alert.messageText=@"Reset all 50 scores?";alert.informativeText=@"This removes the local scores and returns to the first line.";
    [alert addButtonWithTitle:@"Cancel"];[alert addButtonWithTitle:@"Reset"];
    [alert beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse response){
        if(response!=NSAlertSecondButtonReturn||pendingTake)return;
        readings::closeScore();readings::release();study={};summary=false;[self chooseIndex:0];
    }];
}
-(void)begin:(Token)t{
    readings::closeScore();readings::release();
    pendingTake=t;line=study.page;summary=false;
    auto &r=readings::reference;r.take=t;r.line=line;r.online=follow::requested&&follow::credential.length;
    self.heard.stringValue=@"Listening…";[self displayPrompt];
}
-(void)received:(NSString*)text{
    auto &s=engine.session;
    if(pendingTake!=s.gate.token||line!=study.page||line>=50)return;
    auto words=utf(text);
    study.receive(line,s,words);pendingTake=0;
    readings::sampled(study.rows[line],s,words);
    self.heard.stringValue=text.length?text:@"No words detected. Try the same line again.";
    [self persist];[self displayPrompt];
}
-(void)interrupted:(NSString*)reason{
    readings::release();pendingTake=0;self.heard.stringValue=reason;[self displayPrompt];
}
-(void)windowWillClose:(NSNotification*)n{
    readings::closeScore();readings::release();interruptOption();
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
