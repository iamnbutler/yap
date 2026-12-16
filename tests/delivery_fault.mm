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
static NSString *rememberedField=@"field",*payload,*visible,*deferred;
static bool wrong, shifted, uncertain, demo=false,writable,immediate,reenter,ignoreWrites,sameTarget,blind,unrelated;
static int change,checks;
static int calls,chunks,timers,done,held;
static Token finishing;
struct Caret{CFRange range={-1,-1};NSInteger count=-1;};
static Caret beforeInsert;
enum Status {Done,Hold};
static void settle(Status result,NSString * =nil){
    if(result==Done)++done;else ++held;
    cursor.close(finishing);
    finishing=0;
}
static bool same(){return sameTarget;}
static bool secure(id){return false;}
static bool webField(id){return false;}
static int exactInsert(id,CFRange r,NSString *value){
    if(uncertain||(change==15&&!calls))return -1;
    if(r.location<0||r.length<0||r.location+r.length>CFIndex(visible.length))return false;
    return [[visible substringWithRange:NSMakeRange(r.location,r.length)]isEqualToString:value];
}
static NSString* controlName(){return @"control";}
static Caret caret(id){
    if(blind)return {};
    auto n=NSInteger(visible.length)+int(unrelated&&calls);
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
    if(delay!=.006&&delay!=.024&&delay!=.04)std::abort();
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
        if(chunks>1&&(change==1||change==2))visible=[visible stringByReplacingCharactersInRange:NSMakeRange(0,change==2?3:0) withString:p->data];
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
#define readAX(a,b) (@"textarea")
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
    writable=ax;immediate=shifted=wrong=uncertain=false;reenter=ignoreWrites=blind=unrelated=false;
    change=checks=0;sameTarget=true;deferred=@"";
}
static void drain(){
    visible=[visible stringByAppendingString:deferred];deferred=@"";
    for(int i=0;queue.count&&i<30;++i)pop()();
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
        if(![visible isEqualToString:expected]||calls!=(key?0:i==5?2:1)||chunks!=(key?(i==6?1:2):0)||done!=(hold?0:i==5?2:1)||held!=int(hold)||queue.count){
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
        if(![visible isEqualToString:expected]||calls||chunks!=(none?0:complete?2:1)||done!=int(complete)||held!=int(!complete)||queue.count){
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
    printf("Delivery fault injection passed %u schedules\n",total);
}}
