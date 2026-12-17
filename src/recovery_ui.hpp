@interface RecoveryWindow : NSWindow<NSWindowDelegate>
@end
namespace recovery{
static RecoveryWindow *window;
static NSMenuItem *menuItem;
static NSTextView *preview;
static NSString *selected,*progress;
static AVAudioPlayer *player;
static std::atomic<uint64_t> serial;
static void *stream;
static bool busy(){return live()||finishing||opening||priming||requesting||stopping;}
static void interrupt(){
    ++serial;
    if(stream){speech_end(stream,true);speech_drop(stream);stream=nullptr;}
    [player stop];player=nil;progress=nil;preview.string=@"";
}
static void result(uint64_t ticket,NSString *text){
    if(serial!=ticket||!stream)return;
    speech_drop(stream);stream=nullptr;
    preview.string=text;
    progress=text.length?@"Offline preview · Copy when ready":@"No result · Check the installed Apple Speech model";
    refresh();
}
static void use(int action){
    if(busy()||!selected)return;
    interrupt();
    auto ticket=serial.load();
    NSString *file=selected;
    progress=@"Opening…";refresh();
    dispatch_async(io,^{@autoreleasepool{
        if(ticket!=serial)return;
        Vault v;
        NSData *data=v.openRoot(false)?v.load(file,action!=3):nil;
        AVAudioPlayer *audio=nil;
        if(data&&action==1){
            audio=[[AVAudioPlayer alloc]initWithData:data error:nil];
            [audio prepareToPlay];
        }
        dispatch_async(dispatch_get_main_queue(),^{
            if(ticket!=serial||busy())return;
            if(!data)progress=@"Recording unavailable";
            else if(action==3){
                progress=nil;
                [NSWorkspace.sharedWorkspace activateFileViewerSelectingURLs:@[[NSURL fileURLWithPath:[root stringByAppendingPathComponent:file]]]];
            }else if(action==1){
                player=audio;progress=[player play]?@"Playing on this Mac":@"Couldn’t play recording";
                later(player.duration+.2,^{if(ticket==serial&&player&&!player.playing){interrupt();refresh();}});
            }else{
                auto w=(const Wave*)data.bytes;
                stream=speech_begin(ticket,-777,w->rate,false);
                auto ptr=stream;
                auto total=w->bytes/4;
                dispatch_async(io,^{
                    auto x=(const float*)((const char*)data.bytes+44);
                    for(unsigned i=0;i<total;i+=16384){
                        dispatch_sync(dispatch_get_main_queue(),^{
                            if(serial==ticket&&stream==ptr)speech_push(ptr,x+i,std::min(16384u,total-i));
                        });
                        if(serial.load()!=ticket)return;
                    }
                    dispatch_async(dispatch_get_main_queue(),^{if(ticket==serial&&stream==ptr)speech_end(ptr,false);});
                });
                progress=@"Transcribing on this Mac…";
            }
            refresh();
        });
    }});
}
static void copyTo(NSPasteboard *pb){
    if(!busy()&&preview.string.length){
        [pb clearContents];
        progress=[pb setString:preview.string forType:NSPasteboardTypeString]?@"Copied":@"Copy failed";
    }
}
static void refresh(){
    menuItem.title=warning?@"Audio Recovery · Check Storage…":enabled?@"Audio Recovery · On…":@"Audio Recovery · Off…";
    if(!window)return;
    NSView *v=window.contentView;
    if(selected&&![listing filteredArrayUsingPredicate:[NSPredicate predicateWithBlock:^BOOL(NSArray *a,NSDictionary *){return [a[0] isEqual:selected];}]].count){interrupt();selected=nil;}
    if(!selected)selected=[listing.firstObject firstObject];
    for(NSView *child in v.subviews.copy)if(child!=preview.enclosingScrollView)[child removeFromSuperview];
    auto label=[&](NSString *s,int x,int y,int size,bool strong=false){
        auto t=[NSTextField labelWithString:s];t.frame=NSMakeRect(x,y,660-x,26);
        t.font=[NSFont systemFontOfSize:size weight:strong?NSFontWeightSemibold:NSFontWeightRegular];
        t.textColor=strong?NSColor.labelColor:NSColor.secondaryLabelColor;[v addSubview:t];return t;
    };
    auto button=[&](NSString *s,int tag,int x,int y,int w,bool can=true){
        NSButton *b=[NSButton buttonWithTitle:s target:window action:@selector(handleRecovery:)];
        b.frame=NSMakeRect(x+2,y,w-4,32);b.tag=tag;b.enabled=can;[v addSubview:b];return b;
    };
    label(@"Audio Recovery",24,561,21,true);
    auto toggle=button(@"Keep last 10 inputs",5,470,559,181);
    [toggle setButtonType:NSButtonTypeSwitch];toggle.state=enabled;
    label(@"Local WAV files include silence and background sounds. Switching off deletes them.",24,527,13);
    int i=0;
    NSDateFormatter *format=[NSDateFormatter new];format.dateFormat=@"MMM d, yyyy   HH:mm:ss";
    for(NSArray *row in listing){
        NSString *file=row[0];double seconds=[row[1] doubleValue];
        auto stamp=[NSDate dateWithTimeIntervalSince1970:[[file substringFromIndex:20] longLongValue]/1000.];
        auto title=[NSString stringWithFormat:@"  %2d    %@    %5.1f s    %-11s  %@",i,[format stringFromDate:stamp],seconds,seconds?"Saved":"Unavailable",[file substringWithRange:NSMakeRange(40,19)]];
        auto b=button(title,10+i,24,501-26*i,628);
        b.frame=NSMakeRect(24,501-26*i,628,25);
        b.bezelStyle=NSBezelStyleFlexiblePush;b.font=[NSFont monospacedSystemFontOfSize:12 weight:NSFontWeightRegular];
        b.alignment=NSTextAlignmentLeft;
        [b setButtonType:NSButtonTypePushOnPushOff];b.state=[selected isEqual:file];
        if(b.state){b.title=[@"✓" stringByAppendingString:[title substringFromIndex:1]];b.contentTintColor=NSColor.controlAccentColor;}
        ++i;
    }
    if(!i)label(enabled?@"Your next finished dictation will appear here.":@"Recording history is off.",24,466,15,true);
    bool ok=selected&&!busy();
    button(player?@"Stop":@"Listen",1,18,217,88,ok);
    button(stream?@"Cancel":@"Recover Text",2,106,217,135,ok);
    button(@"Reveal WAV",3,241,217,120,ok);
    button(@"Delete",4,361,217,88,selected!=nil);
    button(@"Clear All",6,553,217,104,i||warning);
    auto t=label(warning?:progress?:@"Recover Text creates a private preview with Apple Speech.",24,183,13);
    if(warning)t.textColor=NSColor.systemOrangeColor;
    label(@"Only Copy places text on the clipboard.",24,12,13);
    button(@"Copy",7,563,10,94,ok&&preview.string.length);
}
static void show(){
    if(!window){
        window=[[RecoveryWindow alloc]initWithContentRect:NSMakeRect(0,0,676,604) styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable backing:NSBackingStoreBuffered defer:NO];
        window.title=@"Yap";window.releasedWhenClosed=NO;window.delegate=window;
        NSScrollView *sc=[NSTextView scrollableTextView];sc.frame=NSMakeRect(24,54,628,124);
        preview=sc.documentView;preview.editable=NO;preview.selectable=NO;preview.font=[NSFont systemFontOfSize:15];
        preview.textContainerInset=NSMakeSize(8,8);[window.contentView addSubview:sc];[window center];
    }
    refresh();
    if(!testing){[window makeKeyAndOrderFront:nil];[NSApp activate];}
}
static void change(bool on){
    enabled=on;[prefs setBool:on forKey:@"KeepRawInputs"];warning=nil;update(!on);refresh();
}
}
@implementation RecoveryWindow
-(void)windowWillClose:(NSNotification *)note{recovery::interrupt();recovery::selected=nil;}
-(void)handleRecovery:(NSButton *)b{
    using namespace recovery;
    if(busy()){refresh();return;}
    NSInteger n=b.tag;
    if(n>=10){
        interrupt();selected=listing[n-10][0];
    }else if(n==5)change(b.state==NSControlStateValueOn);
    else if(n==6){warning=nil;update(true);}
    else if(n==4)update(false,selected);
    else if(n==7){
        copyTo(NSPasteboard.generalPasteboard);
    }else if((n==1&&player)||(n==2&&stream))interrupt();
    else use(int(n));
    refresh();
}
@end
