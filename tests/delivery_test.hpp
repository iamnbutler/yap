#pragma once
#include <poll.h>
static bool armed=false;
static unsigned changes=0;
@interface TimedInput : NSTextView
@end
@implementation TimedInput
-(void)setAccessibilitySelectedText:(NSString*)text{
    ++changes;
    [super setAccessibilitySelectedText:text];
    if(armed){
        armed=false;
        double stamp=[self.string isEqual:spokenFixture?@"Please open the file.":@"Timing probe."]?CACurrentMediaTime():0;
        fwrite(&stamp,sizeof stamp,1,stdout);fflush(stdout);
    }
}
@end
@interface KeyInput : NSTextView
@end
@implementation KeyInput
-(BOOL)accessibilityIsAttributeSettable:(NSString *)attribute{
    if([attribute isEqual:NSAccessibilitySelectedTextAttribute])return NO;
    return [super accessibilityIsAttributeSettable:attribute];
}
-(BOOL)isAccessibilitySelectorAllowed:(SEL)selector{
    if(selector==@selector(setAccessibilitySelectedText:))return NO;
    return [super isAccessibilitySelectorAllowed:selector];
}
@end
@interface IgnoreInput : NSTextView
@end
@implementation IgnoreInput
-(void)setAccessibilitySelectedText:(NSString *)text{}
@end
static int fixture(){
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [NSApp finishLaunching];
    auto win=[[NSWindow alloc] initWithContentRect:NSMakeRect(60,60,360,480) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
    win.alphaValue=0;win.ignoresMouseEvents=YES;win.hidesOnDeactivate=NO;
    auto a=[[NSTextView alloc]initWithFrame:NSMakeRect(0,0,360,80)];
    NSTextView *b=[[TimedInput alloc]initWithFrame:NSMakeRect(0,90,360,80)];
    NSTextView *keys=[[KeyInput alloc]initWithFrame:NSMakeRect(0,180,360,80)];
    NSTextView *ignore=[[IgnoreInput alloc]initWithFrame:NSMakeRect(0,300,360,80)];
    NSTextView *held=[[NSTextView alloc]initWithFrame:NSMakeRect(0,390,360,70)];
    auto secret=[[NSSecureTextField alloc]initWithFrame:NSMakeRect(0,270,360,24)];
    a.string=@"start field";b.string=@"left|right";keys.string=@"<>";
    for(auto v:{a,b,keys,ignore,held}){v.richText=NO;[win.contentView addSubview:v];}
    [win.contentView addSubview:secret];
    [NSApp activate];[win makeKeyAndOrderFront:nil];[win makeFirstResponder:a];
    auto pumpEvents=[](double period){
        NSDate *until=[NSDate dateWithTimeIntervalSinceNow:period];
        while([until timeIntervalSinceNow]>0)@autoreleasepool{
            auto event=[NSApp nextEventMatchingMask:NSEventMaskAny untilDate:until inMode:NSDefaultRunLoopMode dequeue:YES];
            if(event)[NSApp sendEvent:event];
        }
    };
    pumpEvents(.08);
    puts("ready");fflush(stdout);
    NSFileHandle *input=NSFileHandle.fileHandleWithStandardInput;
    __block unsigned base=0;
    __block bool quit=false;
    input.readabilityHandler=^(NSFileHandle *handle){
        auto data=[handle availableData];
        dispatch_async(dispatch_get_main_queue(),^{
            if(!data.length)quit=true;
            for(NSUInteger i=0;i<data.length;i++){
                char c=((const char *)data.bytes)[i];
                if(c=='r'){b.string=@"";[win makeFirstResponder:b];b.selectedRange=NSMakeRange(0,0);armed=true;}
                if(c=='u'){b.string=@"left|right";armed=false;}
                if(c=='b'){[win makeFirstResponder:b];b.selectedRange=NSMakeRange(5,0);base=changes;}
                if(c=='v'&&(changes!=base||![b.string isEqual:@"left|right"]||!NSEqualRanges(b.selectedRange,NSMakeRange(5,0))))c='!';
                if(c=='w'&&(changes!=base+1||![b.string isEqual:@"left|Okay.right"]||!NSEqualRanges(b.selectedRange,NSMakeRange(10,0))))c='!';
                if(c=='a')[win makeFirstResponder:a];
                if(c=='s'){[win makeFirstResponder:b];b.selectedRange=NSMakeRange(5,4);}
                if(c=='k'){[win makeFirstResponder:keys];keys.selectedRange=NSMakeRange(1,0);}
                if(c=='p')[win makeFirstResponder:secret];
                if(c=='i')[win makeFirstResponder:ignore];
                if(c=='h'){[win makeFirstResponder:held];held.selectedRange=NSMakeRange(held.string.length,0);}
                if(c=='q')quit=true;
                else {putchar(c);fflush(stdout);}
            }
        });
    };
    double until=CACurrentMediaTime()+(spokenFixture?45:7);
    while(!quit && CACurrentMediaTime()<until)pumpEvents(.01);
    input.readabilityHandler=nil;
    [win orderOut:nil];
    bool untouched=[a.string isEqual:@"start field"]&&!secret.stringValue.length&&!ignore.string.length;
    bool edits=[b.string isEqual:@"left|blue right"];
    bool typed=[keys.string isEqual:@"<The quick 🧭 fox jumps.>"];
    printf("receiver edits=%d unicodeKeys=%d untouched=%d\n",edits,typed,untouched);fflush(stdout);
    bool released=[held.string isEqual:@"note.note."];
    printf("Explicit same-text holds delivered twice=%d\n",released);
    return untouched&&edits&&typed&&released?0:1;
}
static int deliveryTest(){
    if(!AXIsProcessTrusted()){puts("Enable control access for Yap C++ to run this test");return 22;}
    testing=true;
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    [NSApp finishLaunching];panelSetup();panel.alphaValue=underlay.alphaValue=0;
    NSRunningApplication *prior=NSWorkspace.sharedWorkspace.frontmostApplication;
    NSTask *task=[NSTask new];
    task.executableURL=NSBundle.mainBundle.executableURL;
    task.arguments=@[spokenFixture?@"--speech-receiver":@"--fixture"];
    task.environment=@{};
    NSPipe *input=[NSPipe pipe],*ack=[NSPipe pipe];task.standardInput=input;task.standardOutput=ack;
    NSError *err=nil;
    if(![task launchAndReturnError:&err])return 23;
    if(![ack.fileHandleForReading availableData].length)return 24;
    fixturePID=task.processIdentifier;
    auto receiver=[NSRunningApplication runningApplicationWithProcessIdentifier:fixturePID];
    auto front=[](){return NSWorkspace.sharedWorkspace.frontmostApplication.processIdentifier==fixturePID;};
    bool synced=true;
    AVAudioPCMBuffer *pcm=nil;
    if(spokenFixture){
        auto f=[[AVAudioFile alloc]initForReading:[NSURL fileURLWithPath:spokenFixture] error:nil];
        if(!f||f.length<=0||f.length>=3*f.processingFormat.sampleRate)return 27;
        pcm=[[AVAudioPCMBuffer alloc]initWithPCMFormat:f.processingFormat frameCapacity:AVAudioFrameCount(f.length)];
        if(!pcm||![f readIntoBuffer:pcm error:nil]||!pcm.floatChannelData)return 28;
    }
    auto command=[&](char c){
        [input.fileHandleForWriting writeData:[NSData dataWithBytes:&c length:1]];
        if(c!='q'){
            auto reply=[ack.fileHandleForReading availableData];
            synced&=reply.length==1&&*(const char*)reply.bytes==c;
        }
        pump(.018);
    };
    if(!front()){[receiver activateWithOptions:0];pump(.10);}
    auto begin=[&](NSString *words){
        hide();
        double start=CACurrentMediaTime();
        if(!front()||!engine.start((words||!pcm)?48000:pcm.format.sampleRate))return false;
        takeClock={engine.session.gate.token,start};
        prepareInput();mode=Rec;place();syncEditor();[panel orderFrontRegardless];[panel makeKeyWindow];[panel makeFirstResponder:writer];
        takeClock.order=CACurrentMediaTime();
        if(words)[writer insertText:words replacementRange:NSMakeRange(NSNotFound,0)];
        pump(.015);
        return panel.keyWindow&&panel.firstResponder==writer;
    };
    auto send=[&](char field,NSString *words,Mode expected,bool change=false){
        if(!begin(words)){printf("begin failed foreground=%d key=%d\n",front(),panel.keyWindow);return false;}
        command(field);
        auto opened=revealed;
        bool key=panel.keyWindow;
        toggle();
        bool locked=target.processIdentifier==fixturePID&&rememberedWindow&&rememberedField;
        bool closed=!panel.visible;
        if(change)command('a');
        double until=CACurrentMediaTime()+.4;
        while(finishing&&CACurrentMediaTime()<until)pump(.005);
        pump(.012);
        bool noFlash=closed&&!panel.keyWindow&&!panel.visible&&opened==revealed;
        printf("field=%c active=%d locked=%d stayedClosed=%d status=%d\n",field,front(),locked,noFlash,int(mode));
        return key&&locked&&noFlash&&synced&&mode==expected&&!finishing;
    };
    bool timedOk=true;
    if(latency){
        profile::Samples ready,dismiss,delivery,settled,preview,final;
        int trials=spokenFixture?10:18;
        for(int i=0;i<trials;i++)@autoreleasepool{
            double beginAt=CACurrentMediaTime();
            if(!begin(spokenFixture?nil:@"Timing probe.")){timedOk=false;break;}
            ready.take(beginAt);
            command('r');
            double injected=0;
            if(spokenFixture){
                auto hz=pcm.format.sampleRate;
                mic=std::make_shared<Ingress<>>();mic->hz.store(hz);
                auto receiverBlock=::receiver(mic);
                double origin=CACurrentMediaTime();
                mic->requested=origin;
                if(i%2==0)injected=origin;
                for(unsigned pos=0;pos<pcm.frameLength;)@autoreleasepool{
                    unsigned n=std::min(unsigned(pcm.frameLength-pos),unsigned(hz*.01));
                    auto wait=origin+(pos+n)/hz-CACurrentMediaTime();
                    if(wait>0)pump(wait);
                    AudioBufferList list={1,{{1,UInt32(sizeof(float)*n),pcm.floatChannelData[0]+pos}}};
                    AudioTimeStamp stamp{};
                    stamp.mHostTime=[AVAudioTime hostTimeForSeconds:origin+pos/hz];
                    if(pos||injected)stamp.mFlags=kAudioTimeStampHostTimeValid;
                    receiverBlock(&stamp,n,&list);
                    if(pos+n<pcm.frameLength&&!drainInput()){timedOk=false;break;}
                    pos+=n;
                }
                if(takeClock.text<=origin){timedOk=false;break;}
                preview.ms.push_back((takeClock.text-origin)*1000);
            }
            hiddenAt=0;
            double endAt=CACurrentMediaTime();
            toggle();
            if(!hiddenAt||panel.visible){timedOk=false;break;}
            double until=CACurrentMediaTime()+.6;
            while(finishing&&CACurrentMediaTime()<until)pump(.001);
            settled.take(endAt);
            struct pollfd fd={ack.fileHandleForReading.fileDescriptor,POLLIN,0};
            if(mode!=Done||finishing||poll(&fd,1,250)!=1){timedOk=false;break;}
            auto sample=[ack.fileHandleForReading readDataOfLength:sizeof(double)];
            double received=0;
            if(sample.length!=sizeof received){timedOk=false;break;}
            memcpy(&received,sample.bytes,sizeof received);
            if(received<hiddenAt || hiddenAt<endAt){timedOk=false;break;}
            auto record=lastClock;
            if(!record.token||record.hidden<record.stop||record.final<record.stop||
               record.handed<record.final||record.handed<received||timingMenu(record).numberOfItems<5){timedOk=false;break;}
            if(std::abs(record.render-injected)>.000001||bool(record.requested)!=bool(spokenFixture)||
               (spokenFixture&&record.mic<record.requested)){timedOk=false;break;}
            if(spokenFixture&&local::ready!=record.parakeet){timedOk=false;break;}
            final.ms.push_back((record.final-endAt)*1000);
            dismiss.ms.push_back(1000*(hiddenAt-endAt));delivery.ms.push_back(1000*(received-endAt));
        }
        ready.show("open_type_plus_15ms");dismiss.show("orderOut");delivery.show("stop_to_receiver");settled.show("stop_to_settled");
        preview.show("audio_to_first_words");final.show("stop_to_final");
        if(int(delivery.ms.size())!=trials)timedOk=false;
        command('u');
    }
    bool ok=true;
    if(!latency){
        for(bool word:{false,true}){
            if(!begin(nil)){ok=false;break;}
            command('b');
            auto&s=engine.session;
            auto t=s.gate.token;
            if(s.voice(0)!=0||s.closeVoice()!=0||!s.hear(t,0,"Okay.","",true)){ok=false;break;}
            std::vector<float> room(50*480,.00001f);
            std::fill_n(room.data()+21*480,word?4*480:480,word?.000014f:.0005f);
            engine.tape.feed(room,[](auto,bool){});
            auto opened=revealed;
            toggle();
            bool closed=!panel.visible&&target.processIdentifier==fixturePID&&rememberedWindow&&rememberedField;
            double deadline=CACurrentMediaTime()+.5;
            while(finishing&&CACurrentMediaTime()<deadline)pump(.002);
            pump(.075);
            command(word?'w':'v');
            bool certain=word?(mode==Done&&s.gate.phase==Issued):(mode==Hold&&s.gate.phase==Aborted&&
                [notice isEqual:@"Possible background noise · Copy Last Transcript"]);
            ok=ok&&closed&&front()&&synced&&certain&&!finishing&&!panel.visible&&opened==revealed&&[last isEqual:@"Okay."];
            printf("Same transcript speech=%d closed=%d receiver=%d decision=%d kept=%d\n",word,closed,synced,certain,[last isEqual:@"Okay."]);
            if(!ok)break;
        }
        command('u');
    }
    for(unsigned k:{kVK_Option,kVK_RightOption}){
        command('h');
        optionFlags(k,NSEventModifierFlagOption,1.);
        optionAction(true,false,300);
        bool focused=holding()&&live()&&front()&&panel.visible&&!panel.keyWindow;
        engine.typed("note.");
        optionFlags(k,0,1.56);
        optionFlags(k,0,1.57);
        double deadline=CACurrentMediaTime()+.5;
        while(finishing&&CACurrentMediaTime()<deadline)pump(.002);
        ok=focused&&mode==Done&&!finishing&&!panel.visible&&front()&&ok;
    }
    ok=send('b',@"red ",Done)&&ok;
    ok=send('s',@"blue ",Done)&&ok;
    ok=send('k',@"The quick 🧭 fox jumps.",Done)&&ok;
    ok=send('b',@"reject",Hold,true)&&ok;
    ok=send('i',@"ignored",Hold)&&ok;
    ok=send('p',@"reject",Hold)&&ok;
    if(begin(@"cancel")){discardTake();pump(.03);ok=ok&&engine.session.gate.phase==Aborted;}else ok=false;
    hide();
    if(front())[prior activateWithOptions:0];
    command('q');[task waitUntilExit];
    auto status=[ack.fileHandleForReading readDataToEndOfFile];
    printf("%s",[[NSString alloc]initWithData:status encoding:NSUTF8StringEncoding].UTF8String);
    if(!timedOk||!ok||task.terminationStatus!=0)return 25;
    puts("Delivery passed");
    return 0;
}
