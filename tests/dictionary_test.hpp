#pragma once
static int dictionaryCheck(){
    auto fm=NSFileManager.defaultManager;
    auto scratch=[[NSURL fileURLWithPath:NSTemporaryDirectory() isDirectory:YES]URLByAppendingPathComponent:NSUUID.UUID.UUIDString isDirectory:YES];
    if(![fm createDirectoryAtURL:scratch withIntermediateDirectories:NO attributes:@{NSFilePosixPermissions:@0700} error:nil])return 155;
    auto run=[&]()->int{
        auto file=[scratch URLByAppendingPathComponent:@"Words/Dictionary.txt"];
        if(!terms::load(file))return 156;
        auto form=[[DictionaryWindow alloc]initAt:file];
        if(!form.loaded||form.editor.string.length)return 157;
        form.editor.string=@"PineDesk\nnorth star studio => Northstar\nOrbitKit";
        [form validateText];
        if(!form.save.enabled||![form commit])return 158;
        struct stat info{};
        if(stat(file.fileSystemRepresentation,&info)||!S_ISREG(info.st_mode)||(info.st_mode&0777)!=0600)return 159;
        if(stat(file.URLByDeletingLastPathComponent.fileSystemRepresentation,&info)||(info.st_mode&0777)!=0700)return 160;
        auto previous=form.loaded;
        form.editor.string=@"never => Now";
        if([form commit]||form.save.enabled||![terms::read(file)isEqual:previous])return 161;
        [form reloadData];
        if(![form.editor.string isEqual:previous]||!form.save.enabled)return 162;
        auto md=[scratch URLByAppendingPathComponent:@"Tech.md"];
        auto txt=[scratch URLByAppendingPathComponent:@"Text.txt"];
        auto skipped=[scratch URLByAppendingPathComponent:@"Skipped.md"];
        if(!terms::store(md,@"WKWebView SDK README SDK",@"")||!terms::store(txt,@"WKWebView JSONL",@"")||!terms::store(skipped,@"[[Personal]] SDK JSONL",@""))return 163;
        auto alias=[scratch URLByAppendingPathComponent:@"copy.md"];
        if(![fm createSymbolicLinkAtURL:alias withDestinationURL:md error:nil]||terms::read(alias))return 164;
        auto list=terms::suggest(scratch);
        if(list.count!=1||![list.firstObject isEqual:@"WKWebView"])return 165;
        [form appendTerms:list];
        [form appendTerms:@[@"PineDesk",@"OpenAudio",@"StudioKit",@"WKWebView"]];
        if(![form commit]||!terms::load(file))return 166;
        auto &book=*engine.session.dictionary;
        if(book.personal!=6||book.format("use pine desk for north star studio with orbit kit")!="use PineDesk for Northstar with OrbitKit")return 167;
        if(terms::store(file,@"Stale",previous))return 168;
        [form reloadData];form.window.appearance=[NSAppearance appearanceNamed:NSAppearanceNameAqua];
        form.editor.selectedRange=NSMakeRange(0,0);
        auto view=form.window.contentView;
        [view layoutSubtreeIfNeeded];[view displayIfNeeded];
        auto image=[view bitmapImageRepForCachingDisplayInRect:view.bounds];
        [view cacheDisplayInRect:view.bounds toBitmapImageRep:image];
        if(![[image representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:@"build/shots/dictionary.png" atomically:YES])return 169;
        return 0;
    };
    auto result=run();engine.session.dictionary.reset();
    if(![fm removeItemAtURL:scratch error:nil])return 170;
    if(!result)puts("Personal dictionary, repeated term scan, atomic save, invalid list, stale file and private reload passed");
    return result;
}
