#pragma once
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <set>
namespace terms {
static NSURL *location(){
    auto base=[NSFileManager.defaultManager URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask].firstObject;
    return [[base URLByAppendingPathComponent:@"com.iamnbutler.yap" isDirectory:YES] URLByAppendingPathComponent:@"Dictionary.txt"];
}
static NSString *read(NSURL *file,bool missing=false,size_t limit=65536){
    if(!file.fileURL)return nil;
    int fd=open(file.fileSystemRepresentation,O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return errno==ENOENT&&missing?@"":nil;
    struct stat info{};
    bool valid=!fstat(fd,&info)&&S_ISREG(info.st_mode)&&info.st_size>=0&&uint64_t(info.st_size)<=limit;
    std::string data(valid?size_t(info.st_size):0,'\0');
    size_t seen=0;
    while(valid&&seen<data.size()){
        auto n=::read(fd,data.data()+seen,data.size()-seen);
        if(n<=0)valid=false;else seen+=n;
    }
    close(fd);
    if(!valid||data.find('\0')!=data.npos)return nil;
    NSString *text=[[NSString alloc]initWithBytes:data.data() length:data.size() encoding:NSUTF8StringEncoding];
    if(text.length&&[text characterAtIndex:0]==0xfeff)text=[text substringFromIndex:1];
    return [text stringByReplacingOccurrencesOfString:@"\r\n" withString:@"\n"];
}
static bool store(NSURL *file,NSString *text,NSString *prior){
    auto dir=file.URLByDeletingLastPathComponent;
    if(!file.fileURL||!text||!prior||![read(file,true)isEqual:prior])return false;
    auto path=dir.fileSystemRepresentation;
    if(mkdir(path,0700)&&errno!=EEXIST)return false;
    int root=open(path,O_DIRECTORY|O_RDONLY|O_NOFOLLOW|O_CLOEXEC);
    if(root<0)return false;
    NSString *name=[@".dict-" stringByAppendingString:NSUUID.UUID.UUIDString];
    int fd=openat(root,name.UTF8String,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
    if(fd<0){close(root);return false;}
    auto bytes=utf(text);
    size_t pos=0;
    while(pos<bytes.size()){
        auto n=::write(fd,bytes.data()+pos,bytes.size()-pos);
        if(n<=0)break;
        pos+=n;
    }
    bool ok=pos==bytes.size()&&!fsync(fd);
    if(close(fd))ok=false;
    if(ok)ok=[read(file,true)isEqual:prior]&&!renameat(root,name.UTF8String,root,file.lastPathComponent.UTF8String);
    if(!ok)unlinkat(root,name.UTF8String,0);
    close(root);
    return ok;
}
static bool load(NSURL *file){
    auto text=read(file,true);
    auto d=std::make_shared<Dictionary>();
    if(!text||d->parse(utf(text)))return false;
    engine.session.dictionary=std::move(d);
    return true;
}
static NSArray<NSString*>*suggest(NSURL *folder){
    auto manager=NSFileManager.defaultManager;
    NSArray *keys=@[NSURLIsSymbolicLinkKey,NSURLIsRegularFileKey,NSURLIsDirectoryKey,NSURLFileSizeKey,NSURLIsUbiquitousItemKey];
    auto files=[manager enumeratorAtURL:folder includingPropertiesForKeys:keys options:NSDirectoryEnumerationSkipsHiddenFiles|NSDirectoryEnumerationSkipsPackageDescendants errorHandler:^BOOL(NSURL*,NSError*){return YES;}];
    if(!files)return nil;
    NSString *terms=@"CLI Copilot Cloudflare SVG SDK WKWebView APIs URLs README JSONL SSE UUID iPhone NSView NSWindow Homebrew MacBook ChatGPT Anthropic AppleScript CloudKit AVKit SwiftData AVAudioEngine GraphQL XCTest QuickTime WebRTC UTF XML Markdown WebAssembly Bluetooth TestFlight SwiftPM TestKit AppleScript CoreMIDI CoreMedia CoreVideo PNG AVFoundation AppIntents TSX GitHub OpenGL JSON MetalKit OpenType Keychain SwiftSyntax Unicode NSImage NSPanel NSTextView NSString NSApplication NSRange AppKit HTTP UIKit iPad iCloud TestFlight SwiftLint CMake SwiftFormat ARKit WiFi JPEG ReactOS PyTorch PyPI WebGL Unix USB USB-C CSS PDF CSSOM SVG PostgreSQL Linux Redis Android SQLite TextKit WebKit HTML Docker Kubernetes YouTube iMessage WebGPU Vulkan Python Xcode WebSocket MetalFX NSMenu MetalKit NSFont AppStore iOS macOS iPadOS visionOS GitLab Figma ScreenCaptureKit SwiftUI NSButton JavaScript TypeScript Bitbucket LLVM Objective-C NVIDIA TensorFlow FFmpeg SQL CSS CLI WAV CoreML";
    auto candidates=[NSSet setWithArray:[terms componentsSeparatedByString:@" "]];
    auto matcher=[NSRegularExpression regularExpressionWithPattern:@"(?<![\\p{L}\\p{N}_])[A-Za-z][A-Za-z0-9-]{1,31}(?![\\p{L}\\p{N}_])" options:0 error:nil];
    auto seen=[NSCountedSet set];
    auto ignore=[NSSet setWithArray:@[@"personal",@"private",@"secrets",@"accounts",@"node_modules",@"vendor",@"target",@"build",@"cache",@"libraries",@"archive"]];
    unsigned scanned=0;
    size_t budget=32u*1024*1024;
    for(NSURL *file in files)@autoreleasepool{
        if(++scanned>12000)break;
        auto values=[file resourceValuesForKeys:keys error:nil];
        if([values[NSURLIsSymbolicLinkKey] boolValue]||[values[NSURLIsUbiquitousItemKey] boolValue]||[ignore containsObject:file.lastPathComponent.lowercaseString]){
            if([values[NSURLIsDirectoryKey] boolValue])[files skipDescendants];
            continue;
        }
        auto ext=file.pathExtension.lowercaseString;
        if(![values[NSURLIsRegularFileKey] boolValue]||(![ext isEqual:@"md"]&&![ext isEqual:@"txt"]))continue;
        auto size=[values[NSURLFileSizeKey] unsignedLongLongValue];
        if(size>262144||size>budget)continue;
        budget-=size;
        auto text=read(file,false,262144);
        if(!text)continue;
        if([text rangeOfString:@"[[personal" options:NSCaseInsensitiveSearch].location!=NSNotFound)continue;
        auto hit=[NSMutableSet set];
        [matcher enumerateMatchesInString:text options:0 range:NSMakeRange(0,text.length) usingBlock:^(NSTextCheckingResult *m,NSMatchingFlags,BOOL*){
            auto word=[text substringWithRange:m.range];
            if([candidates containsObject:word])[hit addObject:word];
        }];
        for(NSString *w in hit)[seen addObject:w];
    }
    auto out=[NSMutableArray<NSString*> array];
    for(NSString *word in seen){
        if([seen countForObject:word]<2)continue;
        auto key=joinKey(lex(utf(word)));
        if(standardDictionary().rules.contains(key))continue;
        Dictionary d;
        if(!d.parse(utf(word)))[out addObject:word];
    }
    return [out sortedArrayUsingSelector:@selector(localizedCaseInsensitiveCompare:)];
}
}
@interface VocabularyEditor : NSTextView
@end
@implementation VocabularyEditor
-(BOOL)performKeyEquivalent:(NSEvent*)event{
    auto flags=event.modifierFlags&NSEventModifierFlagDeviceIndependentFlagsMask;
    if(flags==NSEventModifierFlagCommand){
        auto key=event.charactersIgnoringModifiers;
        if([key isEqual:@"a"]){[self selectAll:nil];return YES;}
        if([key isEqual:@"c"]){[self copy:nil];return YES;}
        if([key isEqual:@"x"]){[self cut:nil];return YES;}
        if([key isEqual:@"v"]){[self pasteAsPlainText:nil];return YES;}
        if([key isEqual:@"z"]){[self.undoManager undo];return YES;}
    }
    if(flags==(NSEventModifierFlagShift|NSEventModifierFlagCommand)&&[event.charactersIgnoringModifiers.lowercaseString isEqual:@"z"]){
        [self.undoManager redo];return YES;
    }
    return [super performKeyEquivalent:event];
}
@end
@interface DictionaryWindow : NSWindowController<NSWindowDelegate,NSTextViewDelegate>
@property(strong) VocabularyEditor *editor;
@property(strong) NSURL *file;
@property(copy) NSString *loaded;
@property(strong) NSTextField *message;
@property(strong) NSButton *save;
@property(strong) NSButton *folder;
@property(strong) NSButton *loadList;
@property unsigned version;
-(instancetype)initAt:(NSURL*)file;
-(BOOL)commit;
@end
static DictionaryWindow *dictionaryWindow;
@implementation DictionaryWindow
-(instancetype)initAt:(NSURL*)file{
    auto w=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,512,490)
          styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable|NSWindowStyleMaskMiniaturizable
          backing:NSBackingStoreBuffered defer:NO];
    if(!(self=[super initWithWindow:w]))return nil;
    self.file=file;w.title=@"Yap Dictionary";w.delegate=self;w.releasedWhenClosed=NO;
    w.contentMinSize=NSMakeSize(490,420);
    auto v=w.contentView;
    auto label=[v](NSString *text,NSRect frame,NSFont *font,NSColor *color){
        auto l=[NSTextField wrappingLabelWithString:text];
        l.font=font;l.textColor=color;l.frame=frame;
        l.autoresizingMask=NSViewWidthSizable|NSViewMinYMargin;
        [v addSubview:l];return l;
    };
    label(@"Personal dictionary",NSMakeRect(22,434,466,34),[NSFont systemFontOfSize:24 weight:NSFontWeightSemibold],NSColor.labelColor);
    label(@"Add one spelling per line. If Yap mishears a name, enter a pair.\nFor example, pine desk => PineDesk.",NSMakeRect(23,386,466,42),[NSFont systemFontOfSize:13],NSColor.secondaryLabelColor);
    auto scroll=[[NSScrollView alloc]initWithFrame:NSMakeRect(24,111,464,270)];
    scroll.borderType=NSBezelBorder;scroll.hasVerticalScroller=YES;scroll.autoresizingMask=NSViewWidthSizable|NSViewHeightSizable;
    auto width=scroll.contentSize.width;
    self.editor=[[VocabularyEditor alloc]initWithFrame:NSMakeRect(0,0,width,scroll.contentSize.height)];
    auto e=self.editor;e.delegate=self;e.richText=NO;e.importsGraphics=NO;e.allowsUndo=YES;e.automaticQuoteSubstitutionEnabled=NO;
    e.automaticDashSubstitutionEnabled=NO;e.automaticTextReplacementEnabled=NO;e.automaticSpellingCorrectionEnabled=NO;
    e.continuousSpellCheckingEnabled=NO;e.automaticLinkDetectionEnabled=NO;e.automaticTextCompletionEnabled=NO;
    e.minSize=NSMakeSize(0,scroll.contentSize.height);e.maxSize=NSMakeSize(CGFLOAT_MAX,CGFLOAT_MAX);
    e.horizontallyResizable=NO;e.verticallyResizable=YES;e.autoresizingMask=NSViewWidthSizable;
    e.textContainer.containerSize=NSMakeSize(width,CGFLOAT_MAX);e.textContainer.widthTracksTextView=YES;
    e.font=[NSFont monospacedSystemFontOfSize:14 weight:NSFontWeightRegular];e.textContainerInset=NSMakeSize(9,10);
    e.accessibilityLabel=@"Custom spellings and spoken forms";
    scroll.documentView=e;[v addSubview:scroll];
    self.message=label(@"",NSMakeRect(23,61,465,40),[NSFont systemFontOfSize:12],NSColor.secondaryLabelColor);
    self.message.autoresizingMask=NSViewWidthSizable|NSViewMaxYMargin;
    auto button=[&](NSString *title,SEL action,CGFloat x,CGFloat width){
        auto b=[NSButton buttonWithTitle:title target:self action:action];
        b.frame=NSMakeRect(x,15,width,34);b.autoresizingMask=NSViewMaxXMargin|NSViewMaxYMargin;
        [v addSubview:b];return b;
    };
    self.loadList=button(@"Import File…",@selector(choose:),20,105);
    self.folder=button(@"Scan Folder…",@selector(choose:),134,117);
    self.folder.toolTip=@"Suggest common technical names found in two or more local Markdown or text files. Review them here before saving.";
    self.loadList.toolTip=@"Append spellings from a UTF-8 text file. Review them here before saving.";
    auto cancel=button(@"Cancel",@selector(cancel:),309,83);
    cancel.autoresizingMask=NSViewMinXMargin|NSViewMaxYMargin;
    cancel.keyEquivalent=@"\e";
    self.save=button(@"Save",@selector(saveList:),402,89);
    self.save.keyEquivalent=@"s";self.save.keyEquivalentModifierMask=NSEventModifierFlagCommand;
    self.save.bezelColor=NSColor.controlAccentColor;self.save.autoresizingMask=NSViewMinXMargin|NSViewMaxYMargin;
    [self reloadData];[w center];
    return self;
}
-(void)reloadData{
    ++self.version;self.loaded=terms::read(self.file,true);
    self.editor.string=self.loaded?:@"";
    self.editor.selectedRange=NSMakeRange(0,0);
    [self.editor.undoManager removeAllActions];
    [self validateText];
}
-(void)validateText{
    Dictionary d;
    auto text=utf(self.editor.string);
    auto line=d.parse(text);
    self.message.textColor=line||!self.loaded?NSColor.systemRedColor:NSColor.secondaryLabelColor;
    self.save.enabled=self.loaded&&!line;
    if(!self.loaded)self.message.stringValue=@"The dictionary could not be read. Check the file and reopen this window.";
    else if(line)self.message.stringValue=[NSString stringWithFormat:@"Check line %u. Use a spelling or spoken words => spelling.\nKeep numbers and negatives unchanged. Limit 512 entries.",line];
    else self.message.stringValue=[NSString stringWithFormat:@"%zu personal %@  ·  %zu built-in spellings\nYour spellings stay on this Mac, even with live cloud corrections.",d.personal,d.personal==1?@"entry":@"entries",standardDictionary().rules.size()];
}
-(void)textDidChange:(NSNotification*)note{[self validateText];}
-(void)choose:(id)sender{
    auto panel=[NSOpenPanel openPanel];
    bool folder=sender==self.folder;
    panel.canChooseDirectories=folder;panel.canChooseFiles=!folder;panel.allowsMultipleSelection=NO;
    panel.prompt=folder?@"Scan":@"Import";
    panel.message=folder?@"Find familiar technical names in at least two local Markdown or text files. Review suggestions before saving.":@"Choose a UTF-8 text file with one spelling per line.";
    [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse response){
        if(response!=NSModalResponseOK||!panel.URL)return;
        auto url=panel.URL;
        self.folder.enabled=self.loadList.enabled=NO;
        self.message.stringValue=folder?@"Scanning local files…":@"Reading spellings…";
        unsigned idNow=self.version;
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
            @autoreleasepool{
                auto list=folder?terms::suggest(url):[terms::read(url) componentsSeparatedByCharactersInSet:NSCharacterSet.newlineCharacterSet];
                dispatch_async(dispatch_get_main_queue(),^{
                    self.folder.enabled=self.loadList.enabled=YES;
                    if(self.version!=idNow)return;
                    [self appendTerms:list];
                });
            }
        });
    }];
}
-(void)appendTerms:(NSArray<NSString*>*)list{
    if(!list){self.message.stringValue=@"Couldn’t read that source. Choose a local UTF-8 file or folder.";return;}
    auto seen=[NSMutableSet setWithArray:[self.editor.string componentsSeparatedByCharactersInSet:NSCharacterSet.newlineCharacterSet]];
    auto added=[NSMutableArray<NSString*> array];
    for(NSString* word in list){
        auto entry=[word stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceAndNewlineCharacterSet];
        if(entry.length&&![seen containsObject:entry]){
            [added addObject:entry];[seen addObject:entry];
        }
    }
    if(!added.count){self.message.stringValue=@"No new spellings found. You can also add a word by typing it above.";return;}
    auto now=self.editor.string;
    auto sep=now.length&&![now hasSuffix:@"\n"]?@"\n":@"";
    auto insert=[sep stringByAppendingString:[added componentsJoinedByString:@"\n"]];
    auto range=NSMakeRange(now.length,0);
    [self.editor insertText:insert replacementRange:range];
    auto selected=NSMakeRange(range.location+sep.length,insert.length-sep.length);
    [self.editor setSelectedRange:selected];[self.editor scrollRangeToVisible:selected];
    [self validateText];
    if(self.save.enabled)self.message.stringValue=[NSString stringWithFormat:@"Added %lu %@ for review. Save to use the new spellings.",added.count,added.count==1?@"entry":@"entries"];
}
-(BOOL)commit{
    if(live()||stopping||finishing||engine.session.gate.phase==Drain){
        self.message.stringValue=@"Finish this take first. Your changes will be here.";return NO;
    }
    auto next=std::make_shared<Dictionary>();
    if(!self.loaded||next->parse(utf(self.editor.string))){[self validateText];return NO;}
    if(!terms::store(self.file,self.editor.string,self.loaded)){
        self.message.stringValue=@"Couldn’t save. The file may have changed. Copy your edits and reopen this window.";return NO;
    }
    engine.session.dictionary=std::move(next);
    self.loaded=self.editor.string;
    return YES;
}
-(void)saveList:(id)sender{if([self commit])[self.window close];}
-(void)cancel:(id)sender{[self.window close];}
-(void)windowWillClose:(NSNotification*)n{++self.version;}
-(BOOL)windowShouldClose:(NSWindow*)sender{
    if(!self.loaded||[self.loaded isEqual:self.editor.string])return YES;
    auto a=[NSAlert new];a.messageText=@"Save dictionary changes?";
    [a addButtonWithTitle:@"Save"];[a addButtonWithTitle:@"Cancel"];[a addButtonWithTitle:@"Discard"];
    [a beginSheetModalForWindow:sender completionHandler:^(NSModalResponse result){
        if(result==NSAlertThirdButtonReturn||(result==NSAlertFirstButtonReturn&&[self commit]))[sender close];
    }];
    return NO;
}
@end
