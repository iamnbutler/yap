#pragma once
#import <Sparkle/Sparkle.h>

static bool updateBusy(){
    const auto phase=engine.session.gate.phase;
    return recovery::busy()||gesture.held||press.state!=Trigger::Empty||demo||payload||
        phase==Live||phase==Drain||phase==Polish||panel.visible||studyActive()||
        dictionaryWindow.window.visible||recovery::window.visible;
}
static BOOL allowUpdate(NSError **error){
    if(!updateBusy())return YES;
    if(error)*error=[NSError errorWithDomain:NSBundle.mainBundle.bundleIdentifier code:1 userInfo:@{
        NSLocalizedDescriptionKey:@"Finish your take and close any open Yap windows before updating."}];
    return NO;
}
@interface YapUpdates : NSObject<SPUUpdaterDelegate,SPUStandardUserDriverDelegate>
@property(strong) SPUStandardUpdaterController *controller;
@property(strong) NSMenuItem *check,*automatic;
@property BOOL started,reminder;
-(void)attach:(NSMenu *)menu;
-(void)refresh;
@end
static YapUpdates *updates;
@implementation YapUpdates
-(void)attach:(NSMenu *)menu{
    _controller=[[SPUStandardUpdaterController alloc] initWithStartingUpdater:NO updaterDelegate:self userDriverDelegate:self];
    _check=[menu addItemWithTitle:@"Check for Updates…" action:@selector(checkNow:) keyEquivalent:@""];
    _check.target=self;
    _automatic=[menu addItemWithTitle:@"Automatic Updates" action:nil keyEquivalent:@""];
    auto options=[NSMenu new];options.autoenablesItems=NO;
    for(NSString *name in @[@"Off",@"Notify Me",@"Install on Quit"]){
        auto item=[options addItemWithTitle:name action:@selector(setMode:) keyEquivalent:@""];
        item.target=self;item.tag=options.numberOfItems-1;
    }
    _automatic.submenu=options;
    NSError *error=nil;
    _started=[_controller.updater startUpdater:&error];
    if(!_started)_check.toolTip=error.localizedDescription;
    [self refresh];
}
-(void)refresh{
    auto updater=_controller.updater;
    _check.title=!_started?@"Updates Unavailable":_reminder?@"Update Available…":@"Check for Updates…";
    _check.enabled=_started&&!updateBusy()&&updater.canCheckForUpdates;
    if(_started)_check.toolTip=updateBusy()?@"Finish your take and close open Yap windows to update.":nil;
    _automatic.enabled=_started;
    NSInteger mode=!updater.automaticallyChecksForUpdates?0:updater.automaticallyDownloadsUpdates?2:1;
    for(NSMenuItem *item in _automatic.submenu.itemArray){
        item.state=item.tag==mode?NSControlStateValueOn:NSControlStateValueOff;
        item.enabled=_started&&(item.tag!=2||updater.allowsAutomaticUpdates);
    }
}
-(void)checkNow:(id)sender{
    if(_started&&!updateBusy()&&_controller.updater.canCheckForUpdates)[_controller checkForUpdates:sender];
}
-(void)setMode:(NSMenuItem *)sender{
    if(!_started||sender.menu!=_automatic.submenu)return;
    auto updater=_controller.updater;
    updater.automaticallyChecksForUpdates=sender.tag!=0;
    updater.automaticallyDownloadsUpdates=sender.tag==2;
    [self refresh];
}
-(BOOL)updater:(SPUUpdater *)u mayPerformUpdateCheck:(SPUUpdateCheck)type error:(NSError **)error{
    return allowUpdate(error);
}
-(BOOL)updater:(SPUUpdater *)u shouldProceedWithUpdate:(SUAppcastItem *)item updateCheck:(SPUUpdateCheck)type error:(NSError **)error{
    return allowUpdate(error);
}
-(BOOL)updaterShouldRelaunchApplication:(SPUUpdater *)u{return !updateBusy();}
-(void)updaterWillRelaunchApplication:(SPUUpdater *)u{updateExiting=true;}
-(void)updater:(SPUUpdater *)u didAbortWithError:(NSError *)error{updateExiting=false;}
-(BOOL)supportsGentleScheduledUpdateReminders{return YES;}
-(BOOL)standardUserDriverShouldHandleShowingScheduledUpdate:(SUAppcastItem *)item andInImmediateFocus:(BOOL)focus{
    return !updateBusy();
}
-(void)standardUserDriverWillHandleShowingUpdate:(BOOL)handle forUpdate:(SUAppcastItem *)item state:(SPUUserUpdateState *)state{
    if(!state.userInitiated){_reminder=YES;[self refresh];}
}
-(void)standardUserDriverDidReceiveUserAttentionForUpdate:(SUAppcastItem *)item{_reminder=NO;}
-(void)standardUserDriverWillFinishUpdateSession{_reminder=NO;}
@end
