#import <AppKit/AppKit.h>
#include <algorithm>
#include <cmath>

constexpr int W=660,H=444,L=158,R=W-L,Y=177,S=104,WindowHeight=464;
constexpr unsigned ink=0x102429,paper=0xeeeade,hot=0xfb4b26;
static NSColor *color(unsigned c, double alpha=1) {
    return [NSColor colorWithSRGBRed:(c>>16)/255. green:((c>>8)&255)/255. blue:(c&255)/255. alpha:alpha];
}
static NSBezierPath *path(double x,double y,double w,double h,double r=0) {
    return [NSBezierPath bezierPathWithRoundedRect:NSMakeRect(x,y,w,h) xRadius:r yRadius:r];
}
static void fill(NSBezierPath *p,unsigned c,double a=1) { [color(c,a) setFill]; [p fill]; }
static void line(NSBezierPath *p,unsigned c,double w=1,double a=1) {
    [color(c,a) setStroke]; p.lineWidth=w; [p stroke];
}
static void shade(NSBezierPath *p,unsigned c,unsigned d,double angle=90,double a=1,double b=1) {
    [[[NSGradient alloc] initWithStartingColor:color(c,a) endingColor:color(d,b)] drawInBezierPath:p angle:angle];
}
static NSBezierPath *disc(double x,double y,double r) {
    return [NSBezierPath bezierPathWithOvalInRect:NSMakeRect(x-r,y-r,2*r,2*r)];
}
static void print(NSString *s,double x,double y,NSFont *f,unsigned c,double kern=0,double anchor=0) {
    auto attrs=@{NSFontAttributeName:f, NSForegroundColorAttributeName:color(c), NSKernAttributeName:@(kern)};
    [s drawAtPoint:NSMakePoint(x-anchor*[s sizeWithAttributes:attrs].width,y) withAttributes:attrs];
}
static void draw(NSImage *img,NSRect to,NSRect from=NSZeroRect,double a=1) {
    [img drawInRect:to fromRect:from operation:NSCompositingOperationSourceOver fraction:a respectFlipped:YES hints:nil];
}
static void castShadow(double dy,double blur,unsigned c,double a) {
    auto sh=[NSShadow new]; sh.shadowColor=color(c,a); sh.shadowOffset=NSMakeSize(0,-dy); sh.shadowBlurRadius=blur; [sh set];
}
static void screw(double x,double y,double angle) {
    shade(disc(x,y,11),0x021822,0x7fc3ce);
    fill(disc(x,y,10),0x081519);
    shade(disc(x,y,8.3),0xb4bdbb,0x424748,62);
    line(disc(x,y,7.5),0x1c282a,.7);
    shade(disc(x,y,7),0x6b7378,0xc3c6c0,60);
    [NSGraphicsContext saveGraphicsState];
    auto c=NSGraphicsContext.currentContext.CGContext;
    CGContextTranslateCTM(c,x,y); CGContextRotateCTM(c,angle);
    for(int i=0;i<2;i++) {
        fill(path(-4.7,-.7,9.4,2.4,.4),0xe9eae4,.8);
        fill(path(-4.7,-1.1,9.4,2.2,.35),0x14191c);
        CGContextRotateCTM(c,M_PI_2);
    }
    [NSGraphicsContext restoreGraphicsState];
}
static void shell(NSImage *board,NSImage *cassette) {
    shade(path(0,0,W,H),0x20697a,0x051b20,65);
    draw(board,NSMakeRect(-19,-6,688,391),NSZeroRect,.8);
    draw(cassette,NSMakeRect(-17,-5,682,385),NSZeroRect,.58);
    shade(path(0,0,W,H),0x20ddea,0x088594,85,.31,.18);
    for(int i=0;i<110;i++){
        double x=4+((i*83)%650);
        double y=i%2?301+(i*3)%14:3+(i*7)%18;
        fill(path(x,y,4,2.1,.35),0xb7c1ae,.25);
        fill(path(x,y,1,2.1,.35),0xf7ba54,.48);
        fill(path(x+3,y,1,2.1,.35),0xf7ba54,.48);
    }
    for(int side:{0,1}) {
        [NSGraphicsContext saveGraphicsState];
        auto c=NSGraphicsContext.currentContext.CGContext;
        if(side){CGContextTranslateCTM(c,W,0);CGContextScaleCTM(c,-1,1);}
        for(int i=0;i<3;i++) {
            int x=3+i*6;
            line(path(x,6+i*4,W-2*x,H-12-i*8,16),0x09242e,2,.58);
            line(path(x+.8,7+i*4,W-2*x-1.6,H-14-i*8,16),0x95f8ff,.65,.3);
        }
        auto grip=path(5,52,24,252,9);
        shade(grip,0x10414c,0x02141d,0,.62,.4);
        line(grip,0x8adbeb,.9,.6);
        for(int i=0;i<45;i++){
            double y=56+i*5.5;
            fill(path(7,y,20,2.65,1),0x02131b,.44);
            fill(path(4,y+1.35,25,.65,.3),0xa4f1ff,.48);
        }
        [NSGraphicsContext restoreGraphicsState];
    }
    auto bridge=[NSBezierPath bezierPath];
    [bridge moveToPoint:{91,H+2}]; [bridge lineToPoint:{110,314}];
    [bridge curveToPoint:{121,307} controlPoint1:{113,307} controlPoint2:{116,307}];
    [bridge lineToPoint:{539,307}];
    [bridge curveToPoint:{550,314} controlPoint1:{545,307} controlPoint2:{547,307}];
    [bridge lineToPoint:{569,H+2}]; [bridge closePath];
    line(bridge,0x031519,6); line(bridge,0x5cadb7,3); line(bridge,0x143944,1);
    shade(bridge,0x276475,0x052026,90,.64,.89);
    [NSGraphicsContext saveGraphicsState];
    [bridge addClip];
    for(int y=311;y<H;y+=3){
        fill(path(94,y,472,1.25),0x061319,.38);
        fill(path(94,y+1.3,472,.55),0x8edae8,.23);
    }
    [NSGraphicsContext restoreGraphicsState];
    for(int x:{144,220,440,516}){
        bool hole=x==144||x==516;
        auto p=path(x-14,hole?328:323,28,hole?28:22,hole?14:5);
        line(p,0x071d24,6); line(p,0x7bb7bc,2.5,.6);
        shade(p,0x00070b,0x0f1d21);
        line(p,0x01090a);
    }
    for(int i=0;i<2;i++){
        double x=32+i*547;
        shade(path(x,322,49,12,6),0x04202a,0x408493);
        fill(path(x+1.5,323,46,9,5),0x071b22);
        for(int k=0;k<10;k++)fill(path(x+5+k*4,325,1,5,.45),0x51a0a8,.45);
    }
    shade(path(0,375,W,H-375),0x0f414e,0x081a20);
    for(int i=0;i<13;i++){
        double x=24+i*48;
        fill(path(x,381,34,47,5),0x030d12,.6);
        shade(path(x+.5,383,33,44,4),0x174454,0x1d535f,6,.6,.85);
        line(path(x+.5,382,33,46,5),0x98f1fb,.6,.36);
    }
    for(int y:{367,370,373,376,379,428,431}){
        fill(path(0,y,W,2),0x02171b,.72);
        fill(path(0,y+1,W,.8),0x8bd5e0,.55);
    }
    for(int x:{22,W-22}) for(int y:{22,351}) screw(x,y,x*.017+y*.05);
    screw(330,335,-.14);
    shade(path(0,0,W,H),0xb3f1ff,0xb3f1ff,18,.09,0);
    line(path(1.5,1.5,W-3,H-3,23),0xb2ebf0,2,.42);
    line(path(2.5,2.5,W-5,H-5,21),0x07242b,1,.43);
    for(double edge:{42.,610.}){
        auto panel=[NSBezierPath bezierPath];
        [panel moveToPoint:{edge,-1}]; [panel lineToPoint:{edge+120,-1}];
        [panel lineToPoint:{edge+7,H+1}]; [panel lineToPoint:{edge-102,H+1}];
        [panel closePath]; shade(panel,0xf2fbff,0xdef5ff,80,.13,.015);
    }
}
static void stripe(double x,double y,double w,double h,unsigned c) {
    auto p=[NSBezierPath bezierPath];[p moveToPoint:{x+h*.31,y}];[p lineToPoint:{x+w+h*.31,y}];
    [p lineToPoint:{x+w,y+h}];[p lineToPoint:{x,y+h}];[p closePath];fill(p,c);
}
static void face() {
    auto lip=path(36,24,588,274,22);
    line(lip,0x8adcdf,3,.64);
    line(lip,0x082129,1.75);
    shade(lip,0x04151c,0x244f5b);
    auto label=path(40,28,580,266,19);
    [NSGraphicsContext saveGraphicsState];
    castShadow(2,3,0,1);
    fill(label,paper);
    [NSGraphicsContext restoreGraphicsState];
    shade(label,0xfaf7ec,0xdedbcc,64);
    line(label,0xffffff,.85,.7);
    auto logo=[[[NSFont systemFontOfSize:60 weight:NSFontWeightBlack]fontDescriptor]fontDescriptorWithDesign:NSFontDescriptorSystemDesignSerif];
    auto f=[NSFont fontWithDescriptor:[logo fontDescriptorWithSymbolicTraits:logo.symbolicTraits|NSFontDescriptorTraitItalic] size:60];
    print(@"Yap",67,25,f,ink,-3.6);
    print(@"Drag Yap to Applications",365,56,[NSFont monospacedSystemFontOfSize:17 weight:NSFontWeightSemibold],ink,-.65,.5);
    fill(path(549,49,44,36,4),ink);
    print(@"A",571,48,[NSFont systemFontOfSize:30 weight:NSFontWeightHeavy],paper,0,.5);
    [NSGraphicsContext saveGraphicsState];
    [label addClip];
    for(int i=0;i<4;i++)fill(path(38,131+i*21,584,19),((unsigned[]){0x112f39,0x166071,0x229aa9,0x5fcbcc})[i]);
    [NSGraphicsContext restoreGraphicsState];
    for(int i=0;i<7;i++)stripe(299+i*9,243,6,13,hot);
    auto window=path(76,117,508,110,37);
    line(window,paper,10); line(window,ink,5.5); line(window,0x889592,2.5);
    shade(window,0x06131a,0x1d2b2d);
    [NSGraphicsContext saveGraphicsState];
    [window addClip];
    for(int x:{L,R}){
        shade(disc(x,Y,78),0x374449,0x020b10,130);
        for(int i=0;i<15;i++)
            line(disc(x,Y,77-i*1.15),i%3?0x90806d:0x02080a,.7,i%3?.49:.8);
        shade(disc(x,Y,61.5),0xd0d5cd,0x485159,56);
        line(disc(x,Y,61.5),0x050b0d,1.4);
        fill(disc(x,Y,59),0x0a1014);
        for(int j=0;j<20;j++){
            double t=j*M_PI/10;
            fill(disc(x+55*cos(t),Y+55*sin(t),1.8),0x6e797c);
        }
    }
    [NSGraphicsContext restoreGraphicsState];
    for(int i=-14;i<=14;i++){
        int n=i%7?3:7;
        fill(path(330+i*6-.5,146-n,1,n),0xb9cdd1,.68);
    }
    for(int i=0;i<4;i++){
        auto p=[NSBezierPath bezierPath];
        for(int j=0;j<=123;j++){
            double u=j/123.;
            double a=exp(-pow((u-.45)*5,2))*sin(16*u+i*.63)*(18-i*2.6);
            NSPoint v={255.+j,Y+a};
            if(j)[p lineToPoint:v];else [p moveToPoint:v];
        }
        [NSGraphicsContext saveGraphicsState]; castShadow(0,6,0x64caff,1);
        line(p,0x95edff,1.5,.85-.16*i);
        [NSGraphicsContext restoreGraphicsState];
    }
    auto p=[NSBezierPath bezierPath];
    [p moveToPoint:{376,Y}];[p lineToPoint:{406,Y}];[p moveToPoint:{393,Y-13}];
    [p lineToPoint:{406,Y}];[p lineToPoint:{393,Y+13}];
    p.lineJoinStyle=NSLineJoinStyleRound;p.lineCapStyle=NSLineCapStyleRound;
    line(p,0xff693b,4);
    for(int i=0;i<26;i++)fill(path(266+5*i,208,3,8),i<19?paper:0x3a4c50,.84);
    [NSGraphicsContext saveGraphicsState];
    [window addClip];
    shade(window,0x82a4b5,0xffffff,27,.11,0);
    for(double edge:{134.,508.}) {
        auto glint=[NSBezierPath bezierPath];
        [glint moveToPoint:{edge,105}]; [glint lineToPoint:{edge+102,105}];
        [glint lineToPoint:{edge+36,276}]; [glint lineToPoint:{edge-64,276}];[glint closePath];
        shade(glint,0xe7faff,0xd6efff,71,.105,.005);
    }
    [NSGraphicsContext restoreGraphicsState];
}
static NSBitmapImageRep *bitmap(int s, NSImage *board, NSImage *cassette) {
    auto b=[[NSBitmapImageRep alloc] initWithBitmapDataPlanes:nil pixelsWide:W*s pixelsHigh:H*s bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:W*s*4 bitsPerPixel:32];
    b.size=NSMakeSize(W,H);
    [NSGraphicsContext saveGraphicsState];
    auto c=[NSGraphicsContext graphicsContextWithBitmapImageRep:b].CGContext;
    NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithCGContext:c flipped:YES];
    NSGraphicsContext.currentContext.imageInterpolation=NSImageInterpolationHigh;
    CGContextTranslateCTM(c,0,H);
    CGContextScaleCTM(c,1,-1);
    shell(board,cassette);
    face();
    uint32_t grain=0x391;
    for(int i=0;i<W*H*s*s;i++){
        grain^=grain<<13;grain^=grain>>17;grain^=grain<<5;
        int delta=(int(grain&15)+int(grain>>28)-15)/2;
        for(int j=0;j<3;j++){
            auto &v=b.bitmapData[4*i+j];v=std::clamp(v+delta,0,255);
        }
    }
    [NSGraphicsContext restoreGraphicsState];
    return b;
}
int main(int argc,char **argv){
    @autoreleasepool {
        NSString *root=@(argv[1]);
        if(argc==2){
            auto reps=[NSBitmapImageRep imageRepsWithContentsOfFile:root];
            if(reps.count!=2)return 1;
            for(int i=0;i<2;i++){
                auto r=reps[i];
                if(r.pixelsWide!=W*(i+1)||r.pixelsHigh!=H*(i+1)||!NSEqualSizes(r.size,NSMakeSize(W,H)))return 2;
            }
            return 0;
        }
        auto read=[&](NSString *name){
            auto img=[[NSImage alloc] initWithContentsOfFile:[root stringByAppendingPathComponent:name]];
            if(!img.valid){fprintf(stderr,"Missing artwork %s\n",name.UTF8String);exit(1);}
            return img;
        };
        auto board=read(@"Board.png"),cassette=read(@"Cassette.png");
        NSString *dir=@(argv[2]);
        auto b=bitmap(2,board,cassette);
        auto tiff=[NSBitmapImageRep TIFFRepresentationOfImageRepsInArray:@[bitmap(1,board,cassette),b]
                    usingCompression:NSTIFFCompressionLZW factor:1.0];
        if(![tiff writeToFile:[dir stringByAppendingPathComponent:@"Stock.tiff"] atomically:YES])return 3;
        if(argc==4){
                [NSGraphicsContext saveGraphicsState];
                auto c=[NSGraphicsContext graphicsContextWithBitmapImageRep:b].CGContext;
                NSGraphicsContext.currentContext=[NSGraphicsContext graphicsContextWithCGContext:c flipped:YES];
                CGContextTranslateCTM(c,0,H);CGContextScaleCTM(c,1,-1);
                for(int x:{L,R}){
                    auto img=x==L?read(@"Yap.icns"):[NSWorkspace.sharedWorkspace iconForFile:@"/Applications"];
                    draw(img,NSMakeRect(x-S/2,Y-S/2,S,S));
                    print(x==L?@"Yap":@"Applications",x,Y+S/2+9,[NSFont systemFontOfSize:13],ink,0,.5);
                }
                [NSGraphicsContext restoreGraphicsState];
                if(![[b representationUsingType:NSBitmapImageFileTypePNG properties:@{}]writeToFile:[dir stringByAppendingPathComponent:@"preview.png"] atomically:YES])return 4;
        }
        printf("[%d,%d,%d,%d,%d,%d]\n",W,WindowHeight,L,R,Y,S);
    }
}
