#pragma once
#import <Security/Security.h>
#import <LocalAuthentication/LocalAuthentication.h>
#include <deque>
#include <set>
namespace follow {
using namespace yap;
static NSString *credential;
static void indicator();
static bool requested=false,failed=false;
static bool active(){return requested&&credential.length&&!failed;}
static bool readKey(bool interactive){
    if(credential.length)return true;
    if(auto value=getenv("OPENAI_API_KEY");value&&*value){
        credential=[[NSString stringWithUTF8String:value] stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
        unsetenv("OPENAI_API_KEY");
        if(credential.length)return true;
    }
    if(!interactive)return false;
    auto context=[LAContext new];
    context.interactionNotAllowed=!interactive;
    NSDictionary *match=@{(__bridge id)kSecClass:(__bridge id)kSecClassGenericPassword,
        (__bridge id)kSecAttrAccount:NSUserName(),(__bridge id)kSecAttrService:@"OPENAI_API_KEY",
        (__bridge id)kSecUseAuthenticationContext:context,(__bridge id)kSecReturnData:@YES};
    CFTypeRef result=nullptr;
    if(SecItemCopyMatching((__bridge CFDictionaryRef)match,&result)!=errSecSuccess)return false;
    NSData *data=CFBridgingRelease(result);
    credential=[[[NSString alloc]initWithData:data encoding:NSUTF8StringEncoding] stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
    return credential.length!=0;
}
static void configure(){
    requested=[NSUserDefaults.standardUserDefaults boolForKey:@"OpenAIFollow"];
    if(auto flag=getenv("YAP_OPENAI"))requested=!strcmp(flag,"1");
    if(requested)readKey(false);
    if(getenv("OPENAI_API_KEY"))unsetenv("OPENAI_API_KEY");
}
struct Packet{unsigned slot;NSData *pcm;};
struct Segment{unsigned slot;NSString *identifier=nil;string text;uint64_t version=0;bool closed=false,complete=false;};
struct Connection{
    Token epoch=0;
    NSURLSession *session=nil;
    NSURLSessionWebSocketTask *socket=nil;
    AVAudioConverter *convert=nil;
    std::deque<Packet> pending;
    std::deque<Segment> slots;
    std::set<string> retired;
    bool ready=false,busy=false,waiting=false;
    int current=-1,committing=-1;
    size_t bytes=0;
    unsigned updates=0,complete=0;
};
static Connection link;
static bool attached(NSURLSessionWebSocketTask *ws){
    return ws && ws==link.socket && link.epoch==engine.session.gate.token;
}
static void halt(bool error=false){
    if(error&&link.socket)failed=true;
    auto ws=link.socket;
    auto session=link.session;
    link={};
    engine.relay=nullptr;
    [ws cancel];
    [session invalidateAndCancel];
    if(ws)indicator();
}
static void drain();
static void send(NSDictionary *object){
    auto ws=link.socket;
    NSData *body=[NSJSONSerialization dataWithJSONObject:object options:0 error:nil];
    if(!body){halt(true);return;}
    NSString *value=[[NSString alloc]initWithData:body encoding:NSUTF8StringEncoding];
    auto msg=[[NSURLSessionWebSocketMessage alloc]initWithString:value];
    link.busy=true;
    [ws sendMessage:msg completionHandler:^(NSError *error){
        if(!attached(ws))return;
        if(error){halt(true);return;}
        link.busy=false;
        drain();
    }];
}
static void drain(){
    if(!link.ready||link.waiting||link.busy||link.pending.empty()||!link.socket)return;
    auto packet=link.pending.front();link.pending.pop_front();
    if(!packet.pcm){
        if(link.current!=int(packet.slot)){halt(true);return;}
        link.committing=link.current;link.current=-1;link.waiting=true;
        send(@{@"type":@"input_audio_buffer.commit"});
        return;
    }
    if(link.current!=int(packet.slot)){
        if(link.current!=-1||link.slots.size()>=6){halt(true);return;}
        link.current=packet.slot;
        link.slots.push_back({packet.slot,nil,{},0,false,false});
    }
    send(@{@"type":@"input_audio_buffer.append",@"audio":[packet.pcm base64EncodedStringWithOptions:0]});
}
static void relay(Token token,unsigned i,double hz,const float *x,int n){
    if(link.epoch!=token||!link.socket)return;
    if(link.pending.size()>=150){halt(true);return;}
    if(!n){
        if(!link.bytes)return;
        if(link.bytes<7200)link.pending.push_back({i,[NSMutableData dataWithLength:7200-link.bytes]});
        link.pending.push_back({i,nil});
        link.bytes=0;
        [link.convert reset];
    }else{
        if(!link.convert){
            auto src=[[AVAudioFormat alloc]initStandardFormatWithSampleRate:hz channels:1];
            auto dst=[[AVAudioFormat alloc]initWithCommonFormat:AVAudioPCMFormatInt16 sampleRate:24000 channels:1 interleaved:NO];
            link.convert=[[AVAudioConverter alloc]initFromFormat:src toFormat:dst];
            if(!link.convert){halt(true);return;}
        }
        auto b=[[AVAudioPCMBuffer alloc]initWithPCMFormat:link.convert.inputFormat frameCapacity:n];
        auto out=[[AVAudioPCMBuffer alloc]initWithPCMFormat:link.convert.outputFormat frameCapacity:AVAudioFrameCount(ceil(n*24000./hz)+96)];
        if(!b||!out){halt(true);return;}
        memcpy(b.floatChannelData[0],x,n*sizeof(float));b.frameLength=n;
        __block bool sent=false;
        NSError *error=nil;
        [link.convert convertToBuffer:out error:&error withInputFromBlock:^AVAudioBuffer *(AVAudioPacketCount, AVAudioConverterInputStatus *status){
            if(sent){*status=AVAudioConverterInputStatus_NoDataNow;return nil;}
            *status=AVAudioConverterInputStatus_HaveData;sent=true;return b;
        }];
        if(error){halt(true);return;}
        if(out.frameLength){
            auto data=[NSData dataWithBytes:out.int16ChannelData[0] length:out.frameLength*2];
            link.bytes+=data.length;
            link.pending.push_back({i,data});
        }
    }
    drain();
}
static bool identifier(NSString *key){
    return [key isKindOfClass:NSString.class]&&key.length&&key.length<=256&&
        [key canBeConvertedToEncoding:NSUTF8StringEncoding]&&
        [key rangeOfCharacterFromSet:NSCharacterSet.controlCharacterSet].location==NSNotFound;
}
static bool transcript(NSString *s){
    return [s isKindOfClass:NSString.class]&&s.length<=65536&&[s canBeConvertedToEncoding:NSUTF8StringEncoding];
}
static void event(NSDictionary *v){
    NSString *type=v[@"type"];
    if(![type isKindOfClass:NSString.class]){halt(true);return;}
    if([type isEqual:@"session.created"]){
        auto words=[NSMutableArray arrayWithCapacity:std::size(hints)];
        for(auto word:hints)[words addObject:ns(string(word))];
        auto options=@{@"model":@"gpt-live-transcribe",@"delay":@"minimal",@"languages":@[@"en"],@"keywords":words};
        auto in=@{@"format":@{@"type":@"audio/pcm",@"rate":@24000},@"transcription":options,@"turn_detection":NSNull.null};
        send(@{@"type":@"session.update",@"session":@{@"type":@"transcription",@"audio":@{@"input":in}}});
        return;
    }
    if([type isEqual:@"session.updated"]){
        if(![v[@"session"] isKindOfClass:NSDictionary.class]||![v[@"session"][@"type"] isEqual:@"transcription"]){halt(true);return;}
        link.ready=true;indicator();drain();return;
    }
    if([type isEqual:@"error"]||[type hasSuffix:@"transcription.failed"]){halt(true);return;}
    bool delta=[type isEqual:@"conversation.item.input_audio_transcription.delta"];
    bool committed=[type isEqual:@"input_audio_buffer.committed"];
    bool done=[type isEqual:@"conversation.item.input_audio_transcription.completed"];
    if(!committed&&!delta&&!done)return;
    NSString *key=v[@"item_id"];
    if(!identifier(key)){halt(true);return;}
    if(link.retired.contains(utf(key)))return;
    if(link.slots.empty()){halt(true);return;}
    auto slot=std::find_if(link.slots.begin(),link.slots.end(),[&](auto &s){return [s.identifier isEqual:key];});
    if(slot==link.slots.end()){
        slot=std::find_if(link.slots.begin(),link.slots.end(),[](auto &s){return s.identifier==nil;});
        if(slot==link.slots.end()){halt(true);return;}
        slot->identifier=key;
    }
    auto retire=[&](){
        if(practice)finishedCloud(link.epoch,slot->slot,slot->text);
        link.retired.insert(utf(slot->identifier));
        link.slots.erase(slot);
    };
    if(committed){
        if(!link.waiting||slot->closed||int(slot->slot)!=link.committing){halt(true);return;}
        slot->closed=true;
        if(slot->complete)retire();
        link.committing=-1;link.waiting=false;drain();return;
    }
    if(slot->complete)return;
    NSString *words=v[delta?@"delta":@"transcript"];
    if(!transcript(words)||slot->text.size()>262144){halt(true);return;}
    if(done)slot->text=utf(words);else slot->text+=utf(words);
    bool changed=engine.session.assist(link.epoch,slot->slot,++slot->version,slot->text,done);
    if(done){
        ++link.complete;slot->complete=true;
        if(slot->closed)retire();
    }
    if(changed){
        ++link.updates;
        if(takeClock.token==link.epoch&&!takeClock.network)takeClock.network=CACurrentMediaTime();
        if(!testing)syncEditor();
    }
}
static void receive(){
    auto ws=link.socket;
    [ws receiveMessageWithCompletionHandler:^(NSURLSessionWebSocketMessage *msg,NSError *err){
        if(!attached(ws)){remainingCloud(ws,msg,err);return;}
        if(err||!msg){halt(true);return;}
        auto d=msg.type==NSURLSessionWebSocketMessageTypeString?[msg.string dataUsingEncoding:NSUTF8StringEncoding]:msg.data;
        id v=d?[NSJSONSerialization JSONObjectWithData:d options:0 error:nil]:nil;
        if(![v isKindOfClass:NSDictionary.class]){halt(true);return;}
        event(v);
        if(attached(ws))receive();
    }];
}
static void begin(Token token){
    halt();failed=false;
    if(!active())return;
    link.epoch=token;
    auto cfg=NSURLSessionConfiguration.ephemeralSessionConfiguration;
    cfg.requestCachePolicy=NSURLRequestReloadIgnoringLocalCacheData;
    cfg.URLCache=nil;cfg.HTTPCookieStorage=nil;cfg.URLCredentialStorage=nil;
    cfg.timeoutIntervalForRequest=8;cfg.timeoutIntervalForResource=620;
    auto req=[NSMutableURLRequest requestWithURL:[NSURL URLWithString:@"wss://api.openai.com/v1/realtime?intent=transcription"]];
    [req setValue:[@"Bearer " stringByAppendingString:credential] forHTTPHeaderField:@"Authorization"];
    link.session=[NSURLSession sessionWithConfiguration:cfg delegate:nil delegateQueue:NSOperationQueue.mainQueue];
    auto ws=[link.session webSocketTaskWithRequest:req];
    link.socket=ws;
    ws.maximumMessageSize=1<<20;
    engine.relay=relay;
    [ws resume];indicator();receive();
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,6*NSEC_PER_SEC),dispatch_get_main_queue(),^{
        if(attached(ws)&&!link.ready)halt(true);
    });
}
}
