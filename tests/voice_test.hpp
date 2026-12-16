#pragma once
static int voiceCheckTests(){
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
        [form chooseIndex:2];
        if(form->study.page!=0||!mockWords("synthetic unrelated phrase in a room"))return 175;
        finish();pump(.05);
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
        [form chooseIndex:4];start(true);
        if(s.voice(0)!=0||s.closeVoice()!=0)return 190;
        auto t=practice;finish();pump(.02);[window close];pump(.02);
        if(!safe()||studyActive()||s.hear(t,0,"never deliver","",true))return 191;
        [window orderBack:nil];
        form->study={};
        [form chooseIndex:20];if(!capture(@"voice-check"))return 192;
        start(true);if(!mockWords(string(voice::list[20].text)))return 193;
        finish();pump(.05);
        if(!safe()||form->study.total().delivered||!capture(@"voice-read"))return 194;
        for(unsigned j=0;j<50;j++){
            auto phrase=voice::list[j];
            form->study.rows[j]={voice::State::Read,voice::score(phrase,phrase.text,phrase.text,phrase.text)};
        }
        [form results:nil];
        if(form->study.total().reads!=50||!capture(@"voice-totals")||
           [form.metrics.cell cellSizeForBounds:NSMakeRect(0,0,NSWidth(form.metrics.bounds),2048)].height>NSHeight(form.metrics.bounds)+1)return 195;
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
