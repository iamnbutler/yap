#define main deckMain
#include "main.mm"
#undef main

static NSString *modeName,*expectedVersion;
static bool loaded,downloaded,extracted,found,queued;
static void result(int status,const char *msg){
    printf("Update probe %s: %s (%d)\n",modeName.UTF8String,msg,status);
    fflush(stdout);
    exit(status);
}
static bool is(NSString *mode){return [modeName isEqual:mode];}
static void guards(){
    auto u=updates.controller.updater;
    if(!updates.started||!updates.check.enabled||!u.allowsAutomaticUpdates||u.sendsSystemProfile||
       !u.automaticallyChecksForUpdates||!u.automaticallyDownloadsUpdates||
       ![u.feedURL.absoluteString isEqual:NSBundle.mainBundle.infoDictionary[@"SUFeedURL"]])result(11,"defaults");
    for(int n:{0,1,2,0,2}){
        auto item=[updates.automatic.submenu itemWithTag:n];
        [updates setMode:item];
        if(u.automaticallyChecksForUpdates!=(n!=0)||u.automaticallyDownloadsUpdates!=(n==2)||
            item.state!=NSControlStateValueOn)result(12,"mode");
    }
    for(int n=0;n<14;n++){
        switch(n){
            case 0:gesture.held=true;break;
            case 1:priming=true;break;
            case 2:opening=true;break;
            case 3:engine.session.gate.phase=Live;break;
            case 4:stopping=true;break;
            case 5:engine.session.gate.phase=Drain;break;
            case 6:engine.session.gate.phase=Polish;break;
            case 7:finishing=1;break;
            case 8:payload=@"synthetic";break;
            case 9:requesting=true;break;
            case 10:demo=true;break;
            case 11:press.state=Trigger::Start;break;
            case 12:press.state=Trigger::End;break;
            case 13:press.state=Trigger::Pressed;break;
        }
        [updates refresh];
        NSError *error=nil;
        if(updates.check.enabled||[updates updaterShouldRelaunchApplication:u]||
           [updates updater:u mayPerformUpdateCheck:SPUUpdateCheckUpdatesInBackground error:&error]||!error)
            result(20+n,"interrupted a protected state");
        gesture={};press={};priming=opening=stopping=requesting=demo=false;
        engine.session.gate.phase=Idle;payload=nil;finishing=0;
        [updates refresh];
        if(!updates.check.enabled||![updates updaterShouldRelaunchApplication:u])result(34,"idle");
    }
    [updates updaterWillRelaunchApplication:u];
    start();
    if(!updateExiting||live()||requesting||mic)result(35,"late gesture");
    result(0,"14 busy transitions and 5 mode changes passed");
}
@interface ProbeUpdates : YapUpdates
@end
@implementation ProbeUpdates
-(void)updater:(SPUUpdater *)u didFinishLoadingAppcast:(SUAppcast *)cast{
    loaded=cast.signingValidationStatus==SPUAppcastSigningValidationStatusSucceeded;
    if(!loaded||cast.items.count!=1)result(40,"feed signature or items");
}
-(void)updater:(SPUUpdater *)u didFindValidUpdate:(SUAppcastItem *)item{
    found=[item.versionString isEqual:expectedVersion]&&loaded;
    if(!found||is(@"current"))result(41,"unexpected update");
    if(is(@"discover"))result(0,"signed update discovered");
}
-(void)updaterDidNotFindUpdate:(SPUUpdater *)u error:(NSError *)err{
    if(is(@"current")&&loaded&&err.code==SUNoUpdateError)result(0,"no self-update");
    result(42,"no eligible update");
}
-(void)updater:(SPUUpdater *)u willDownloadUpdate:(SUAppcastItem *)item withRequest:(NSMutableURLRequest *)request{
    if(!is(@"install")||![request.URL.host isEqual:@"127.0.0.1"])result(43,"unexpected download");
}
-(void)updater:(SPUUpdater *)u didDownloadUpdate:(SUAppcastItem *)item{downloaded=true;}
-(void)updater:(SPUUpdater *)u didExtractUpdate:(SUAppcastItem *)item{extracted=true;}
-(BOOL)updater:(SPUUpdater *)u willInstallUpdateOnQuit:(SUAppcastItem *)item immediateInstallationBlock:(void (^)(void))action{
    if(!is(@"install")||!loaded||!found||!downloaded||!extracted||queued)result(44,"install order");
    queued=true;
    puts("Downloaded and extracted the verified update. Quitting to install.");
    fflush(stdout);
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW,500*NSEC_PER_MSEC),dispatch_get_main_queue(),^{[NSApp terminate:nil];});
    return YES;
}
-(void)updater:(SPUUpdater *)u didAbortWithError:(NSError *)error{
    for (int n=0;error&&n<8;n++,error=error.userInfo[NSUnderlyingErrorKey])
        fprintf(stderr,"Sparkle %s %ld\n",error.domain.UTF8String,(long)error.code);
    result(45,"updater error");
}
-(BOOL)updaterShouldRelaunchApplication:(SPUUpdater *)u{return is(@"guards")&&[super updaterShouldRelaunchApplication:u];}
@end

int main(int argc,const char **argv){
    @autoreleasepool{
        if(argc!=3)return 64;
        modeName=@(argv[1]);expectedVersion=@(argv[2]);testing=true;
        for(NSRunningApplication *other in [NSRunningApplication runningApplicationsWithBundleIdentifier:NSBundle.mainBundle.bundleIdentifier])
            if(other.processIdentifier!=getpid())result(50,"a copy is already running");
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
        auto menu=[NSMenu new];menu.autoenablesItems=NO;
        updates=[ProbeUpdates new];
        [updates attach:menu];
        if(!updates.started){
            fprintf(stderr,"Sparkle: %s\n",updates.check.toolTip.UTF8String);
            result(46,"initialization");
        }
        if(is(@"guards"))guards();
        auto u=updates.controller.updater;
        if(![u.feedURL.host isEqual:@"127.0.0.1"]||u.sendsSystemProfile)result(47,"unexpected host or profile");
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,100*NSEC_PER_MSEC),dispatch_get_main_queue(),^{
            if(is(@"install"))[u checkForUpdatesInBackground];
            else [u checkForUpdateInformation];
        });
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,75*NSEC_PER_SEC),dispatch_get_main_queue(),^{result(48,"timeout");});
        [NSApp run];
        return queued?0:49;
    }
}
