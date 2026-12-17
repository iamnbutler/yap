#pragma once
static Press press{};
static Token optionSerial=0;
static double optionAt=0,missingSince=0;
static id chords;
static constexpr NSEventMask accompanying=NSEventMaskKeyDown|NSEventMaskLeftMouseDown|NSEventMaskRightMouseDown|NSEventMaskOtherMouseDown|NSEventMaskScrollWheel;
static bool optionDown(){
    return (NSEvent.modifierFlags&NSEventModifierFlagOption)!=0;
}
static bool modified(NSEventModifierFlags mods){
    return (mods&(NSEventModifierFlagCommand|NSEventModifierFlagControl|NSEventModifierFlagShift|NSEventModifierFlagFunction))||(!testing&&NSEvent.pressedMouseButtons);
}
static bool interrupted(){
    double elapsed=NSProcessInfo.processInfo.systemUptime-optionAt;
    for(auto type:{kCGEventKeyDown,kCGEventLeftMouseDown,kCGEventRightMouseDown,kCGEventOtherMouseDown,kCGEventScrollWheel})
        if(CGEventSourceSecondsSinceLastEventType(kCGEventSourceStateCombinedSessionState,type)<elapsed)return true;
    return false;
}
static void disarm(){
    ++optionSerial;gesture={};press={};missingSince=0;
    if(chords){[NSEvent removeMonitor:chords];chords=nil;}
}
static void dropPrimer(){
    if(!priming)return;
    priming=false;stopAudio();
}
static void optionAction(bool valid,bool released,unsigned age,double release=0){
    auto down=optionAt;
    auto act=optionStep(press,engine.session.gate,valid,released,age,demo);
    if(!valid||released)disarm();
    switch(act){
        case Effect::Tap:start(false,false,down);break;
        case Effect::Begin:
            start(true,false,down);
            if(live())press={Trigger::Pressed,engine.session.gate.token};
            else disarm();
            break;
        case Effect::Late:
            if(priming&&mic&&mic->head.load(std::memory_order_acquire)){
                start(true,true,down);
                if(live())finish(release);
            }else diagnostics::begin(CACurrentMediaTime(),true,down,-1,true,priming,false);
            break;
        case Effect::Send:finish(release);break;
        case Effect::Cancel:discardTake();break;
        case Effect::ClosePreview:hide();break;
        case Effect::Latch:
            [panel makeKeyWindow];[panel makeFirstResponder:writer];break;
        case Effect::None:break;
    }
    if(!valid||released||press.state==Trigger::Empty)dropPrimer();
}
static void interruptOption(){
    if(gesture.held||press.state!=Trigger::Empty||priming)optionAction(false,false,0);
}
static bool holding(){
    return press.state==Trigger::Pressed&&press.token==engine.session.gate.token;
}
static void checkRelease(){
    if(!holding()||testing)return;
    if(optionDown()){missingSince=0;return;}
    double now=CACurrentMediaTime();
    if(!missingSince)missingSince=now;
    if(now-missingSince>.12)interruptOption();
}
static void beginOption(double stamp){
    optionAt=stamp;
    auto serial=++optionSerial;
    auto g=engine.session.gate;
    press={demo?Trigger::Preview:live()?Trigger::End:Trigger::Start,g.token};
    if(requesting||stopping||finishing||opening||studyBlocked()||g.phase==Drain||g.phase==Polish){interruptOption();return;}
    if(!testing){
        chords=[NSEvent addGlobalMonitorForEventsMatchingMask:accompanying handler:^(NSEvent *){
            if(optionSerial==serial)interruptOption();
        }];
    }
    if(testing)return;
    if(press.state!=Trigger::Start){
        later(4.,^{if(optionSerial==serial)interruptOption();});
        return;
    }
    later(.065,^{
        if(optionSerial!=serial||!gesture.clean||press.state!=Trigger::Start||!optionDown())return;
        if(interrupted()||modified(NSEvent.modifierFlags)){interruptOption();return;}
        if(!demo&&!live()&&!requesting&&!opening&&!finishing&&!stopping&&!mic&&
           g.token==engine.session.gate.token&&g.token!=~0ULL&&
           [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio]==AVAuthorizationStatusAuthorized){
            recovery::interrupt();priming=true;
            openAudio(g.token+1);
        }
    });
    later(double(tapTime)*.001,^{
        if(optionSerial!=serial||!gesture.clean||press.state!=Trigger::Start)return;
        if(interrupted()||modified(NSEvent.modifierFlags)){interruptOption();return;}
        if(!optionDown()){
            later(.12,^{if(optionSerial==serial)interruptOption();});
            return;
        }
        optionAction(true,false,tapTime);
    });
}
static void optionFlags(unsigned key,NSEventModifierFlags mods,double timestamp){
    if(key!=kVK_Option&&key!=kVK_RightOption){interruptOption();return;}
    bool down=mods&NSEventModifierFlagOption;
    bool chord=modified(mods);
    if(down){
        if(gesture.held||chord){interruptOption();return;}
        releaseOption(gesture,key,true,false);
        if(gesture.clean)beginOption(timestamp);
        return;
    }
    if(!gesture.held)return;
    bool valid=releaseOption(gesture,key,false,chord)&&(testing||!interrupted())&&timestamp>=optionAt;
    auto ms=unsigned(std::clamp((timestamp-optionAt)*1000.+.0001,0.,10000000.));
    optionAction(valid,true,ms,timestamp);
}
static void optionEvent(NSEvent *event){
    if(updateExiting)return;
    if(!live()&&dictionaryWindow&&(dictionaryWindow.window.keyWindow||dictionaryWindow.window.attachedSheet)){
        if(gesture.held)interruptOption();
        return;
    }
    if(event.type!=NSEventTypeFlagsChanged){interruptOption();return;}
    optionFlags(event.keyCode,event.modifierFlags,event.timestamp);
}
static void installOptions(){
    if(!localMonitor)localMonitor=[NSEvent addLocalMonitorForEventsMatchingMask:accompanying|NSEventMaskFlagsChanged handler:^NSEvent *(NSEvent *event){
        optionEvent(event);return event;
    }];
    if(externalMonitor)[NSEvent removeMonitor:externalMonitor];
    externalMonitor=[NSEvent addGlobalMonitorForEventsMatchingMask:NSEventMaskFlagsChanged handler:^(NSEvent *event){optionEvent(event);}];
}
