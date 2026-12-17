#import <Foundation/Foundation.h>
#include <algorithm>
#include <cstdio>
#include <vector>
#include <string>
#include "gate.hpp"
#include "cursor.hpp"
using namespace yap;
static Cursor cursor{};
static struct {struct {Gate gate;bool incomplete;}session;} engine;
static struct {bool keyWindow,visible;} panel;
static struct {Token token;double handed;} takeClock;
static NSString *rememberedField=@"field",*payload,*rendered,*visible,*deferred;
static bool wrong, shifted, uncertain, demo=false,writable,immediate,reenter,ignoreWrites,sameTarget,blind,unrelated;
static int change,checks;
static int calls,chunks,timers,done,held;
static bool rich,lockField,lineField;
static unichar singleQuote,doubleQuote;
static int missingAt,skipReads,missing,seenCount;
static bool duplicate,swallow;
static CFIndex startAt=-1;
static Token finishing;
struct Caret{CFRange range={-1,-1};NSInteger count=-1;};
static Caret beforeInsert,stopCaret;
enum Status {Done,Hold};
static void settle(Status result,NSString * =nil){
    if(result==Done)++done;else ++held;
    cursor.close(finishing);
    finishing=0;
}
namespace diagnostics {static struct {int delivery,partialStage;} current;}
static void refusal(int n){
    if(diagnostics::current.delivery<13)diagnostics::current.delivery=n;
    else if(diagnostics::current.delivery==13)diagnostics::current.partialStage=n;
}
static int activity,stopActivity,absentReads;
static bool contextual;
static int inputActivity(){return activity;}
static bool slackComposer(){return contextual;}
static bool same(bool *missing=nullptr){
    if(absentReads>0){--absentReads;if(missing)*missing=true;refusal(4);return false;}
    if(!sameTarget)refusal(2);return sameTarget;
}
static bool secure(id){return lockField;}
static bool webField(id){return rich||change>=20;}
static bool blankParagraph(id){return change>=20;}
static NSString *rangeText(id,CFRange r){
    if(uncertain||(change==15&&!calls))return nil;
    if(r.location<0||r.length<0||r.location+r.length>CFIndex(visible.length))return nil;
    return [visible substringWithRange:NSMakeRange(r.location,r.length)];
}
static NSString* controlName(){return @"control";}
static Caret caret(id){
    if(blind)return {};
    auto n=NSInteger(visible.length)+int(unrelated&&calls);
    if(startAt>=0){
        bool lost=chunks==missingAt&&++seenCount>skipReads&&seenCount<=skipReads+missing;
        return {{startAt,0},lost?-1:n};
    }
    if(change>=20)return {{n-1,0},n};
    if(change==15)return {{calls?4:0,0},calls?8:4};
    if(change>=13){
        ++checks;
        return {{checks>1?0:5,0},n};
    }
    if(change>=10){
        auto pos=CFIndex(calls?4:0);
        return {{pos,0},change==10?-1:n};
    }
    if(chunks==1){
        if(change==1)return {{0,0},n};
        if(change==2)return {{0,3},n};
        if(change==3||change==4)return {{0,0},0};
        if(change==5)return {{n,0},n+1};
    }
    return {{n,0},n};
}
static NSMutableArray<dispatch_block_t>* queue;
static void later(double delay,dispatch_block_t next){
    if(delay!=.006&&delay!=.024&&delay!=.04&&delay!=.060&&delay!=.170)std::abort();
    [queue addObject:[next copy]];++timers;
}
static auto pop(){
    if(!queue.count)std::abort();
    dispatch_block_t b=queue.firstObject;[queue removeObjectAtIndex:0];return b;
}
static void post(Token,NSString*,NSUInteger);
using SyntheticElement=CFTypeRef;
enum {ok=0,unsupported=1,unimplemented=2};
static int put(SyntheticElement,int,CFStringRef v){
    ++calls;
    NSString* incoming=wrong?@"teal":(__bridge NSString*)v;
    if(shifted)visible=[visible stringByAppendingString:@"else"];
    if(!ignoreWrites){
        if(immediate)visible=[visible stringByAppendingString:incoming];
        else deferred=[deferred stringByAppendingString:incoming];
    }
    if(reenter){
        reenter=false;
        post(finishing,payload,0);
    }
    return ok;
}
struct Packet{bool down;NSString* data;};
static void receivePacket(Packet* p){
    if(p->down){
        ++chunks;
        if(singleQuote)p->data=[p->data stringByReplacingOccurrencesOfString:@"'" withString:[NSString stringWithCharacters:&singleQuote length:1]];
        if(doubleQuote)p->data=[p->data stringByReplacingOccurrencesOfString:@"\"" withString:[NSString stringWithCharacters:&doubleQuote length:1]];
        if(startAt>=0){
            if(!swallow||chunks>1)visible=[visible stringByReplacingCharactersInRange:NSMakeRange(startAt,0)
                withString:duplicate&&chunks==1?[p->data stringByAppendingString:p->data]:p->data];
            startAt+=p->data.length;return;
        }
        if(change>=20){
            visible=[[visible substringToIndex:visible.length-1] stringByAppendingFormat:@"%@\n",p->data];
            if(change==21&&chunks==2)visible=[@"!" stringByAppendingString:[visible substringFromIndex:1]];
        }
        else if(chunks>1&&(change==1||change==2))visible=[visible stringByReplacingCharactersInRange:NSMakeRange(0,change==2?3:0) withString:p->data];
        else visible=[visible stringByAppendingString:p->data];
    }
}
#define AXUIElementRef SyntheticElement
#define AXIsProcessTrusted() true
#define AXUIElementSetMessagingTimeout(...) ((void)0)
#define AXUIElementIsAttributeSettable(a,b,out) (*(out)=::writable,ok)
#define AXUIElementSetAttributeValue(a,b,v) put(a,0,v)
#define kAXErrorSuccess ok
#define kAXErrorAttributeUnsupported unsupported
#define kAXErrorNotImplemented unimplemented
#define readAX(a,b) (lineField?@"field":@"textarea")
#define NSAccessibilityTextAreaRole (@"textarea")
#define NSAccessibilityTextFieldRole (@"field")
#define NSAccessibilityComboBoxRole (@"combo")
#define CACurrentMediaTime() 1.0
#define CGEventCreateKeyboardEvent(a,b,c) new Packet{c,nil}
#define CGEventSetFlags(...) ((void)0)
#define CGEventKeyboardSetUnicodeString(p,n,buf) ((p)->data=[NSString stringWithCharacters:buf length:n])
#define CGEventPostToPid(pid,p) receivePacket(p)
#undef CFRelease
#define CFRelease(p) delete p
#include "deliver.hpp"

static void begin(Token t,NSString* value,bool ax){
    if(!cursor.begin(t,value.length))std::abort();
    Gate g{t,Polish,0};
    auto one=step(g,{t,Cleaned,true});
    auto two=step(one.state,{t,Cleaned,true});
    if(!one.send||two.send)std::abort();
    engine.session.gate=one.state;
    payload=[value copy];finishing=t;
    diagnostics::current.delivery=-1;
    diagnostics::current.partialStage=-1;
    rich=lockField=duplicate=swallow=lineField=false;
    activity=stopActivity=absentReads=0;contextual=false;
    startAt=-1;missingAt=-1;skipReads=missing=seenCount=singleQuote=doubleQuote=0;
    writable=ax;immediate=shifted=wrong=uncertain=false;reenter=ignoreWrites=blind=unrelated=false;
    change=checks=0;sameTarget=true;deferred=@"";
}
static void drain(){
    visible=[visible stringByAppendingString:deferred];deferred=@"";
    for(int i=0;queue.count&&i<500;++i)pop()();
    if(queue.count)std::abort();
}
int main(){@autoreleasepool{
    queue=[NSMutableArray array];
    unsigned total=0;
    for(int i=0;i<15;++i)@autoreleasepool{
        Token t=17+2*i;
        visible=@"";calls=chunks=timers=done=held=0;
        bool key=i==2||i==3||i==6||i==10||i==11;
        auto value=key?@"abcdefghijklmno🧭z":@"blue";
        begin(t,value,!key);
        if(i==1)reenter=true;
        if(i==3)post(t,value,17);
        if(i==4)post(t,@"teal",0);
        if((i>=7&&i<=9)||i==13)ignoreWrites=true;
        if(i==8)blind=true;
        if(i==9)unrelated=true;
        if(i==12)wrong=true;
        if(i==13)shifted=true;
        if(i==14)uncertain=true;
        post(t,value,0);
        if(i==0||i==11)post(t,value,0);
        if(i==2){
            auto continuation=pop();
            continuation();continuation();
        }
        if(i==6)sameTarget=false;
        drain();post(t,value,0);
        if(i==5){
            begin(t+1,value,true);post(t,value,0);post(t+1,value,0);drain();
        }
        bool hold=(i>=6&&i<=9)||i>=12;
        NSString *expected=i==5?@"blueblue":i==6?@"abcdefghijklmno🧭":i>=7&&i<=9?@"":i==12?@"teal":i==13?@"else":value;
        if(diagnostics::current.delivery!=(hold?(i==6?13:14):15)||![visible isEqualToString:expected]||calls!=(key?0:i==5?2:1)||chunks!=(key?(i==6?1:2):0)||done!=(hold?0:i==5?2:1)||held!=int(hold)||queue.count){
            fprintf(stderr,"delivery scenario %d failed calls=%d chunks=%d done=%d held=%d\n",i,calls,chunks,done,held);return 1;
        }
        ++total;
    }
    for(int i=0;i<10;++i)@autoreleasepool{
        Token t=100+i;
        NSString *prefix=@"abcdefghijklmnop",*value=[prefix stringByAppendingString:@"z"];
        if(i==0||i==9){
            auto mark=[@"e" stringByPaddingToLength:i==0?41:30 withString:@"\u0301" startingAtIndex:0];
            value=[(i==0?prefix:@"1234567890") stringByAppendingString:mark];
        }
        visible=@"";calls=chunks=timers=done=held=0;
        begin(t,value,false);
        if(i>0&&i<=5)change=i;
        if(i==6)blind=true;
        post(t,value,0);
        if(i==3){
            auto original=pop();original();original();
            if(queue.count!=1||chunks!=1)return 12;
            change=0;
            auto next=pop();next();next();original();
        }
        if(i==7)visible=@"zbcdefghijklmnop";
        if(i==8)uncertain=true;
        drain();
        bool complete=i==3||i==9;
        bool none=i==0||i==6;
        NSString *expected=none?@"":complete?value:i==7?@"zbcdefghijklmnop":prefix;
        if(diagnostics::current.delivery!=(none?(i==6?11:10):complete?15:13)||![visible isEqualToString:expected]||calls||chunks!=(none?0:complete?2:1)||done!=int(complete)||held!=int(!complete)||queue.count){
            fprintf(stderr,"chunk schedule %d failed calls=%d chunks=%d done=%d held=%d\n",i,calls,chunks,done,held);return 11;
        }
        ++total;
    }
    for(int i=10;i<=12;i++)@autoreleasepool{
        visible=@"blue";calls=chunks=timers=done=held=0;
        begin(170+i,@"blue",true);
        change=i;ignoreWrites=true;
        post(170+i,payload,0);
        if(i==11)visible=@"blueteal";
        if(i==12)visible=@"blueblue";
        drain();
        if(calls!=1||chunks||done||held!=1)return 13;
        ++total;
    }
    for(int i=13;i<=14;++i)@autoreleasepool{
        visible=@"left|right";calls=chunks=timers=done=held=0;
        begin(200+i,@"blue",i==13);
        change=i;
        post(200+i,payload,0);drain();
        if(calls||chunks||done||held!=1||![visible isEqualToString:@"left|right"])return 14;
        ++total;
    }
    visible=@"blue";calls=chunks=timers=done=held=0;
    begin(250,@"blue",true);
    change=15;ignoreWrites=true;
    post(250,payload,0);visible=@"blueteal";drain();
    if(calls!=1||chunks||done||held!=1)return 15;
    ++total;
    for(int i=20;i<=21;i++){
        visible=@"\n";calls=chunks=timers=done=held=0;
        begin(260+i,@"abcdefghijklmnopABCDEFGHIJKLMNOPz",false);
        change=i;stopCaret=caret(rememberedField);
        post(260+i,payload,0);drain();
        if(calls||chunks!=(i==20?3:2)||done!=(i==20)||held!=(i==21)||
            ![visible isEqualToString:i==20?@"abcdefghijklmnopABCDEFGHIJKLMNOPz\n":@"!bcdefghijklmnopABCDEFGHIJKLMNOP\n"])return 16;
        ++total;
    }
    for(int i=0;i<5;i++)@autoreleasepool{
        auto value=@"abcdefghijklmnopABCDEFGHIJKLMNOPz";
        visible=@"";calls=chunks=timers=done=held=0;
        Token t=300+i;
        stopCaret={};
        begin(t,value,false);
        post(t,value,0);
        if(i){
            if(i==2)pop()();
            blind=true;
            for(int j=0;j<4;++j)pop()();
            blind=false;
            if(i==3)sameTarget=false;
            if(i==4){cursor.close(t);finishing=0;}
        }
        drain();
        if(calls||chunks!=(i<3?3:1)||done!=(i<3)||held!=(i==3)||
           timers!=(i==0?3:i<3?7:5)||![visible isEqualToString:i<3?value:@"abcdefghijklmnop"])return 17;
        ++total;
    }
    for(int i=0;i<5;++i)@autoreleasepool{
        auto value=@"We don't think it's ready yet.";
        visible=@"";calls=chunks=timers=done=held=0;
        Token t=400+i;
        stopCaret={};
        begin(t,value,false);
        post(t,value,0);
        if(i==0)visible=@"We don\u2019t think i";
        if(i==1)visible=@"We\u00A0don't think i";
        if(i==2)visible=@"We\u00A0don\u2019t think i";
        if(i==3)visible=@"We donxt think i";
        if(i==4)visible=@"Xe don\u2019t think i";
        drain();
        int stage=i==0?20:i==1?21:i==2?22:18;
        if(calls||chunks!=1||done||held!=1||diagnostics::current.delivery!=13||diagnostics::current.partialStage!=stage)return 18;
        ++total;
    }
    Token serial=500;
    auto reset=[&](NSString *v){
        visible=@"";calls=chunks=timers=done=held=0;
        begin(++serial,v,false);rich=true;
        singleQuote=0x2019;doubleQuote=0x201C;
        stopCaret={{0,0},0};
    };
    for(int q=0;q<4;q++)for(int n:{1,15,16,17,30,31,32,33,47,48,49,64,65,111,257})for(int k=0;k<n;k++)@autoreleasepool{
        auto v=[@"a" stringByPaddingToLength:n withString:@"a" startingAtIndex:0];
        auto at=NSMakeRange(k,1);
        NSString *original=[v stringByReplacingCharactersInRange:at withString:q<2?@"'":@"\""];
        NSString *want=[v stringByReplacingCharactersInRange:at withString:@[@"\u2018",@"\u2019",@"\u201C",@"\u201D"][q]];
        reset(original);singleQuote=q==0?0x2018:0x2019;doubleQuote=q==2?0x201C:0x201D;
        post(serial,payload,0);drain();
        if(calls||chunks!=(n+15)/16||done!=1||held||diagnostics::current.delivery!=16||
           diagnostics::current.partialStage!=-1||![original isEqualToString:payload]||![visible isEqualToString:want]){
            fprintf(stderr,"quote q=%d n=%d offset=%d chunks=%d done=%d held=%d code=%d\n",q,n,k,chunks,done,held,diagnostics::current.delivery);return 19;
        }
        ++total;
    }
    for(int i=0;i<15;i++)@autoreleasepool{
        auto v=@"We don't think it's ready yet. Please check \"again\" today.";
        reset(v);
        if(i==1)rich=false;
        if(i==2)singleQuote=0x201C;
        if(i==3)singleQuote=0x00B4;
        if(i==4)singleQuote='x';
        if(i==5)singleQuote=0;
        if(i==6)singleQuote=0x00A0;
        if(i==14){change=20;visible=@"\n";stopCaret={{0,0},1};}
        post(serial,payload,0);
        auto replace=[&](NSUInteger pos,NSString *x){visible=[visible stringByReplacingCharactersInRange:NSMakeRange(pos,1) withString:x];};
        if(i==7)replace(2,@"\u00A0");
        if(i==8)replace(3,@"x");
        if(i==5){pop()();replace(6,@"\u2019");}
        if(i==9||i==10||i==11||i==12||i==13){
            auto check=pop();check();check();
            if(chunks!=1||queue.count!=1)return 20;
            if(i==9)replace(6,@"\u2018");
            if(i==10)sameTarget=false;
            if(i==11)lockField=true;
            if(i==12){cursor.close(serial);finishing=0;}
            if(i==13){pop()();replace(6,@"'");}
        }
        drain();
        bool complete=i==0||i==14;
        if(calls||chunks!=(complete?4:(i==5||i==13)?2:1)||done!=int(complete)||held!=int(!complete&&i!=12)||
           diagnostics::current.delivery!=(complete?16:13)||
           (complete&&![visible isEqualToString:[@"We don\u2019t think it\u2019s ready yet. Please check \u201Cagain\u201C today." stringByAppendingString:i==14?@"\n":@""]])){
            fprintf(stderr,"quote guard %d chunks=%d done=%d held=%d code=%d\n",i,chunks,done,held,diagnostics::current.delivery);return 21;
        }
        ++total;
    }
    for(int i=0;i<18;i++)@autoreleasepool{
        auto v=(i==1||i==2||i==3)?@"blue":i>=14?@"They don't stop at the last one":@"abcdefghijklmnopZ";
        reset(v);startAt=0;
        if(i==4||i==5||i==6||i==13){visible=@"abcdefghijklmnop";swallow=true;}
        if(i>=1&&i<=3)duplicate=true;
        if(i==11||i==12||i==13)rich=false;
        stopCaret=caret(rememberedField);
        missingAt=(i==0||i==1||i==4)?-1:(i==9||i==10||i==11||i==12||i==13)?0:i==8||i==17?2:1;
        if(i==7||i==10)skipReads=1;
        if(i==15)skipReads=2;
        missing=(i==3||i==6||i==7||i==10||i==15)?1:i==14?3:100;
        if(i==12||i==13)stopCaret.count=-1;
        post(serial,payload,0);drain();
        bool pre=i>=9&&i<=13,final=(i>=1&&i<=3)||i==8||i==17,ok=i==0||i==7||i==14||i==15;
        int code=pre?11:ok?(i>=14?16:15):final?14:13;
        if(calls||chunks!=(pre?0:ok||i==8||i==17?2:1)||done!=int(ok)||held!=int(!ok)||diagnostics::current.delivery!=code||
            (ok&&![visible isEqualToString:i>=14?@"They don\u2019t stop at the last one":v])){
            fprintf(stderr,"count guard %d chunks=%d done=%d held=%d code=%d\n",i,chunks,done,held,diagnostics::current.delivery);return 22;
        }
        ++total;
    }
    for(int i=0;i<11;i++)@autoreleasepool{
        reset(@"We can't use the blue folder without checking first.");
        contextual=true;
        absentReads=i<=3?i:i==4?12:1;
        if(i==5)stopCaret={};
        if(i==6)lockField=true;
        if(i==7)++activity;
        post(serial,payload,0);
        if(i==8)sameTarget=false;
        if(i==9)visible=@"x";
        if(i==10){cursor.close(serial);finishing=0;}
        drain();
        bool ok=i<=3;
        if(calls||chunks!=(ok?4:0)||done!=int(ok)||held!=int(!ok&&i!=10)||
           ![visible isEqualToString:ok?@"We can\u2019t use the blue folder without checking first.":i==9?@"x":@""]){
            fprintf(stderr,"focus %d chunks=%d done=%d held=%d\n",i,chunks,done,held);return 23;
        }
        ++total;
    }
    auto lines=@[@"'",@"\"",@"\u2019",@"\u2018",@"\u201D",@"\u201C"];
    auto curls=@[@"\u2018",@"\u201D",@"\u2018",@"\u2019",@"\u201C",@"\u201D"];
    NSString *base=[@"a" stringByPaddingToLength:81 withString:@"a" startingAtIndex:0];
    for(unsigned kind=0;kind<lines.count;kind++)for(int i=0;i<81;i++)for(int at=1+i/16;at<=6;at++)@autoreleasepool{
        NSRange point=NSMakeRange(i,1);
        auto original=[base stringByReplacingCharactersInRange:point withString:lines[kind]];
        reset(original);contextual=true;singleQuote=doubleQuote=0;
        post(serial,payload,0);
        while(chunks<at)pop()();
        visible=[visible stringByReplacingCharactersInRange:point withString:curls[kind]];
        auto repeat=pop();
        repeat();repeat();
        if(chunks!=at||done||held||queue.count!=1){
            fprintf(stderr,"probe count kind=%u i=%d at=%d chunks=%d done=%d held=%d queue=%lu\n",kind,i,at,chunks,done,held,(unsigned long)queue.count);
            return 24;
        }
        drain();
        auto want=[base stringByReplacingCharactersInRange:point withString:curls[kind]];
        if(calls||chunks!=6||done!=1||held||diagnostics::current.delivery!=16||![visible isEqualToString:want]||
           ![original isEqualToString:payload]){
            fprintf(stderr,"late change kind=%u offset=%d chunk=%d\n",kind,i,at);return 25;
        }
        ++total;
    }
    for(int i=0;i<20;i++)@autoreleasepool{
        reset(@"The blue dog's collar is next to the yellow coat.");
        contextual=true;
        if(i==18||i==19)singleQuote=0;
        post(serial,payload,0);
        if(i==0)++activity;
        if(i==1){pop()();++activity;}
        if(i>=2){
            while(chunks<2)pop()();
            auto replace=[&](NSUInteger pos,NSString *v){visible=[visible stringByReplacingCharactersInRange:NSMakeRange(pos,1) withString:v];};
            replace(12,i==2?@"'":i==3?@"\u201C":i==4?@"x":i==5?@"\u2032":@"\u2018");
            if(i==6)replace(0,@"x");
            if(i==7)replace(3,@"\u00A0");
            if(i==8)++activity;
            if(i==9)uncertain=true;
            if(i==10)blind=true;
            if(i==11){pop()();replace(12,@"'");}
            if(i==12){pop()();replace(0,@"y");}
            if(i==13){pop()();sameTarget=false;}
            if(i==14){pop()();lockField=true;}
            if(i==15){pop()();++activity;}
            if(i==16){pop()();cursor.close(serial);finishing=0;}
            if(i==17){pop()();replace(12,@"\u2019");}
            if(i==19){pop()();replace(12,@"\u201D");}
        }
        drain();
        bool ok=i==17||i==18;
        if(calls||chunks!=(i<2?1:ok?4:2)||done!=int(ok)||held!=int(!ok&&i!=16)||
           diagnostics::current.delivery!=(ok?16:13)){
            fprintf(stderr,"late guard %d chunks=%d done=%d held=%d code=%d\n",i,chunks,done,held,diagnostics::current.delivery);return 26;
        }
        ++total;
    }
    for(int target=0;target<4;target++)for(int i=0;i<4;i++)@autoreleasepool{
        reset(@"A test of typing a final word.");
        rich=target>=2;lineField=target==2;writable=target==0;immediate=true;
        absentReads=1;
        post(serial,payload,0);
        if(calls||chunks||queue.count!=1)return 27;
        if(i==1)++activity;
        if(i==2)sameTarget=false;
        if(i==3)lockField=true;
        drain();
        if(calls!=int(!i&&writable)||chunks!=(!i&&!writable?2:0)||done!=int(!i)||held!=int(i!=0)||
           ![visible isEqual:i?@"":payload])return 28;
        ++total;
    }
    for(NSString *symbol in @[@"🐝",@"👩🏽",@"🧭",@"🇨🇦",@"❤️",@"2️⃣",@"2\u20E3"])for(int i=0;i<4;i++)@autoreleasepool{
        auto v=i==0||i==3?[NSString stringWithFormat:@"First %@ then another ordinary sentence.",symbol]:
            i==1?[NSString stringWithFormat:@"Last %@.",symbol]:
            [NSString stringWithFormat:@"abcdefghijklmnop%@.",symbol];
        reset(v);contextual=i!=3;
        post(serial,payload,0);drain();
        if(calls||chunks!=(i==0?0:i==1?1:i==2?2:3)||done!=(i==3)||held!=(i!=3)||
           ![visible isEqual:i?v:@""]||diagnostics::current.delivery!=(i==0?10:i==3?15:14))return 29;
        ++total;
    }
    int controlCase=0;
    for(NSString *v in @[@"C++ #42. A * B = 123.",@"Café 日本語 Ω.e\u0301 Π 1 + 2 = 3.",@"A blue 👩🏽‍💻 ZWJ sequence.",@"x\ny",@"\r"]){
        bool reject=controlCase++>=2;
        reset(v);contextual=true;
        post(serial,payload,0);drain();
        if(calls||done==reject||held!=reject||![visible isEqual:reject?@"":v]||diagnostics::current.delivery!=(reject?10:15)){
            fprintf(stderr,"controls n=%lu reject=%d done=%d held=%d code=%d\n",(unsigned long)v.length,int(reject),done,held,diagnostics::current.delivery);
            return 30;
        }
        ++total;
    }
    for(int i=0;i<7;i++)@autoreleasepool{
        reset(@"We're done.");
        contextual=true;singleQuote=0;
        post(serial,payload,0);
        auto check=pop();
        check();check();
        if(queue.count!=1||calls||held||done||chunks!=1)return 31;
        if(i==1)visible=@"We\u2019re done.";
        if(i==2)visible=@"WeXre done.";
        if(i==3)visible=@"We\u201Dre done.";
        if(i==4)++activity;
        if(i==5)sameTarget=false;
        if(i==6){cursor.close(serial);finishing=0;}
        drain();
        if(chunks!=1||done!=(i<=1)||held!=(i>=2&&i!=6)||diagnostics::current.delivery!=(i==0?15:i==1?16:14))return 32;
        ++total;
    }
    printf("Delivery fault injection passed %u schedules\n",total);
}}
