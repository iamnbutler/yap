#pragma once
#include <sys/file.h>
#include <unistd.h>
namespace diagnostics {
using N=long long;
enum Result {Pending,Permission,EngineFailure,CaptureFailure,Interrupted,Cancelled,Empty,Sent,Held,Noise,Reading,Disarmed,Unresolved,Timeout};
static const char *labels[]={"pending","permission","engine-start-failed","capture-start-failed","interrupted","cancelled","empty","delivered","held","noise-held","practice","disarmed","unresolved","input-timeout"};
struct Row {
    N endUnixMs=-1, build=-1, take=-1, rate=-1, audioMs=-1, option=-1, hold=-1, practice=-1, inputMs=-1, previewMs=-1, stopToFinalMs=-1, stopToSendMs=-1, envelopeHits=-1, pitchHits=-1, firstGateMs=-1, restarts=-1, waiting=-1, speechSegments=-1, typedSegments=-1, edited=-1, assisted=-1, nativeStarts=-1, nativeFinals=-1, phase=-1, mode=-1, fault=-1, incomplete=-1, stopped=-1, schema=-1, id=-1, kind=-1, startUnixMs=-1, permission=-1, permissionResult=-1, result=-1, durationMs=-1, keyToStartMs=-1, primed=-1, late=-1, sinkAttempt=-1, captureStartedMs=-1, spillCount=-1, capturedFrames=-1, drainedFrames=-1, peakPpm=-1, rmsPpm=-1, stopMs=-1, finalMs=-1, editCount=-1, firstEditMs=-1, lastEditMs=-1, editGateHits=-1, betweenEditHits=-1, betweenEditRestarts=-1, keyToCaptureMs=-1, firstRestartMs=-1, lastRestartMs=-1, preferred=-1, fullWins=-1, quickWins=-1, failedSegments=-1, createFallback=-1, empty=-1, queueLoss=-1, delivery=-1, partialStage=-1;
};
struct Field{NSString *name;N Row::*member;};
static const Field fields[]={
    {@"endUnixMs",&Row::endUnixMs},
    {@"build",&Row::build},
    {@"take",&Row::take},
    {@"rate",&Row::rate},
    {@"audioMs",&Row::audioMs},
    {@"option",&Row::option},
    {@"hold",&Row::hold},
    {@"practice",&Row::practice},
    {@"inputMs",&Row::inputMs},
    {@"previewMs",&Row::previewMs},
    {@"stopToFinalMs",&Row::stopToFinalMs},
    {@"stopToSendMs",&Row::stopToSendMs},
    {@"envelopeHits",&Row::envelopeHits},
    {@"pitchHits",&Row::pitchHits},
    {@"firstGateMs",&Row::firstGateMs},
    {@"restarts",&Row::restarts},
    {@"waiting",&Row::waiting},
    {@"speechSegments",&Row::speechSegments},
    {@"typedSegments",&Row::typedSegments},
    {@"edited",&Row::edited},
    {@"assisted",&Row::assisted},
    {@"nativeStarts",&Row::nativeStarts},
    {@"nativeFinals",&Row::nativeFinals},
    {@"phase",&Row::phase},
    {@"mode",&Row::mode},
    {@"fault",&Row::fault},
    {@"incomplete",&Row::incomplete},
    {@"stopped",&Row::stopped},
    {@"schema",&Row::schema},
    {@"id",&Row::id},
    {@"kind",&Row::kind},
    {@"startUnixMs",&Row::startUnixMs},
    {@"permission",&Row::permission},
    {@"permissionResult",&Row::permissionResult},
    {@"result",&Row::result},
    {@"durationMs",&Row::durationMs},
    {@"keyToStartMs",&Row::keyToStartMs},
    {@"primed",&Row::primed},
    {@"late",&Row::late},
    {@"sinkAttempt",&Row::sinkAttempt},
    {@"captureStartedMs",&Row::captureStartedMs},
    {@"spillCount",&Row::spillCount},
    {@"capturedFrames",&Row::capturedFrames},
    {@"drainedFrames",&Row::drainedFrames},
    {@"peakPpm",&Row::peakPpm},
    {@"rmsPpm",&Row::rmsPpm},
    {@"stopMs",&Row::stopMs},
    {@"finalMs",&Row::finalMs},
    {@"editCount",&Row::editCount},
    {@"firstEditMs",&Row::firstEditMs},
    {@"lastEditMs",&Row::lastEditMs},
    {@"editGateHits",&Row::editGateHits},
    {@"betweenEditHits",&Row::betweenEditHits},
    {@"betweenEditRestarts",&Row::betweenEditRestarts},
    {@"keyToCaptureMs",&Row::keyToCaptureMs},
    {@"firstRestartMs",&Row::firstRestartMs},
    {@"lastRestartMs",&Row::lastRestartMs},
    {@"preferred",&Row::preferred},
    {@"fullWins",&Row::fullWins},
    {@"quickWins",&Row::quickWins},
    {@"failedSegments",&Row::failedSegments},
    {@"createFallback",&Row::createFallback},
    {@"empty",&Row::empty},
    {@"queueLoss",&Row::queueLoss},
    {@"delivery",&Row::delivery},
    {@"partialStage",&Row::partialStage},
};
static NSString *const key=@"RecentTakeStats";
static NSUserDefaults *prefs;
static dispatch_queue_t queue;
static std::atomic<int> pending;
static N lost,buildNumber;
static std::atomic<bool> enabled;
static dispatch_source_t refresh;
static Row current;
static N wall(){return llround(NSDate.date.timeIntervalSince1970*1000);}
static N ms(double a,double b){return a>0&&b>=a?std::min<N>(INT_MAX,llround(1000*(b-a))):-1;}
static NSDictionary *encode(Row r){
    auto d=[NSMutableDictionary dictionary];
    for(auto f:fields)d[f.name]=@(r.*f.member);
    return d;
}
static bool decode(id d,Row &r){
    if(![d isKindOfClass:NSDictionary.class])return false;
    bool legacy=!d[@"schema"];
    unsigned count=0;
    for(auto f:fields){
        if(f.member==&Row::partialStage&&r.schema==2)break;
        if(legacy&&f.member==&Row::schema)break;
        if(f.member==&Row::delivery&&r.schema==1){r.delivery=-1;break;}
        id v=d[f.name];
        if(![v isKindOfClass:NSNumber.class])return false;
        if(!strchr("csilqCSILQB",[v objCType][0])&&!(legacy&&f.member==&Row::rate&&[v doubleValue]>=8000&&[v doubleValue]<=384000))return false;
        N n=[v longLongValue];
        if(n< -1|| (n>INT_MAX&&f.member!=&Row::id&&f.member!=&Row::endUnixMs&&f.member!=&Row::startUnixMs&&f.member!=&Row::take))return false;
        r.*f.member=n;++count;
    }
    if(count!=[d count]||r.phase>5||r.mode>6||r.fault>3||r.permission>3||r.sinkAttempt>2||r.rate>384000)return false;
    for(N v:{r.option,r.hold,r.practice,r.waiting,r.edited,r.incomplete,r.stopped,r.permissionResult,r.primed,r.late,r.spillCount,r.preferred,r.empty})if(v>1)return false;
    if(legacy){
        r.id=r.endUnixMs;r.kind=1;r.schema=0;
    }
    return r.id>0&&(legacy||((r.schema>=1&&r.schema<=4)&&r.partialStage<=22&&(r.partialStage<0||r.delivery==13)&&r.delivery<=(r.schema==4?16:15)&&r.kind>=0&&r.kind<=1&&r.result>=0&&r.result<=Timeout));
}
static bool readRows(std::vector<Row>& rows){
    id list=[prefs objectForKey:key];
    if(!list)return true;
    if(![list isKindOfClass:NSArray.class]||[list count]>32)return false;
    for(id d in list){
        Row r;
        if(!decode(d,r))return false;
        for(auto &old:rows)if(old.id==r.id)return false;
        rows.push_back(r);
    }
    return true;
}
struct Lock {
    int fd=open([NSTemporaryDirectory() stringByAppendingString:@"com.iamnbutler.yap.stats.lock"].fileSystemRepresentation,O_CREAT|O_RDWR|O_NOFOLLOW|O_CLOEXEC,0600);
    bool ok=fd>=0&&flock(fd,LOCK_EX)==0;
    ~Lock(){if(fd>=0)close(fd);}
};
static void store(Row r,bool insert){
    Lock lock;
    if(!lock.ok)return;
    [prefs synchronize];
    if(![prefs boolForKey:@"DebugTakes"]||r.startUnixMs<=[prefs integerForKey:@"StatsCutoff"])return;
    std::vector<Row> rows;
    if(!readRows(rows))return;
    auto found=std::find_if(rows.begin(),rows.end(),[&](auto &v){return v.id==r.id;});
    auto list=[NSMutableArray arrayWithArray:[prefs arrayForKey:key]?:@[]];
    auto d=encode(r);Row validated;
    if(!decode(d,validated))return;
    if(insert){
        if(found!=rows.end())return;
        [list insertObject:d atIndex:0];if(list.count>32)[list removeLastObject];
    }else{
        if(found==rows.end())return;
        list[found-rows.begin()]=d;
    }
    [prefs setObject:list forKey:key];
    [prefs synchronize];
}
static void submit(Row r,bool insert=false){
    if(r.id<=0)return;
    if(pending>=16){lost=std::min<N>(lost+1,INT_MAX);return;}
    ++pending;
    r.queueLoss=lost;
    dispatch_async(queue,^{@autoreleasepool{store(r,insert);}--pending;});
}
static void setup(NSUserDefaults *p){
    prefs=p;queue=dispatch_queue_create("Yap numeric summaries",DISPATCH_QUEUE_SERIAL);
    buildNumber=[NSBundle.mainBundle.infoDictionary[@"CFBundleVersion"] integerValue];
    enabled=[p boolForKey:@"DebugTakes"];
    if(p==NSUserDefaults.standardUserDefaults){
        refresh=dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER,0,0,queue);
        dispatch_source_set_timer(refresh,DISPATCH_TIME_NOW,NSEC_PER_SEC,100*NSEC_PER_MSEC);
        dispatch_source_set_event_handler(refresh,^{enabled=[p boolForKey:@"DebugTakes"];});
        dispatch_resume(refresh);
    }
}
static void flush(){if(queue)dispatch_sync(queue,^{});}
static Row begin(double pressed,bool held,double key,int permission,bool late=false,bool primed=false,bool actual=true){
    Row r;
    if(!enabled)return r;
    r.schema=4;r.kind=actual;r.startUnixMs=wall();
    arc4random_buf(&r.id,sizeof r.id);r.id=(r.id&0x3fffffffffffffffLL)|0x4000000000000000LL;
    r.build=buildNumber;
    r.permission=permission;r.option=key>0;r.hold=held;r.keyToStartMs=ms(key,pressed);r.late=late;r.primed=primed;
    r.result=actual?Pending:Disarmed;
    submit(r,true);
    return r;
}
static void end(Row r,Result why,double start){
    r.endUnixMs=wall();r.durationMs=ms(start,CACurrentMediaTime());r.result=why;submit(r);
}
static void edit(const Engine&e){
    if(current.id<=0)return;
    auto at=llround(1000*e.tape.seconds());
    if(!current.editCount)current.firstEditMs=at;
    if(current.editCount){current.betweenEditHits=e.tape.editHits;current.betweenEditRestarts=e.tape.restarts;}
    current.lastEditMs=at;current.editCount=std::min<N>(INT_MAX,current.editCount+1);
}
static void attach(Token t){
    current.take=t;current.editCount=0;
}
static void record(const Engine&e,const Timings& c,Mode m,bool reading){
    auto r=std::exchange(current,Row{});
    auto &s=e.session;auto &t=e.tape;
    if(r.id<=0||!c.token||c.token!=s.gate.token||N(c.token)!=r.take)return;
    r.rate=t.hz;r.audioMs=llround(1000*t.seconds());r.practice=reading;
    r.inputMs=ms(c.start,c.mic);r.previewMs=ms(c.mic,c.text);
    r.stopToFinalMs=ms(c.stop,c.final);r.stopToSendMs=ms(c.stop,c.handed);
    r.stopMs=ms(c.start,c.stop);r.finalMs=ms(c.start,c.final);
    r.envelopeHits=t.candidates;r.pitchHits=t.pitched;r.firstGateMs=t.firstGate;
    r.restarts=t.restarts;r.waiting=t.waiting;r.editGateHits=t.editHits;
    r.firstRestartMs=t.firstRestart;r.lastRestartMs=t.lastRestart;
    r.drainedFrames=t.frames;
    if(t.frames){
        auto ppm=[](double x)->N{return std::isfinite(x)?llround(std::min(10.,x)*1e6):-1;};
        r.peakPpm=ppm(std::max(t.maxPeak,t.peak));r.rmsPpm=ppm(sqrt((t.energy+t.sum)/t.frames));
    }
    r.speechSegments=r.typedSegments=r.assisted=0;
    for(auto &v:s.runs){if(v.typed)++r.typedSegments;else ++r.speechSegments;r.assisted+=v.version!=0;}
    r.edited=!s.edits.empty();r.nativeStarts=e.nativeOpens;r.nativeFinals=e.nativeFinals;
    r.preferred=e.preferred!=nullptr;r.fullWins=e.fullWins;r.quickWins=e.quickWins;r.failedSegments=e.failedSegments;r.createFallback=e.createFallback;
    r.phase=s.gate.phase;r.mode=m;r.fault=e.fault;r.incomplete=s.incomplete;r.stopped=c.stop>0;
    end(r,r.result!=Pending?Result(r.result):reading?Reading:m==Done?Sent:m==Hold?Held:Unresolved,c.start);
}
static bool control(const char *action){
    Lock lock;if(!lock.ok)return false;
    [prefs synchronize];
    if(strcmp(action,"clear"))[prefs setBool:!strcmp(action,"enable") forKey:@"DebugTakes"];
    if(!strcmp(action,"clear"))[prefs removeObjectForKey:key];
    [prefs setInteger:wall() forKey:@"StatsCutoff"];
    return [prefs synchronize];
}
static const Row *selectRow(const std::vector<Row>& rows,N position,N id){
    for(auto &r:rows)if(id?r.id==id:r.kind&&position--==0)return &r;
    return nullptr;
}
static int cli(int argc,const char **argv){
    const char *op=argc?argv[0]:"recent";
    if(argc==1&&(!strcmp(op,"clear")||!strcmp(op,"disable")||!strcmp(op,"enable")))return control(op)?0:1;
    bool recent=!strcmp(op,"recent"),detail=!strcmp(op,"detail"),byID=!strcmp(op,"id");
    if(!((recent&&argc<=1)||(detail&&argc<=2)||(byID&&argc==2))){
        puts("--takes [recent | detail [POSITION] | id ID | clear | disable | enable]");return 2;
    }
    std::vector<Row> rows;
    if(!readRows(rows)){puts("Unsupported or invalid summaries. No changes made.");return 3;}
    printf("DebugTakes %s | newest first | -1 unavailable\n",[prefs boolForKey:@"DebugTakes"]?"on":"off");
    if(recent){
        int pos=0;
        puts(" # ID                  local time     result and evidence");
        for(auto &r:rows){
            time_t sec=(r.schema?r.startUnixMs:r.endUnixMs)/1000;
            char stamp[32]="unavailable";struct tm local;
            if(localtime_r(&sec,&local))strftime(stamp,sizeof stamp,"%m-%d %H:%M:%S",&local);
            if(r.kind)printf("%2d ",pos++);else printf(" - ");
            printf("%-19lld %s %s %s frames=%lld peakPpm=%lld gateMs=%lld edits=%lld between=%lld restarts=%lld speech=%lld\n",r.id,stamp,
              r.schema?labels[r.result]:"legacy",r.drainedFrames<0?"unknown":!r.drainedFrames?"no-drain":r.peakPpm<0?"unknown":!r.peakPpm?"zero-ppm":"signal",
              r.drainedFrames,r.peakPpm,r.firstGateMs,r.editCount,r.betweenEditRestarts,r.restarts,r.speechSegments);
        }
        return 0;
    }
    char *end=nullptr;
    N n=argc==2?strtoll(argv[1],&end,10):0;
    if(argc==2&&(!*argv[1]||*end||n<byID))return 2;
    auto r=selectRow(rows,n,byID?n:0);
    if(!r){puts("No retained match");return 4;}
    puts(r->schema?labels[r->result]:"legacy");
    for(auto f:fields)printf("%s=%lld\n",f.name.UTF8String,r->*f.member);
    return 0;
}
#if !YAP_DISTRIBUTION
struct Fixture {
    NSString *name=[@"dev.yap.fixture." stringByAppendingString:NSUUID.UUID.UUIDString];
    Fixture(){auto p=[[NSUserDefaults alloc]initWithSuiteName:name];[p setBool:YES forKey:@"DebugTakes"];setup(p);}
    ~Fixture(){flush();[prefs removePersistentDomainForName:name];enabled=false;prefs=nil;current={};}
};
static int check(){
    auto name=[@"dev.yap.fixture." stringByAppendingString:NSUUID.UUID.UUIDString];
    setup([[NSUserDefaults alloc]initWithSuiteName:name]);
    if(begin(10,false,0,3).id>0)return 241;
    [prefs setBool:YES forKey:@"DebugTakes"];enabled=true;
    Row first;
    for(int i=0;i<35;i++){
        auto r=begin(10,false,0,3);if(!i)first=r;
        end(r,EngineFailure,10);flush();
    }
    end(first,Permission,10);flush();
    std::vector<Row> rows;
    if(!readRows(rows)||rows.size()!=32||selectRow(rows,0,first.id))return 242;
    auto earlier=rows[0];
    auto silent=begin(10,false,0,3);
    end(silent,Empty,10);end(earlier,Held,10);flush();
    rows.clear();
    if(!readRows(rows)||rows.size()!=32||rows[0].id!=silent.id||rows[1].id!=earlier.id||
       rows[1].result!=Held||selectRow(rows,1,0)!=&rows[1])return 226;
    auto bytes=[NSPropertyListSerialization dataWithPropertyList:[prefs arrayForKey:key] format:NSPropertyListBinaryFormat_v1_0 options:0 error:nil].length;
    if(!bytes||bytes>65536)return 221;
    NSMutableDictionary *legacy=[encode(rows[0]) mutableCopy];
    bool extra=false;
    for(auto f:fields){extra|=f.member==&Row::schema;if(extra)[legacy removeObjectForKey:f.name];}
    legacy[@"rate"]=@48000.0;
    Row old;
    if(!decode(legacy,old)||old.schema||old.peakPpm!=-1||old.id!=old.endUnixMs)return 222;
    NSMutableDictionary *prior=[encode(rows[0]) mutableCopy];
    prior[@"partialStage"]=@23;prior[@"delivery"]=@13;
    Row stageRow;
    if(decode(prior,stageRow))return 253;
    prior[@"partialStage"]=@22;
    if(!decode(prior,stageRow)||stageRow.partialStage!=22)return 254;
    prior[@"delivery"]=@16;
    if(decode(prior,stageRow))return 256;
    prior[@"partialStage"]=@-1;
    if(!decode(prior,stageRow)||stageRow.delivery!=16)return 257;
    prior[@"delivery"]=@17;
    if(decode(prior,stageRow))return 258;
    prior[@"schema"]=@3;prior[@"delivery"]=@16;
    if(decode(prior,stageRow))return 259;
    prior[@"delivery"]=@15;
    if(!decode(prior,stageRow)||stageRow.delivery!=15)return 260;
    [prior removeObjectForKey:@"partialStage"];
    prior[@"schema"]=@1;[prior removeObjectForKey:@"delivery"];
    Row compat;
    if(!decode(prior,compat)||compat.delivery!=-1)return 225;
    prior[@"schema"]=@2;prior[@"delivery"]=@16;
    if(decode(prior,compat))return 226;
    prior[@"delivery"]=@15;
    if(!decode(prior,compat)||compat.delivery!=15)return 227;
    NSMutableDictionary *bad=[encode(rows[0]) mutableCopy];bad[@"marker"]=@1;Row tmp;
    if(decode(bad,tmp))return 243;
    [bad removeObjectForKey:@"marker"];bad[@"mode"]=@"PRIVATE_MARKER";
    if(decode(bad,tmp))return 244;
    bad[@"mode"]=@0;bad[@"schema"]=@99;
    if(decode(bad,tmp))return 252;
    auto r=begin(10,true,0,3);flush();
    dispatch_suspend(queue);
    double start=CACurrentMediaTime();
    for(int i=0;i<16;i++)submit(r);
    auto producer=(CACurrentMediaTime()-start)*1e6/16;
    submit(r);
    bool bounded=pending==16&&lost==1;
    dispatch_resume(queue);flush();
    if(!bounded)return 223;
    printf("32 failure summaries %lu bytes, enqueue %.2f us mean, 16 work limit passed\n",(unsigned long)bytes,producer);
    if(rows.back().result!=EngineFailure||rows.back().drainedFrames!=-1||rows.back().take!=-1)return 225;
    if(!control("disable"))return 253;
    end(r,Cancelled,10);flush();
    rows.clear();if(!readRows(rows)||rows.front().result!=Pending)return 254;
    if(!control("clear")||[prefs objectForKey:key]||!control("enable"))return 255;
    submit(r,true);end(r,Sent,10);flush();
    if([prefs objectForKey:key])return 224;
    [prefs removePersistentDomainForName:name];prefs=nil;enabled=false;lost=0;
    puts("Diagnostics off, numeric fields only, 32 take limit, stale update, disable and clear passed");
    return 0;
}
#endif
}
