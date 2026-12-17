#pragma once
#import <AppKit/AppKit.h>
#include "scope.hpp"
#include "segments.hpp"
#include "optics.hpp"
namespace deck {
using namespace yap;
constexpr double W=bodyWidth,H=188,bodySize=13,lineStep=pitch;
constexpr double frameWidth=W+loopWidth;
static double panelHeight(unsigned n=0){return panelPoints(n);}
static CGFloat editorX(){return 35;}
static CGFloat editorY(){return 124;}
static CGFloat editorWidth(){return 464;}
static NSImage *caseImage,*boardImage,*rimImage;
static NSImage *plate(NSString *name,double h,double w=W){
    auto url=[NSBundle.mainBundle URLForResource:name withExtension:@"png"];
    if(!url)return nil;
    auto image=[[NSImage alloc]initWithContentsOfURL:url];
    if(!image.valid)return nil;
    image.size=NSMakeSize(w,h);
    return image;
}
static bool sources(){
    caseImage=plate(@"Cassette",H);
    boardImage=plate(@"Board",restHeight);
    rimImage=plate(@"Margin",panelPoints(5),frameWidth);
    return caseImage&&boardImage&&rimImage;
}
static NSString* ns(const string &s) {return [[NSString alloc] initWithBytes:s.data() length:s.size() encoding:NSUTF8StringEncoding]?:@"";}
static string utf(NSString *s){return string(s.UTF8String?:"",[s lengthOfBytesUsingEncoding:NSUTF8StringEncoding]);}
enum Mode { Rec, Typing, Working, Done, Hold, Trouble, Demo };
static NSColor *ink(unsigned c,double a=1){return [NSColor colorWithSRGBRed:(c>>16)/255. green:((c>>8)&255)/255. blue:(c&255)/255. alpha:a];}
static constexpr unsigned phosphor=0xfffdf7,bright=0xffffff,paper=0xf5f0e3,sub=0xa9a9a5,orange=0xff6137,blue=0x81bdff,lime=0xbadc92;
static void box(double x,double y,double w,double h,double r,unsigned c,double a=1){
    [ink(c,a) setFill];
    [[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(x,y,w,h) xRadius:r yRadius:r] fill];
}
static void disc(double x,double y,double r,unsigned c,double a=1){
    [ink(c,a) setFill];[[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(x-r,y-r,2*r,2*r)] fill];
}
#if !YAP_DISTRIBUTION
static void ring(double x,double y,double r,double w,unsigned c,double a=1){
    [ink(c,a) setStroke];auto b=[NSBezierPath bezierPathWithOvalInRect:NSMakeRect(x-r,y-r,2*r,2*r)];b.lineWidth=w;[b stroke];
}
static void shade(double x,double y,double w,double h,double r,unsigned a,unsigned b){
    auto brush=[[NSGradient alloc]initWithStartingColor:ink(a) endingColor:ink(b)];
    [brush drawInBezierPath:[NSBezierPath bezierPathWithRoundedRect:NSMakeRect(x,y,w,h) xRadius:r yRadius:r] angle:90];
}
#endif
static NSFont* mono(double size,double weight=NSFontWeightMedium){
    static NSString *family=[]()->NSString*{
        for(NSString *name in @[@"Berkeley Mono",@"Berkeley Mono Variable",@"Mona Sans Mono"]){
            if([NSFontManager.sharedFontManager availableMembersOfFontFamily:name].count)return name;
        }
        return nil;
    }();
    if(family){
        auto f=[NSFontManager.sharedFontManager fontWithFamily:family traits:0 weight:weight>=NSFontWeightBold?9:weight>=NSFontWeightSemibold?8:weight>=NSFontWeightMedium?6:5 size:size];
        if(f)return f;
    }
    return [NSFont monospacedSystemFontOfSize:size weight:weight];
}
static void label(NSString *s,double x,double y,NSFont *font,unsigned color,double tracking=0,double align=0) {
    auto a=@{NSFontAttributeName:font,NSForegroundColorAttributeName:ink(color),NSKernAttributeName:@(tracking)};
    [s drawAtPoint:NSMakePoint(x-align*[s sizeWithAttributes:a].width,y) withAttributes:a];
}
#if !YAP_DISTRIBUTION
static void reel(double x,double y,double angle,double progress) {
    disc(x,y+1,27,0x030405);
    ring(x,y,26.5,1,0x424341);
    disc(x,y,25,0x18191a);
    ring(x,y,24,.9,0x797976);
    disc(x,y,13+progress*8,0x62544b);
    for(int k=0;k<5;k++)ring(x,y,13+progress*8-k*1.25,.6,0x251e19,.52);
    disc(x,y,11,0x131314);
    ring(x,y,8,2,0xd9d4c9);
    for(int k=0;k<3;k++){
        auto a=angle+k*M_PI*2/3;
        auto b=[NSBezierPath bezierPath];
        [b moveToPoint:NSMakePoint(x+cos(a)*8,y+sin(a)*8)];
        [b lineToPoint:NSMakePoint(x+cos(a)*21.5,y+sin(a)*21.5)];
        b.lineWidth=6; b.lineCapStyle=NSLineCapStyleRound;
        [ink(0xdad5c8) setStroke];[b stroke];
        disc(x+cos(a)*19.5,y+sin(a)*19.5,1.5,0x262727);
    }
    ring(x,y,23.2,2,0xdad5c8);
    disc(x,y,4,0x494a47);disc(x,y,2.3,0x121313);
}
#endif
static NSMutableAttributedString* transcript(const Session& s,Mode m,bool *atTail=nullptr) {
    auto full=[[NSMutableAttributedString alloc]init];
    auto p=[NSMutableParagraphStyle new];p.minimumLineHeight=lineStep;p.maximumLineHeight=lineStep;p.lineBreakMode=NSLineBreakByWordWrapping;
    for(auto &v:s.parts(m==Done||m==Hold,atTail)){
        auto font=mono(bodySize,v.typed?NSFontWeightSemibold:NSFontWeightRegular);
        auto a=@{NSFontAttributeName:font,NSForegroundColorAttributeName:ink(v.typed?bright:v.volatileText?0xf6f4f0:phosphor),NSShadowAttributeName:optics::bloom(),NSParagraphStyleAttributeName:p,NSLigatureAttributeName:@0};
        [full appendAttributedString:[[NSAttributedString alloc]initWithString:ns(v.text) attributes:a]];
    }
    return full;
}
static NSBitmapImageRep *bitmap(double,double,double,void (^)(void));
static NSRect core(double height){return NSMakeRect(15.25,5.25,504.1,height-10.5);}
static void baseTint(double h,bool dark,bool solid){
    auto rect=core(h);
    box(rect.origin.x,rect.origin.y,rect.size.width,rect.size.height,11.25,dark?0x464645:0xe3e3e3,solid?1.:.64);
}
static NSBitmapImageRep *frost(NSBitmapImageRep *image,bool dark,bool solid){
    if(!solid)return image;
    unsigned gray=dark?51:228;
    for(int y=0;y<image.pixelsHigh;++y){
        auto row=image.bitmapData+y*image.bytesPerRow;
        for(int x=0;x<image.pixelsWide;++x){
            auto p=row+4*x;
            unsigned a=p[3];
            if(a<=30||a==255)continue;
            for(int i=0;i<3;++i)p[i]=std::min(255u,p[i]+((255-a)*gray+127)/255);
            p[3]=255;
        }
    }
    return image;
}
static void assemble(double height){
    auto outer=[&](double y,double h,double at,double length){
        [rimImage drawInRect:NSMakeRect(0,at,frameWidth,length) fromRect:NSMakeRect(0,rimImage.size.height-y-h,frameWidth,h) operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
    };
    const double start=127,end=panelPoints(5)-63;
    outer(0,start,0,start);
    outer(start,end-start,start,height-start-63);
    outer(end,63,height-63,63);
    [NSGraphicsContext saveGraphicsState];
    [[NSBezierPath bezierPathWithRoundedRect:core(height) xRadius:11.25 yRadius:11.25]addClip];
    auto region=[&](NSImage *plate,double y,double h,double top,double length,double opacity=1.){
        [plate drawInRect:NSMakeRect(0,top,W,length) fromRect:NSMakeRect(0,plate.size.height-y-h,W,h) operation:NSCompositingOperationSourceOver fraction:opacity respectFlipped:YES hints:nil];
    };
    double top=std::min(158.,height-29.);
    double base=std::min(70.,height-top);
    region(boardImage,0,top,0,top,.82);
    if(height>top+base)region(boardImage,158,4,top,height-top-base,.82);
    region(boardImage,restHeight-base,base,height-base,base,.82);
    region(caseImage,0,105,0,105);
    region(caseImage,105,2,105,8);
    region(caseImage,107,20,113,20);
    region(caseImage,127,32,133,height-162);
    region(caseImage,159,29,height-29,29);
    optics::plate(W,height,false);
    [NSGraphicsContext restoreGraphicsState];
}
static NSBitmapImageRep *assembled(double h){
    return bitmap(frameWidth,h,2,^{assemble(h);});
}
static NSBitmapImageRep *panels[2];
static NSBitmapImageRep *baked(double h){
    auto &plate=panels[h==restHeight?0:1];
    if(!plate)plate=assembled(h);
    return plate;
}
#if !YAP_DISTRIBUTION
static bool storeFaces(NSString *dir){
    if(!sources())return false;
    NSMutableData *all=[NSMutableData data];
    for(unsigned k:{0,1}){
        int h=panelHeight(k+5);
        auto plate=baked(h);
        for(unsigned i:{0,1}){
            auto part=i?optics::stack[k].front:plate;
            NSInteger width=i?W:frameWidth,height=h;
            if(!part||part.pixelsWide!=2*width||part.pixelsHigh!=2*height||part.bytesPerRow<width*8)return false;
            for(int y=0;y<2*height;++y)[all appendBytes:part.bitmapData+y*part.bytesPerRow length:width*8];
        }
    }
    auto bytes=[all compressedDataUsingAlgorithm:NSDataCompressionAlgorithmLZFSE error:nil];
    return [bytes writeToFile:[dir stringByAppendingPathComponent:@"Deck.lzfse"] atomically:YES];
}
#endif
static bool cached=false;
static bool loadFaces(){
    auto url=[NSBundle.mainBundle URLForResource:@"Deck" withExtension:@"lzfse"];
    if(!url)return false;
    auto file=[NSData dataWithContentsOfURL:url options:NSDataReadingMappedIfSafe error:nil];
    auto all=[file decompressedDataUsingAlgorithm:NSDataCompressionAlgorithmLZFSE error:nil];
    auto p=static_cast<const uint8_t*>(all.bytes);
    auto pixels=(W+frameWidth)*(panelPoints(5)+panelPoints(6));
    if(!p||all.length!=NSUInteger(16*pixels))return false;
    for(unsigned k:{0,1}){
        for(unsigned i:{0,1}){
            NSInteger w=i?W:frameWidth,h=panelPoints(k+5);
            auto layer=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil pixelsWide:w*2 pixelsHigh:h*2 bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:w*8 bitsPerPixel:32];
            if(!layer||!layer.bitmapData)return false;
            layer.size=NSMakeSize(w,h);
            size_t n=layer.pixelsHigh*layer.bytesPerRow;
            memcpy(layer.bitmapData,p,n);p+=n;
            if(i)optics::stack[k].front=layer;
            else panels[k]=layer;
        }
    }
    return true;
}
static bool appearance(){
    cached=loadFaces();
    if(cached)return true;
    for(unsigned k:{0,1}){panels[k]=nil;optics::stack[k]={};}
    return sources();
}
#if !YAP_DISTRIBUTION
static bool checkFaces(){
    if(!cached||!sources())return false;
    for(unsigned k:{0,1}){
        auto saved=optics::stack[k].front;
        auto h=panelHeight(k+5);
        auto ref=assembled(h);
        auto same=[](NSBitmapImageRep *a,NSBitmapImageRep *b){
            if(!a||!b||a.pixelsHigh!=b.pixelsHigh||a.pixelsWide!=b.pixelsWide)return false;
            for(int j=0;j<a.pixelsHigh;j++)
                if(memcmp(a.bitmapData+j*a.bytesPerRow,b.bitmapData+j*b.bytesPerRow,a.pixelsWide*4))return false;
            return true;
        };
        if(!same(ref,panels[k])||!same(saved,optics::stack[k].front))return false;
    }
    puts("Built-in case and optics match the complete render at both heights");
    return true;
}
#endif
static void housing(double height){
    if(height!=panelHeight(5)&&height!=panelHeight(6)){assemble(height);return;}
    [baked(height) drawInRect:NSMakeRect(0,0,frameWidth,height) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
}
static void draw(const Tape& t,const Session& s, Mode m,NSString *message=nil,NSRange selection=NSMakeRange(NSNotFound,0),double height=panelHeight(),bool hosted=false,bool empty=false,NSBitmapImageRep *overlay=nil,bool mounted=false,bool counterOnly=false) {
    auto active=m==Rec||m==Typing||m==Demo;
    unsigned accent=m==Done?lime:m==Typing?blue:m==Working||m==Hold?0xffb14f:orange;
    NSString* state=m==Typing?@"EDIT":m==Trouble?@"STOP":m==Demo?@"DEMO":m==Working?@"WAIT":@"REC";
    int ticks=int(t.seconds()*10);
    auto counter=[NSString stringWithFormat:@"%02d:%02d.%d",ticks/600,ticks/10%60,ticks%10];
    if(!mounted)housing(height);
    if(!counterOnly){
        disc(132.5,27.5,6,accent,.10);disc(132.5,27.5,3.45,accent);
        digits::row(state,ink(accent),141,21.5,12,11);
    }
    digits::row(counter,ink(paper),267.5,18.5,17.5,15,true);
    if(counterOnly)return;
    if(!hosted){
        auto rep=overlay?:scope::frame(t,active);
        if(!rep)abort();
        [rep drawInRect:NSMakeRect(scope::x,scope::y,scope::w,scope::h) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
    }
    if(message||(hosted?empty:s.output(false).empty())){
        label(message?:@"Speak or type here",editorX(),editorY()+1,mono(bodySize,NSFontWeightRegular),message?paper:0xc8c9cc);
        label(active?@"⌥  Finish     Esc  Cancel":@"Check the menu bar for details",editorX(),editorY()+4*lineStep,mono(12,NSFontWeightRegular),0xc1c3c3);
    }else{
        if(hosted)return;
        auto text=transcript(s,m);
        if(!text.length){optics::plate(W,height,true);return;}
        NSUInteger caret=text.length, length=0;
        bool cursor=m==Typing && !s.runs.empty() && s.runs.back().typed;
        if(cursor && selection.location!=NSNotFound){
            auto n=ns(s.runs.back().literal).length;
            caret=text.length-std::min(n,text.length)+std::min(selection.location,n);
            length=std::min(selection.length,text.length-caret);
        }
        if(caret>480){
            auto prefix=[text.string rangeOfComposedCharacterSequencesForRange:NSMakeRange(0,caret-480)];
            [text deleteCharactersInRange:prefix];caret-=prefix.length;
        }
        if(text.length>caret+480)[text deleteCharactersInRange:[text.string rangeOfComposedCharacterSequencesForRange:NSMakeRange(caret+480,text.length-caret-480)]];
        if(length) [text addAttribute:NSBackgroundColorAttributeName value:ink(0x35516e) range:NSMakeRange(caret,std::min(length,text.length-caret))];
        if(cursor&&caret==text.length)[text appendAttributedString:[[NSAttributedString alloc]initWithString:@"​" attributes:[text attributesAtIndex:caret-1 effectiveRange:nil]]];
        auto storage=[[NSTextStorage alloc]initWithAttributedString:text];
        auto manager=[NSLayoutManager new];
        auto container=[[NSTextContainer alloc]initWithSize:NSMakeSize(editorWidth(),CGFLOAT_MAX)];
        container.lineFragmentPadding=0;
        [manager addTextContainer:container];[storage addLayoutManager:manager];
        auto glyphs=[manager glyphRangeForTextContainer:container];
        CGFloat h=NSHeight([manager usedRectForTextContainer:container]);
        NSPoint point=NSZeroPoint;
        if(cursor && caret<text.length){
            auto i=[manager glyphIndexForCharacterAtIndex:caret];
            auto line=[manager lineFragmentRectForGlyphAtIndex:i effectiveRange:nil];
            point=[manager locationForGlyphAtIndex:i];point.y=line.origin.y;
            h=std::min(h,NSMaxY(line));
        }
        [NSGraphicsContext saveGraphicsState];NSRectClip(NSMakeRect(editorX()-1,editorY(),editorWidth()+2,height-restHeight+rows(0)*lineStep));
        NSPoint origin=NSMakePoint(editorX(),editorY()+1-std::max(0.,h-(height-restHeight+rows(0)*lineStep)));
        [manager drawBackgroundForGlyphRange:glyphs atPoint:origin];
        [manager drawGlyphsForGlyphRange:glyphs atPoint:origin];
        if(cursor && !length)box(round(origin.x+point.x),round(origin.y+point.y)+1,1.5,lineStep-2,.5,bright);
        [NSGraphicsContext restoreGraphicsState];
    }
    if(!hosted)optics::plate(W,height,true);
}
static NSBitmapImageRep *bitmap(double w,double h,double scale,void (^paint)(void)) {
    auto b=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil pixelsWide:round(w*scale) pixelsHigh:round(h*scale) bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:0 bitsPerPixel:0];
    b.size=NSMakeSize(w,h);
    [NSGraphicsContext saveGraphicsState];
    auto ctx=[NSGraphicsContext graphicsContextWithBitmapImageRep:b];
    NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithCGContext:ctx.CGContext flipped:YES];
    CGContextTranslateCTM(ctx.CGContext,0,h); CGContextScaleCTM(ctx.CGContext,1,-1);
    CGContextClearRect(ctx.CGContext,CGRectMake(0,0,w,h));
    paint(); [NSGraphicsContext restoreGraphicsState];
    return b;
}
#if !YAP_DISTRIBUTION
static void png(NSString *path,double w,double h,double scale,void (^paint)(void)){
    auto b=bitmap(w,h,scale,paint);
    if(![[b representationUsingType:NSBitmapImageFileTypePNG properties:@{}]writeToFile:path atomically:YES])abort();
}
static void icon(NSString* dir){
    [NSFileManager.defaultManager createDirectoryAtPath:dir withIntermediateDirectories:YES attributes:nil error:nil];
    for(int size:{16,32,128,256,512})for(int s:{1,2}){
        png([dir stringByAppendingFormat:@"/icon_%dx%d%@.png",size,size,s==1?@"":@"@2x"],256,256,size*s/256.,^{
            shade(22,22,212,212,48,0x414246,0x0c0d0e);
            box(28,28,200,200,44,0x161718);
            auto c=NSGraphicsContext.currentContext.CGContext;
            CGContextSaveGState(c);CGContextScaleCTM(c,2.8,2.8);reel(128/2.8,122/2.8,-1.57,.7);CGContextRestoreGState(c);
            disc(196,192,19,0x161718);disc(196,192,13,orange);
        });
    }
}
#endif
}
