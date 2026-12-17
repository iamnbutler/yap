#import <ApplicationServices/ApplicationServices.h>
static int stale,posted;
static char scenario;
static void sendEvent(pid_t pid,CGEventRef event){
    if(CGEventGetType(event)==kCGEventKeyDown)++posted;
    CGEventPostToPid(pid,event);
}
#define CGEventPostToPid sendEvent
static thread_local bool hideFocus,hideRange;
static thread_local unsigned missingFocus;
static thread_local bool failChildren;
static AXError probe(AXUIElementRef e,CFStringRef key,CFTypeRef *out){
    if(missingFocus&&CFEqual(key,kAXFocusedUIElementAttribute)){
        --missingFocus;*out=nullptr;return kAXErrorNoValue;
    }
    if(posted==1&&scenario=='S'&&CFEqual(key,kAXSubroleAttribute)){
        *out=CFRetain(kAXSecureTextFieldSubrole);return kAXErrorSuccess;
    }
    if(posted==1&&stale>0){
        if(CFEqual(key,kAXSelectedTextRangeAttribute)){
            CFRange range={0,0};
            *out=AXValueCreate(kAXValueTypeCFRange,&range);return kAXErrorSuccess;
        }
        if(CFEqual(key,kAXNumberOfCharactersAttribute)){
            --stale;int n=1;*out=CFNumberCreate(nullptr,kCFNumberIntType,&n);return kAXErrorSuccess;
        }
    }
    if((hideFocus&&CFEqual(key,kAXFocusedUIElementAttribute))||
       (hideRange&&CFEqual(key,kAXSelectedTextRangeAttribute))){
        *out=nullptr;return kAXErrorNoValue;
    }
    auto err=AXUIElementCopyAttributeValue(e,key,out);
    if(failChildren&&CFEqual(key,kAXChildrenAttribute)&&err==kAXErrorSuccess&&*out&&
       CFGetTypeID(*out)==CFArrayGetTypeID()&&!CFArrayGetCount((CFArrayRef)*out)){
        CFRelease(*out);*out=nullptr;failChildren=false;return kAXErrorNoValue;
    }
    return err;
}
#define AXUIElementCopyAttributeValue probe
#define main deckMain
#include "main.mm"
#undef main
static int pageTest(){
    if(!AXIsProcessTrusted()||!appearance())return 22;
    if(emptyLeaf(kAXErrorNoValue,@[])||emptyLeaf(kAXErrorSuccess,nil)||emptyLeaf(kAXErrorSuccess,@0)||!emptyLeaf(kAXErrorSuccess,@[]))return 27;
    slackComposer=+[](){return strchr("v349",scenario)!=nullptr;};
    testing=true;
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];[NSApp finishLaunching];panelSetup();panel.alphaValue=underlay.alphaValue=0;

    NSTask *task=[NSTask new];auto env=NSProcessInfo.processInfo.environment;
    task.executableURL=[NSURL fileURLWithPath:env[@"ELECTRON"]];
    auto dir=env[@"PROFILE"];
    task.arguments=@[[NSFileManager.defaultManager.currentDirectoryPath stringByAppendingPathComponent:@"tools/composer.cjs"],dir];task.environment=@{};
    NSPipe *input=[NSPipe pipe],*ack=[NSPipe pipe];task.standardInput=input;task.standardOutput=ack;
    if(![task launchAndReturnError:nil])return 23;
    fixturePID=task.processIdentifier;
    auto command=[&](char c){
        if(c)[input.fileHandleForWriting writeData:[NSData dataWithBytes:&c length:1]];
        if(c=='q')return true;
        struct pollfd fd={ack.fileHandleForReading.fileDescriptor,POLLIN,0};
        if(poll(&fd,1,c?700:6000)!=1)return false;
        auto d=[ack.fileHandleForReading readDataOfLength:1];
        return d.length==1&&*(const char*)d.bytes=='1';
    };
    if(!command(0))return 24;
    auto front=[](){return outside().processIdentifier==fixturePID;};
    pump(.08);
    if(!front()){[[NSRunningApplication runningApplicationWithProcessIdentifier:fixturePID] activateWithOptions:0];pump(.14);}
    bool success=true;
    for(char c:std::string(env[@"QUICK"]?"t":env[@"CASES"]?env[@"CASES"].UTF8String:"bABCDEFGHIJKLMNOPQRSTUVWXYZivye0123456789csnjalxpfmuzdoghkw"))@autoreleasepool{
        if(!front()||!command(c)){printf("focus failed %c receiver=%d\n",c,front());success=false;break;}
        pump(.06);hide();prepareInput();
        if(!front()||!engine.start(48000)){success=false;break;}
        diagnostics::current={};
        mode=Rec;place();syncEditor();[panel orderFrontRegardless];[panel makeKeyWindow];[panel makeFirstResponder:writer];
        auto &s=engine.session;
        NSString *v=@"The generated composer receives this sample once.";
        if(strchr("ABCDEFGHILMNOPQRST",c))v=@"We are using C++, and C++ works here.";
        if(strchr("UWZcv12",c))v=@"We don't think it's ready yet.";
        if(c=='V')v=@"We don\u2019t think it\u2019s ready yet.";
        if(strchr("Xi59",c))v=@"He said \"ready\" to begin now.";
        if(c=='y')v=@"The last word is don't.";
        if(c=='e')v=@"We don't ship C++ without checking every build.";
        if(c=='0')v=@"I can't.";
        if(c=='3'||c=='4')v=@"We can't erase earlier words while typing more words.";
        if(c=='Y')v=@"We test spaces inside this box.";
        if(c=='B')v=@"We are writing C++! Try C++ now.";
        if(c=='C')v=@"C++ is great.  Check the project.";
        if(c=='D')v=@"Check this code (C++), please.";
        if(c=='E')v=@"The ordinary sentence ends here.";
        if(c=='F')v=@"Please build the C++ project and check the compiler.";
        if(c=='G')v=@"C++ is the language we use for audio.";
        if(c=='H')v=@"The new editor was written in C++.";
        if(c=='s'||c=='z')v=@"Short.";
        if(c=='l')v=[@[v,v,v,v,v,v] componentsJoinedByString:@" "];
        if(c=='J'||c=='K'){
            if(s.voice(0)!=0||!s.hear(s.gate.token,0,"",c=='J'?"We can't use this":"We can't use green for this",false))return 26;
            syncEditor();
            if(c=='K')writer.selectedRange=[writer.string rangeOfString:@"green"];
            [writer insertText:c=='J'?@"C++":@"blue" replacementRange:NSMakeRange(NSNotFound,0)];
            if(c=='J'&&s.voice(1)!=2)return 26;
            v=c=='J'?@"We can't use this C++ and expect it to work.":@"We can't use blue for this example.";
        }else if(s.voice(0)!=0||s.closeVoice()!=0||!s.hear(s.gate.token,0,v.UTF8String,"",c!='1'))return 26;
        syncEditor();
        if(c=='a')for(NSString *letter in @[@"F",@"i",@"n",@"a",@"l"])[writer insertText:letter replacementRange:NSMakeRange(NSNotFound,0)];
        pump(c=='b'?2.7:.16);
        id initial=preparedField;
        if(!panel.keyWindow||!front()){printf("overlay failed %c receiver=%d panel=%d\n",c,front(),panel.keyWindow);success=false;break;}
        double then=CACurrentMediaTime();
        if(c=='x'){discardTake();pump(.1);bool untouched=command('r')&&s.gate.phase==Aborted;
            printf("cancel=%d\n",untouched);success&=untouched;continue;}
        hideFocus=strchr("poh",c);
        hideRange=c=='h';failChildren=c=='g';
        missingFocus=c=='6'?3:c=='7'?12:c=='8'?2:0;
        scenario=c;posted=0;stale=c=='T'?4:0;
        if(c=='a')[writer insertNewline:nil];else toggle();
        hideFocus=hideRange=false;
        if(strchr("JK1",c)){
            auto t=s.gate.token;
            pump(c=='1'?.18:.002);
            if(posted||s.gate.phase!=Drain||!finishing)return 30;
            if(c=='J'){
                if(!s.hear(t,2,"And expect it to work.","",true))return 31;
                changed();pump(.018);
                if(posted||s.gate.phase!=Drain||!finishing)return 32;
            }
            if(!s.hear(t,0,c=='J'?"We can't use this.":c=='K'?"We can't use green for this example.":v.UTF8String,"",true))return 33;
            changed();
            if(s.hear(t,0,"Duplicate","",true))return 34;
        }
        if(strchr("dokw8",c)&&!command('!'))return 28;
        id cur=rememberedField;
        bool eq=[initial isEqual:cur];
        auto ct=stopCaret;
        bool web=webField(cur);
        while(finishing&&CACurrentMediaTime()-then<3)pump(.002);
        if(c=='6'&&missingFocus)return 35;
        missingFocus=0;
        double ms=(CACurrentMediaTime()-then)*1000;
        pump(.065);
        bool ok=command('r');
        pump(.10);ok=command('r')&&ok;
        int code=strchr("ng",c)?0:strchr("dot78",c)?4:strchr("kh",c)?11:c=='w'?3:strchr("zX",c)?14:strchr("fmuNOPQSYZc345",c)?13:strchr("Wivye0129JK",c)?16:15;

        bool desired=mode==(code>=15?Done:Hold)&&!finishing&&!panel.visible&&ok&&diagnostics::current.delivery==code;
        if(isupper(c)||code==16)desired&=[last isEqual:c=='C'?@"C++ is great. Check the project.":v]&&!stale;
        if(code==13){
            auto stage=diagnostics::current.partialStage;
            printf("partialStage=%lld ",stage);
            desired&=stage>0&&stage<=22;
            if(c=='S')desired&=stage==6;
            if(c=='Q')desired&=stage==14&&posted==1;
            if(c=='N')desired&=posted==2;
            if(c=='3'||c=='4')desired&=stage==(c=='3'?20:18)&&posted==2;
            if(c=='5')desired&=stage==15&&posted==1;
            if(c=='Y')desired&=stage==21&&posted==1;
            if(c=='c')desired&=stage==22&&posted==1;
            if(c=='Z'||c=='P')desired&=stage==18&&posted==1;
        }
        if(strchr("LRT",c))desired&=posted==3;
        if(strchr("po678",c))desired&=eq&&ct.range.location==0&&web;
        if(c=='7'||c=='8')desired&=posted==0;
        if(c=='h')desired&=initial&&!cur;
        if(c=='g')desired&=!failChildren;
        failChildren=0;
        printf("case=%c web=%d prepared=%d same=%d stop=%ld/%ld code=%lld DOM=%d ms=%.1f %s\n",c,web,!!initial,eq,long(ct.range.location),long(ct.count),diagnostics::current.delivery,ok,ms,desired?"pass":"FAIL");fflush(stdout);
        success&=desired;
    }
    hide();

    if(task.running)command('q');
    [task waitUntilExit];
    if(!success||task.terminationStatus)return 25;
    puts("Electron delivery passed");return 0;
}
int main(int argc,const char **){
    @autoreleasepool{
        [NSApplication sharedApplication];

        if(argc==1)return pageTest();
        return 1;
    }
}
