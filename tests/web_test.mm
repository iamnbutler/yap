#define main deckMain
#include "main.mm"
#undef main
#import <WebKit/WebKit.h>
static NSString *webPayload=@"When I stop talking, the last word stays here.";
static NSString *document=@"<!doctype html><meta charset=utf-8><title>Yap input test</title><input id=other><br><textarea rows=3 id=box></textarea><br><input id=line><br><div id=rich contenteditable=true>Type</div><br><input type=password id=locked><br><button id=button>Pause</button><script>"
"let kind, changes=0; document.addEventListener('input',()=>++changes);let el=null;"
"function reset(id){kind=id;if(['same','redirect','unicode','wrong','move','select','large'].includes(id))id='box';for(let t of [box,line,other,locked])t.value='';rich.textContent='';changes=0;el=document.getElementById(id);el.focus();"
"if(el===line){line.value='before: OLD after';line.setSelectionRange(8,11)}"
"if(kind==='same'){box.value='left teal right';box.setSelectionRange(5,9)}"
"if(kind==='redirect'){box.oninput=()=>{box.oninput=null;other.focus()}}"
"if(kind==='move'||kind==='select'){box.oninput=()=>{box.oninput=null;box.setSelectionRange(0,kind==='move'?0:3)}}if(kind==='wrong'){box.oninput=()=>{box.oninput=null;box.value='teal';box.setSelectionRange(4,4)}}"
"return el===document.activeElement;}"
"function report(){let state=0; if(el===box)state=box.value==='When I stop talking, the last word stays here.';"
"if(el===line)state=line.value==='before: When I stop talking, the last word stays here. after';"
"if(el===rich)state=rich.textContent==='When I stop talking, the last word stays here.';"
"if(kind==='same')state=box.value==='left blue right'&&changes===1;"
"if(kind==='unicode')state=box.value==='abcdefghijklmno🧭z'&&changes===2;"
"if(kind==='large')return +(box.value===''&&changes===0);if(kind==='redirect'||kind==='move'||kind==='select')state=box.value==='abcdefghijklmnop'&&changes===1;"
"if(kind==='wrong')state=box.value==='teal'&&changes===1;"
"if(el===locked||el===button)state=changes===0;return +(state&&(![box,line,rich].includes(el)||changes>0)&&other.value===''&&locked.value==='');}</script>";
static int pageReceiver(){
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];[NSApp finishLaunching];
    auto window=[[NSWindow alloc]initWithContentRect:NSMakeRect(30,40,460,340) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
    window.title=@"Yap input test";window.alphaValue=.001;window.ignoresMouseEvents=YES;
    auto config=[WKWebViewConfiguration new];config.websiteDataStore=WKWebsiteDataStore.nonPersistentDataStore;
    auto web=[[WKWebView alloc]initWithFrame:window.contentView.bounds configuration:config];
    [window.contentView addSubview:web];
    [web loadHTMLString:document baseURL:nil];
    [NSApp activate];[window makeKeyAndOrderFront:nil];[window makeFirstResponder:web];
    auto end=CACurrentMediaTime()+18.;
    auto step=[](double period){
        NSDate *until=[NSDate dateWithTimeIntervalSinceNow:period];
        while([until timeIntervalSinceNow]>0)@autoreleasepool{
            auto event=[NSApp nextEventMatchingMask:NSEventMaskAny untilDate:until inMode:NSDefaultRunLoopMode dequeue:YES];
            if(event)[NSApp sendEvent:event];
        }
    };
    while((web.loading||!web.title.length)&&CACurrentMediaTime()<end)step(.015);
    if(web.loading||!web.title.length)return 21;
    step(.08);
    auto file=NSFileHandle.fileHandleWithStandardInput;
    __block bool quit=false;
    file.readabilityHandler=^(NSFileHandle *handle){
        NSData *d=handle.availableData;
        dispatch_async(dispatch_get_main_queue(),^{
            if(d.length!=1){quit=true;return;}
            char cmd=*(const char*)d.bytes;
            if(cmd=='q'){quit=true;return;}
            NSString *script=cmd=='r'?@"report()":cmd=='e'?@"reset('same')":cmd=='u'?@"reset('unicode')":cmd=='f'?@"reset('redirect')":cmd=='m'?@"reset('move')":cmd=='s'?@"reset('select')":cmd=='l'?@"reset('large')":cmd=='w'?@"reset('wrong')":cmd=='a'?@"reset('box')":cmd=='b'?@"reset('line')":cmd=='c'?@"reset('rich')":cmd=='p'?@"reset('locked')":cmd=='d'?@"reset('button')":@"other.focus();true";
            [web evaluateJavaScript:script completionHandler:^(id result,NSError *error){
                putchar(!error&&[result boolValue]?'1':'0');fflush(stdout);
            }];
        });
    };
    putchar('1');fflush(stdout);
    while(!quit&&CACurrentMediaTime()<end)step(.005);
    file.readabilityHandler=nil;[window orderOut:nil];return quit?0:2;
}
static int pageTest(){
    if(!AXIsProcessTrusted()||!appearance())return 22;
    testing=true;
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];[NSApp finishLaunching];panelSetup();panel.alphaValue=underlay.alphaValue=0;
    auto prior=NSWorkspace.sharedWorkspace.frontmostApplication;
    NSTask *task=[NSTask new];task.executableURL=NSBundle.mainBundle.executableURL;
    task.arguments=@[@"--page-receiver"];task.environment=@{};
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
    for(char c:std::string("abceufmslwapd"))@autoreleasepool{
        if(!front()||!command(c)){printf("focus failed %c receiver=%d\n",c,front());success=false;break;}
        pump(.06);hide();prepareInput();pump(.05);
        if(!front()||!engine.start(48000)){success=false;break;}
        target=outside();id initial=focused(NSAccessibilityFocusedUIElementAttribute);
        mode=Rec;place();syncEditor();[panel orderFrontRegardless];[panel makeKeyWindow];[panel makeFirstResponder:writer];
        NSString *value=c=='e'||c=='w'?@"blue":c=='u'?@"abcdefghijklmno🧭z":c=='l'?[@"abcdefghijklmnop" stringByAppendingString:[@"e" stringByPaddingToLength:41 withString:@"\u0301" startingAtIndex:0]]:(c=='f'||c=='m'||c=='s')?@"abcdefghijklmnopNO":webPayload;
        [writer insertText:value replacementRange:NSMakeRange(NSNotFound,0)];pump(.04);
        if(!panel.keyWindow||!front()){printf("overlay failed %c receiver=%d panel=%d\n",c,front(),panel.keyWindow);success=false;break;}
        double then=CACurrentMediaTime();
        toggle();
        id cur=rememberedField;
        NSString *role=readAX(cur,kAXRoleAttribute),*subrole=readAX(cur,kAXSubroleAttribute);
        Boolean writable=false;
        auto writableStatus=cur?AXUIElementIsAttributeSettable((__bridge AXUIElementRef)cur,kAXSelectedTextAttribute,&writable):kAXErrorFailure;
        bool eq=[initial isEqual:cur];
        auto ct=caret(cur);
        while(finishing&&CACurrentMediaTime()-then<.75)pump(.002);
        double ms=(CACurrentMediaTime()-then)*1000;
        pump(.065);
        bool ok=command('r');
        pump(.10);ok=command('r')&&ok;
        bool desired=mode==((c=='p'||c=='d'||c=='w'||c=='f'||c=='m'||c=='s'||c=='l')?Hold:Done)&&!finishing&&!panel.visible&&ok;
        printf("web=%c role=%s sub=%s equal=%d writable=%d err=%d pos=%ld count=%ld mode=%d result=%d reason=%s ms=%.1f %s\n",c,role.UTF8String?:"-",subrole.UTF8String?:"-",eq,writable,writableStatus,long(ct.range.location),long(ct.count),int(mode),ok,notice.UTF8String?:"-",ms,desired?"pass":"FAIL");fflush(stdout);
        success&=desired;
    }
    hide();
    if(front())[prior activateWithOptions:0];
    if(task.running)command('q');
    [task waitUntilExit];
    if(!success||task.terminationStatus)return 25;
    puts("Embedded WebKit delivery passed");return 0;
}
int main(int argc,const char **argv){
    @autoreleasepool{
        [NSApplication sharedApplication];
        if(argc==2&&!strcmp(argv[1],"--page-receiver"))return pageReceiver();
        if(argc==1)return pageTest();
        return 1;
    }
}
