#pragma once
@interface ScoreSocket : NSObject
@property unsigned sent,reads,closed,invalidated;
@end
@implementation ScoreSocket
-(void)cancel{++_closed;}
-(void)invalidateAndCancel{++_invalidated;}
-(void)sendMessage:(id)m completionHandler:(void (^)(NSError *))block{++_sent;}
-(void)receiveMessageWithCompletionHandler:(void (^)(NSURLSessionWebSocketMessage *,NSError *))block{++_reads;}
@end
static int voiceCheckTests(NSString* audio=nil){
    auto fm=NSFileManager.defaultManager;
    auto scratch=[[NSURL fileURLWithPath:NSTemporaryDirectory() isDirectory:YES]URLByAppendingPathComponent:NSUUID.UUID.UUIDString isDirectory:YES];
    if(![fm createDirectoryAtURL:scratch withIntermediateDirectories:NO attributes:@{NSFilePosixPermissions:@0700} error:nil])return 172;
    auto run=[&]()->int{
        auto file=[scratch URLByAppendingPathComponent:@"Scores/VoiceCheck.json"];
        auto form=checkWindow=[[VoiceWindow alloc]initAt:file];
        auto window=form.window;
        window.appearance=[NSAppearance appearanceNamed:NSAppearanceNameAqua];window.alphaValue=0;
        [window orderBack:nil];
        if(!studyActive()||form.failedSave||form->study.total().reads!=0)return 173;
        auto capture=[&](NSString *name){
            auto view=window.contentView;
            [view layoutSubtreeIfNeeded];[view displayIfNeeded];
            auto image=[view bitmapImageRepForCachingDisplayInRect:view.bounds];
            [view cacheDisplayInRect:view.bounds toBitmapImageRep:image];
            auto path=[NSString stringWithFormat:@"build/shots/%@.png",name];
            return [[image representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:path atomically:YES];
        };
        for(unsigned i=0;i<50;i++){
            form->study.page=i;[form displayPrompt];
            for(NSTextField *field in @[form.headline,form.cue,form.privacy,form.count,form.score])
                if([field.cell cellSizeForBounds:NSMakeRect(0,0,NSWidth(field.bounds),2048)].height>NSHeight(field.bounds)+1){
                    printf("Prompt %u clipped %.1f %s\n",i,NSHeight(field.bounds),field.stringValue.UTF8String);return 174;
                }
        }
        auto reserved=cursor.token;
        last=@"prior dictation";
        auto &s=engine.session;
        auto mockWords=[&](string what){
            if(!practice||practice!=s.gate.token||practice!=form->pendingTake||target||external||rememberedField||rememberedWindow)return false;
            if(s.voice(0)!=0||s.closeVoice()!=0)return false;
            return s.hear(practice,0,std::move(what),"",true);
        };
        auto safe=[&](){return !practice&&!form->pendingTake&&!live()&&!finishing&&!panel.visible&&
            !target&&!external&&!payload&&cursor.token==reserved&&[last isEqual:@"prior dictation"];};
        [form chooseIndex:0];start(true);
        takeClock.key=takeClock.start-.300;
        takeClock.input(takeClock.key+.065,takeClock.key+.117,takeClock.start+.008);
        [form chooseIndex:2];
        if(form->study.page!=0||!mockWords("synthetic unrelated phrase in a room"))return 175;
        finish();
        if(!stopping||s.gate.phase!=Polish||!finishing||panel.visible)return 223;
        changed();
        if(!stopping||s.gate.phase!=Polish||!practice||!form->pendingTake||form->study.measured(0))return 224;
        pump(.05);
        if(!safe()||!form->study.measured(0)||form->study.total().delivered==0||![form.heard.stringValue containsString:@"unrelated"])return 176;
        form.omit.state=NSControlStateValueOn;[form label:nil];
        if(form->study.total().reads)return 177;
        form.omit.state=NSControlStateValueOff;[form label:nil];
        if(form->study.total().reads!=1)return 178;
        auto data=terms::read(file);
        struct stat info{};
        if(!data||[data rangeOfCharacterFromSet:[[NSCharacterSet characterSetWithCharactersInString:@"0123456789[],"] invertedSet]].location!=NSNotFound||
           stat(file.fileSystemRepresentation,&info)||(info.st_mode&0777)!=0600)return 179;
        voice::Study copy;
        if(!readings::decode(data,copy)||![readings::encode(copy)isEqual:data]||readings::decode(@"[1,-1,[]]",copy)||
            readings::decode(@"[1,0,[999]]",copy)||readings::decode(@"@",copy))return 180;
        NSMutableArray *v1=[NSJSONSerialization JSONObjectWithData:[data dataUsingEncoding:NSUTF8StringEncoding] options:NSJSONReadingMutableContainers error:nil];
        auto reencode=[&](){return [[NSString alloc]initWithData:[NSJSONSerialization dataWithJSONObject:v1 options:0 error:nil] encoding:NSUTF8StringEncoding];};
        if(copy.rows[0].sample.onset!=118||copy.rows[0].sample.drain!=309)return 225;
        if(copy.rows[0].sample.entry!=voice::Unknown||![readings::report(copy) containsString:@"Unclear 1/1"])return 239;
        v1[0]=@4;
        for(NSMutableArray *r in v1[2])[r removeObjectsInRange:NSMakeRange(23,2)];
        if(!readings::decode(reencode(),copy)||copy.rows[0].sample.entry!=voice::Unknown||copy.rows[0].sample.remote||copy.rows[0].sample.lag)return 247;
        v1[0]=@3;
        for(NSMutableArray *r in v1[2])[r removeLastObject];
        if(!readings::decode(reencode(),copy)||copy.rows[0].sample.entry||copy.rows[0].sample.drain!=309||
            [readings::report(copy) containsString:@"strong sound"])return 240;
        v1[0]=@2;
        for(NSMutableArray *r in v1[2])[r removeObjectsInRange:NSMakeRange(20,2)];
        if(!readings::decode(reencode(),copy)||!copy.rows[0].sample.build||copy.rows[0].sample.onset||
            copy.rows[0].sample.drain||[readings::paired(copy) containsString:@"Option →"])return 226;
        v1[0]=@1;
        for(NSMutableArray *r in v1[2])[r removeObjectsInRange:NSMakeRange(11,9)];
        if(!readings::decode(reencode(),copy)||copy.total().reads!=1||copy.rows[0].sample.build)return 201;
        v1[0]=@YES;
        if(readings::decode(reencode(),copy))return 202;
        v1[0]=@2;
        if(readings::decode(reencode(),copy))return 202;
        auto missing=form->study;
        auto &band=missing.rows[0].sample;
        band.entry=4;
        if(readings::decode(readings::encode(missing),copy))return 241;
        band.entry=voice::Early;
        if(readings::decode(readings::encode(missing),copy))return 242;
        missing=form->study;
        missing.rows[0].sample.onset=310;
        if(readings::decode(readings::encode(missing),copy))return 227;
        missing.rows[0].sample.onset=0;
        if(!readings::decode(readings::encode(missing),copy)||![readings::paired(copy) containsString:@"audio — (0)"])return 228;
        missing.rows[0].sample={20,1,0,400,32,121,22,1,38};
        if(readings::decode(readings::encode(missing),copy))return 203;
        missing.rows[0].sample={20,2,0,1100,32,221,20,1,0};
        if(readings::decode(readings::encode(missing),copy))return 204;
        {
            auto wrong=readings::encode(form->study);
            yap_result(s.gate.token,0,"stale comparison","",1);
            pump(.01);
            if(![readings::encode(form->study)isEqual:wrong]||readings::reference.take)return 214;
        }
        [form forward:nil];start(true);s.edit("typed test",0);finish();pump(.04);
        if(!safe()||form->study.rows[1].state!=voice::State::Edited||form->study.total().reads!=1)return 181;
        [form forward:nil];start(true);discardTake();pump(.02);
        if(!safe()||form->study.measured(2))return 182;
        start(true);if(!mockWords("must never be sent"))return 183;
        fail(@"Injected failure");
        if(!safe()||form->study.measured(2))return 184;
        start(true);if(!mockWords("must not score a new line"))return 185;
        ++form->study.page;finish();pump(.04);
        if(!safe()||form->study.total().reads!=1)return 186;
        start(true);finish();pump(.04);
        if(!safe()||!form->study.measured(3)||form->study.rows[3].score.delivered!=form->study.rows[3].score.words)return 187;
        start(true);if(!mockWords("this is a hidden window"))return 188;
        [window orderOut:nil];finish();pump(.04);
        if(!safe()||form->study.total().reads!=2)return 189;
        [window orderBack:nil];
        for(bool queued:{false,true}){
            [form chooseIndex:4];start(true);
            if(s.voice(0)!=0||s.closeVoice()!=0)return 190;
            auto t=practice;finish();
            if(!stopping||s.gate.phase!=Drain)return 225;
            if(!queued)pump(.02);
            [window close];pump(.02);
            if(!safe()||stopping||studyActive()||s.hear(t,0,"never deliver","",true))return 191;
            [window orderBack:nil];
        }
        {
            auto credential=follow::credential;
            auto requested=follow::requested,failed=follow::failed;
            auto ack=@{@"type":@"input_audio_buffer.committed",@"item_id":@"item-9"};
            auto reply=@{@"type":@"conversation.item.input_audio_transcription.completed",@"item_id":@"item-9",
                @"transcript":ns(string(voice::list[3].text))};
            auto change=[](NSDictionary *a,NSString *key,id value)->NSDictionary *{
                NSMutableDictionary *b=[a mutableCopy];b[key]=value;return b;
            };
            enum Case { After,Reverse,Half,HalfReverse,Early,EarlyReverse,Empty,Wrong,Lost,Replay,
                Corrupt,NoID,MixedID,Garbage,Expired,Preempt,Close,Rephrase,Pending,Two,Writing,Partial,
                OptOut,Disabled,Error,Failed,NotReady,Over,Stopped,Other,Last };
            for(int kind=0;kind<Last;kind++)@autoreleasepool{
                follow::requested=kind!=OptOut;follow::failed=false;follow::credential=@"fixture";
                [form chooseIndex:3];start(true);
                if(!mockWords("A different word."))return 248;
                if([form.privacy.cell cellSizeForBounds:NSMakeRect(0,0,NSWidth(form.privacy.bounds),2048)].height>NSHeight(form.privacy.bounds)+1)return 249;
                auto fake=[ScoreSocket new];
                auto &c=follow::link;
                c.epoch=practice;c.socket=(id)fake;c.session=(id)fake;
                c.ready=kind!=NotReady;c.waiting=true;c.committing=0;
                c.slots.push_back({0,nil,{},0,false,false});
                if(kind==Pending)c.pending.push_back({0,nil});
                if(kind==Two)c.slots.push_back({1,nil,{},0,false,false});
                if(kind==Writing)c.current=0;
                if(kind==Partial)c.bytes=2;
                if(kind==Stopped)c.waiting=false;
                if(kind==Other)++c.epoch;
                finish();
                if(kind==Early||kind==Half)follow::event(ack);
                if(kind==EarlyReverse||kind==HalfReverse)follow::event(reply);
                if(kind==Early)follow::event(reply);
                if(kind==EarlyReverse)follow::event(ack);
                pump(.035);
                auto &m=form->study.rows[3].sample;
                auto held=form.heard.stringValue;
                auto late=[&](NSDictionary* event,ScoreSocket *fixture){
                    auto data=[NSJSONSerialization dataWithJSONObject:event options:0 error:nil];
                    remainingCloud((id)fixture,[[NSURLSessionWebSocketMessage alloc]initWithData:data],nil);
                };
                bool settled=kind==Early||kind==EarlyReverse;
                bool skip=kind==Pending||kind==Two||kind==Writing||kind==Partial||kind==OptOut||kind==NotReady||kind==Stopped||kind==Other;
                if(!safe()||c.socket||s.gate.phase!=Issued||bool(m.remote)!=settled||
                    bool(readings::scoring.take)!=( !settled&&!skip)||![held containsString:@"different"])return 250;
                auto before=readings::encode(form->study);
                if(kind==Disabled)follow::requested=false;
                if(kind==Expired)readings::scoring.stop-=3;
                if(kind==Preempt){start(true);discardTake();}
                if(kind==Close){[window close];[window orderBack:nil];}
                if(kind==Rephrase){form.omit.state=NSControlStateValueOn;[form label:nil];}
                if(kind==Corrupt)late(change(reply,@"transcript",NSNull.null),fake);
                if(kind==NoID)late(change(ack,@"item_id",NSNull.null),fake);
                if(kind==MixedID)late(change(ack,@"item_id",@"a\nb"),fake);
                if(kind==Garbage)late(@{@"type":NSNull.null},fake);
                if(kind==Over)late(change(reply,@"transcript",[@"" stringByPaddingToLength:65537 withString:@"x" startingAtIndex:0]),fake);
                if(kind==Failed)late(@{@"type":@"conversation.item.input_audio_transcription.failed"},fake);
                if(kind==Error)late(@{@"type":@"error"},fake);
                if(kind==Lost)remainingCloud((id)fake,nil,[NSError errorWithDomain:NSURLErrorDomain code:-1 userInfo:nil]);
                if(kind==After){
                    late(change(reply,@"item_id",@"other"),[ScoreSocket new]);
                    late(@{@"type":@"conversation.item.input_audio_transcription.delta",@"item_id":@"item-9",@"delta":@"a"},fake);
                }
                if(kind==Reverse)late(reply,fake);
                if(kind!=Half)late(ack,fake);
                if(kind==Replay)late(ack,fake);
                if(kind==Wrong)late(change(reply,@"item_id",@"other"),fake);
                if(kind==Empty)late(change(reply,@"transcript",@""),fake);
                if(kind==Rephrase){form.omit.state=NSControlStateValueOff;[form label:nil];}
                late(reply,fake);late(ack,fake);late(reply,fake);
                if(!safe()||readings::scoring.take||fake.sent||fake.closed!=1||fake.invalidated!=1)return 251;
                if(kind!=Close&&kind!=Preempt&&![held isEqual:form.heard.stringValue])return 252;
                if(kind<=Empty){
                    unsigned expected=kind==Empty?1+form->study.rows[3].score.words:1;
                    if(m.remote!=expected||!m.lag||m.lag>2001||!readings::decode(terms::read(file),copy)||copy.rows[3].sample.remote!=expected)return 253;
                }else if(m.remote||m.lag||![before isEqual:readings::encode(form->study)])return 254;
                if(kind==After&&fake.reads!=2)return 255;
            }
            follow::requested=requested;follow::credential=credential;follow::failed=failed;
            printf("%d live reply schedules, cancellation, late score-only isolation and zero sends passed\n",Last);
        }
        form->study={};
        [form chooseIndex:20];if(!capture(@"voice-check"))return 192;
        start(true);if(!mockWords(string(voice::list[20].text)))return 193;
        finish();pump(.05);
        if(!safe()||form->study.total().delivered||!capture(@"voice-read"))return 194;
        if(audio){
            NSError *err=nil;
            auto f=[[AVAudioFile alloc]initForReading:[NSURL fileURLWithPath:audio] error:&err];
            if(!f||f.length<=0||f.length>480000)return 205;
            auto pcm=[[AVAudioPCMBuffer alloc]initWithPCMFormat:f.processingFormat frameCapacity:AVAudioFrameCount(f.length)];
            if(![f readIntoBuffer:pcm error:&err]||!pcm.floatChannelData)return 206;
            [form chooseIndex:0];start(true);
            auto readToken=practice;
            if(!readToken||!local::ready||!live())return 207;
            auto hz=f.processingFormat.sampleRate;
            engine.tape.setRate(hz);
            unsigned size=std::max(1u,unsigned(hz/100));
            for(unsigned pos=0;pos<pcm.frameLength;pos+=size){
                unsigned len=std::min(size,pcm.frameLength-pos);
                receivePCM(readToken,{pcm.floatChannelData[0]+pos,len});pump(len/hz);
            }
            finish();
            double until=CACurrentMediaTime()+4;
            while(CACurrentMediaTime()<until&&(practice||readings::reference.take))pump(.01);
            voice::Study recorded;
            if(!safe()||!form->study.measured(0)||readings::reference.stream||!readings::decode(terms::read(file),recorded))return 208;
            auto a=recorded.rows[0].sample;
            printf("Voice pair version=%u model=%u dBFS=%d duration_ms=%u first_ms=%d stop_ms=%d apple_errors=%d apple_ms=%d\n",a.build,a.source,a.level?1-int(a.level):0,a.audio,a.first?int(a.first)-1:-1,a.finish?int(a.finish)-1:-1,a.apple?int(a.apple)-1:-1,a.elapsed?int(a.elapsed)-1:-1);
            if(!a.build||a.source!=2||!a.level||!a.audio||!a.first||!a.finish||!a.apple||!a.elapsed||a.cloud)return 209;
            if(!a.entry||a.entry>voice::Unknown)return 243;
            printf("Practice opening category %u\n",a.entry);
            auto original=readings::encode(recorded);
            yap_result(readToken,0,"a later repeat","",1);pump(.02);
            if(![terms::read(file) isEqual:original]||!safe())return 210;
            static Decoder finished={nullptr,nullptr,[](void*,bool){},[](void*){}};
            for(unsigned k=0;k<3;k++){
                [form chooseIndex:k+1];start(true);
                auto token=practice;
                if(!token||s.voice(0)!=0||s.closeVoice()!=0)return 216;
                auto fast=speech_begin(0,0,16000,true);
                if(!fast)return 217;
                engine.streams.emplace(0,Engine::Pair{fast,nullptr,0,0,{},{},&finished});
                finish();
                yap_result(token,0,"Build the new C ?? app","",5);
                __block bool waiting=false;
                dispatch_async(dispatch_get_main_queue(),^{
                    waiting=engine.waiting(token,0)&&!panel.visible;
                    if(k==2)discardTake();
                });
                if(!k)yap_result(token,0,"Build the new C++ app","",1);
                pump(.16);
                if(!waiting||!safe()||engine.waiting(token,0))return 218;
                if(k==2){
                    if(readings::reference.take||form->study.measured(k+1))return 219;
                    continue;
                }
                NSString *result=k?@"Build the new C?? app.":@"Build the new C++ app.";
                if(![result isEqual:form.heard.stringValue])return 220;
                if(k){
                    if(!readings::reference.stream||form->study.rows[k+1].sample.apple)return 221;
                    yap_result(token,0,"Build the new C++ app","",1);pump(.03);
                }
                if(!safe()||readings::reference.take||!form->study.rows[k+1].sample.apple||![result isEqual:form.heard.stringValue])return 222;
            }
            puts("Host symbol deadline, timely rescue, silent cancellation and late score-only callback passed");
        }
        for(unsigned j=0;j<50;j++){
            auto phrase=voice::list[j];
            form->study.rows[j]={voice::State::Read,voice::score(phrase,phrase.text,phrase.text,phrase.text),
                {25,2,2,3000,58,468,32,1u+(j%6==2),79,122,184,j<8?1u:j<48?2u:3u,1u+(j%7==0),391}};
        }
        [form results:nil];
        if(form->study.total().reads!=50||!capture(@"voice-totals")||
           [form.metrics.cell cellSizeForBounds:NSMakeRect(0,0,NSWidth(form.metrics.bounds),2048)].height>NSHeight(form.metrics.bounds)+1)return 195;
        if(![form.metrics.stringValue containsString:@"First 40 ms 0/8     Later 0/40     Unclear 0/2"])return 244;
        auto changed=form->study;
        changed.rows[0].score.first=1;
        changed.rows[44].score.first=1;
        changed.rows[49].score.first=1;
        if(![readings::report(changed) containsString:@"First 40 ms 1/8     Later 1/40     Unclear 1/2"])return 245;
        changed.label(44,true);
        if(![readings::report(changed) containsString:@"Later 0/39"])return 246;
        [form compareResults:nil];
        if(!capture(@"voice-comparison")||![form.metrics.stringValue containsString:@"All pairs"]||
           ![form.metrics.stringValue containsString:@"audio 121 ms (50)"]||![form.metrics.stringValue containsString:@"read 183 ms (50)"]||
           ![form.metrics.stringValue containsString:@"Apple 78 ms"]||![form.metrics.stringValue containsString:@"Yap ready 31 ms"]||
           [form.metrics.cell cellSizeForBounds:NSMakeRect(0,0,NSWidth(form.metrics.bounds),2048)].height>NSHeight(form.metrics.bounds)+1)return 211;
        if([form.privacy.cell cellSizeForBounds:NSMakeRect(0,0,NSWidth(form.privacy.bounds),2048)].height>NSHeight(form.privacy.bounds)+1)return 215;
        if(!readings::decode(readings::encode(form->study),copy)||![readings::both(copy)isEqual:readings::both(form->study)])return 212;
        if(![form.metrics.stringValue containsString:@"OpenAI final replies 50    After stop 390 ms"]||
           ![form.metrics.stringValue containsString:@"OpenAI 8    Yap 0"])return 235;
        auto invalid=copy;
        auto &m=invalid.rows[0].sample;
        m.lag=2002;
        if(readings::decode(readings::encode(invalid),copy))return 236;
        m.lag=0;
        if(readings::decode(readings::encode(invalid),copy))return 237;
        m.lag=100;m.cloud=0;
        if(readings::decode(readings::encode(invalid),copy))return 238;
        copy.label(0,true);
        if(![readings::paired(copy) containsString:@"Measured 49"])return 213;
        start(true);
        if(!safe()||!studyBlocked())return 197;
        [window close];
        return 0;
    };
    auto result=run();
    if(practice)discardTake();
    [checkWindow.window orderOut:nil];checkWindow=nil;
    if(![fm removeItemAtURL:scratch error:nil])return 196;
    if(!result)puts("50 prompts fit, numeric scorecard, rephrasing, edits, silence, close, cancellation, stale and hidden take isolation passed");
    else printf("Voice Check error %d\n",result);
    return result;
}
