namespace recovery {
static int verifyHost(NSString *uuid,NSString *source,bool read){
    testing=true;
    if(![[[NSUUID alloc]initWithUUIDString:uuid].UUIDString isEqual:uuid])return 80;
    char tmp[PATH_MAX];if(!realpath(NSTemporaryDirectory().fileSystemRepresentation,tmp))return 79;
    auto path=[@(tmp) stringByAppendingPathComponent:[@"YapFixture-" stringByAppendingString:uuid]];
    auto suite=[@"dev.yap.test." stringByAppendingString:uuid];
    auto p=[[NSUserDefaults alloc]initWithSuiteName:suite];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];[NSApp finishLaunching];
    panelSetup();panel.alphaValue=underlay.alphaValue=0;
    auto f=[[AVAudioFile alloc]initForReading:[NSURL fileURLWithPath:source] error:nil];
    if(!f||f.length<=2||f.length>250000)return 81;
    auto pcm=[[AVAudioPCMBuffer alloc]initWithPCMFormat:f.processingFormat frameCapacity:(AVAudioFrameCount)f.length];
    if(![f readIntoBuffer:pcm error:nil])return 82;
    auto x=pcm.floatChannelData[0];unsigned n=pcm.frameLength,hz=f.processingFormat.sampleRate;
    auto wait=[](){dispatch_sync(io,^{});pump(.08);};
    auto shot=[](NSString *file){
        auto view=window.contentView;
        [view layoutSubtreeIfNeeded];[view displayIfNeeded];
        auto image=[view bitmapImageRepForCachingDisplayInRect:view.bounds];
        [view cacheDisplayInRect:view.bounds toBitmapImageRep:image];
        auto out=bitmap(view.bounds.size.width,view.bounds.size.height,2,^{
            auto context=NSGraphicsContext.currentContext.CGContext;
            CGContextTranslateCTM(context,0,view.bounds.size.height);CGContextScaleCTM(context,1,-1);
            [[NSColor.windowBackgroundColor colorWithAlphaComponent:1] setFill];NSRectFill(view.bounds);
            [image drawInRect:view.bounds];
        });
        return [[out representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[@"build/shots/" stringByAppendingString:file] atomically:YES];
    };
    setup(p,path);wait();
    constexpr long long base=5100000000000000000LL;
    if(!read){
        arm(1,true);if(current||enabled||listing.count)return 83;
        show();if(!shot(@"recovery-off.png"))return 84;
        change(true);wait();
        fixtureAuth=AVAuthorizationStatusDenied;start();hide();fixtureAuth=AVAuthorizationStatusAuthorized;
        if(current||live())return 85;
        start(true,true);
        if(!live()||current)return 110;
        discardTake();
        arm(1,false);if(current)return 86;
        arm(1,true);append({x,n},hz);discardTake();wait();
        if(current||listing.count)return 87;
        priming=true;mic=std::make_shared<Ingress<>>();mic->hz=hz;
        mic->push(x,n);dropPrimer();wait();
        if(listing.count||current||mic)return 108;
        for(int i=1;i<=12;i++){
            if(!engine.start(hz))return 88;
            diagnostics::current={};diagnostics::current.id=base+i;
            arm(diagnostics::current.id,true);
            mic=std::make_shared<Ingress<>>();mic->hz=hz;
            x[0]=i/64.f;x[n-1]=-x[0];
            if(!mic->push(x,1)||!drainInput()||!mic->push(x+1,n-1)||!stopAudio(true))return 89;
            if(i==10){engine.fault=2;changed();hide();}
            if(i==11){diagnostics::current.delivery=13;refusal(22);if(diagnostics::current.partialStage!=22)return 90;settle(Hold,@"Partial insertion");}
            engine.abort();
        }
        wait();
        if(warning||listing.count!=10){printf("seed count %lu\n",listing.count);return 91;}
        [p synchronize];
        return 0;
    }
    if(!enabled||listing.count!=10)return 92;
    auto check=[NSURL fileURLWithPath:path isDirectory:YES];
    NSNumber *excluded=nil;
    if(![check getResourceValue:&excluded forKey:NSURLIsExcludedFromBackupKey error:nil]||!excluded.boolValue)return 107;
    {
        Vault v;if(!v.openRoot(false)||v.rows.count!=10)return 93;
        for(int i=12;i>=3;i--){
            NSString *file=listing[12-i][0];
            if([[file substringFromIndex:40] longLongValue]!=base+i)return 94;
            auto d=v.load(file,true);x[0]=i/64.f;x[n-1]=-x[0];
            if(d.length!=44+4*n||((const Wave*)d.bytes)->rate!=hz||memcmp((const char*)d.bytes+44,x,4*n))return 95;
        }
    }
    NSString *slot=nil,*key=nil;
    if(lookup(@"1",&slot)||lookup(@(base+11).stringValue,&key)||![key isEqual:slot]||![slot isEqual:listing[1][0]]||lookup(@"10")!=1||lookup(@"../")!=1)return 109;
    selected=listing[1][0];show();
    auto count=NSPasteboard.generalPasteboard.changeCount;
    auto token=engine.session.gate.token;
    NSString *prior=[writer.string copy]?:@"";
    use(2);
    for(int i=0;i<600&&!preview.string.length;i++)pump(.05);
    if(![preview.string.lowercaseString containsString:@"file"]||follow::link.socket||engine.relay||token!=engine.session.gate.token||
       ![(writer.string?:@"") isEqual:prior]||count!=NSPasteboard.generalPasteboard.changeCount)return 96;
    if(!shot(@"recovery.png"))return 97;
    auto pb=[NSPasteboard pasteboardWithUniqueName];
    copyTo(pb);
    if(![[pb stringForType:NSPasteboardTypeString] isEqual:preview.string]||[NSPasteboard generalPasteboard].changeCount!=count)return 102;
    [pb releaseGlobally];
    NSString *removed=selected;update(false,removed);wait();
    if(listing.count!=9||preview.string.length)return 98;
    arm(2,true);
    float samples[480]={};
    double begin=CACurrentMediaTime();
    for(int i=0;i<10000;i++)append(samples,48000);
    printf("10 ms append mean %.3f us\n",(CACurrentMediaTime()-begin)*100.);
    stop(false);
    for(int pass=0;pass<2;pass++){
        dispatch_suspend(io);
        arm(3,true);append({x,n},hz);stop(true);
        if(pass)change(false);else update(true);
        dispatch_resume(io);wait();
        Vault v;
        if(!v.openRoot(false)||v.rows.count||listing.count||warning)return 99;
    }
    if(enabled)return 100;
    [p synchronize];setup(p,path);wait();
    if(enabled||listing.count)return 111;
    auto pendingPath=[path stringByAppendingPathComponent:@".pending"];
    if(![[NSData dataWithBytes:x length:4] writeToFile:pendingPath atomically:NO])return 103;
    update(true);wait();if(!access(pendingPath.fileSystemRepresentation,F_OK))return 104;
    if(rmdir(path.fileSystemRepresentation)||symlink(".",path.fileSystemRepresentation))return 105;
    change(true);wait();
    if(!warning||unlink(path.fileSystemRepresentation))return 106;
    change(false);wait();
    [p removePersistentDomainForName:suite];
    if(rmdir(path.fileSystemRepresentation))return 101;
    puts("12 inputs, exact last ten after process restart, partial marker, PCM, offline recovery, untouched editor/clipboard, clear and disable passed");
    return 0;
}
}
