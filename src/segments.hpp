#pragma once
#import <AppKit/AppKit.h>
#include <array>
#include <cmath>
namespace digits {
constexpr unsigned mask(const char *parts){
    unsigned bits=0;
    while(*parts){
        auto i=*parts++;
        bits|=1u<<(i>='a'?10+i-'a':i-'0');
    }
    return bits;
}
constexpr unsigned code(unichar c){
    switch(c>='a'&&c<='z'?c-32:c){
        case '0':return mask("01234567");
        case '1':return mask("23");
        case '2':return mask("01289546");
        case '3':return mask("01239845");
        case '4':return mask("78923");
        case '5':return mask("01789345");
        case '6':return mask("017893456");
        case '7':return mask("0123");
        case '8':return mask("0123456789");
        case '9':return mask("012378945");
        case 'A':return mask("01236789");
        case 'C':return mask("015467");
        case 'D':return mask("012345be");
        case 'E':return mask("01769854");
        case 'I':return mask("01be54");
        case 'M':return mask("76ac23");
        case 'O':return mask("01234567");
        case 'P':return mask("0127896");
        case 'R':return mask("0127896d");
        case 'S':return mask("01789345");
        case 'T':return mask("01be");
        case 'W':return mask("76fd23");
        case 'X':return mask("acdf");
    }
    return 0;
}
static_assert(code('X')==0xb400 && code('0')==255 && code('8')==1023);
static CGPathRef stencil(unsigned bits){
    static std::array<CGPathRef,128> paths{};
    static std::array<unsigned,128> keys{};
    static unsigned count=0;
    for(unsigned j=0;j<count;j++)if(bits==keys[j])return paths[j];
    constexpr double segments[][4]={
        {0,0,4,0},{4,0,8,0},{8,0,8,7},{8,7,8,14},
        {8,14,4,14},{4,14,0,14},{0,14,0,7},{0,7,0,0},
        {0,7,4,7},{4,7,8,7},{0,0,4,7},{4,0,4,7},
        {4,7,8,0},{4,7,8,14},{4,7,4,14},{4,7,0,14}
    };
    auto path=CGPathCreateMutable();
    for(unsigned i=0;i<16;i++){
        if(!(bits&(1u<<i)))continue;
        auto [x,y,endX,endY]=segments[i];
        double dx=endX-x,dy=endY-y,len=std::hypot(dx,dy);
        bool diagonal=dx&&dy;
        double half=diagonal?.565:.66;
        double inset=diagonal?.88:dy?.32:.20;
        double bevel=diagonal?.53:dy?.55:.38;
        CGAffineTransform tr={dx/len,dy/len,-dy/len,dx/len,x,y};
        CGPoint pts[]={{inset,0},{inset+bevel,-half},{len-inset-bevel,-half},{len-inset,0},{len-inset-bevel,half},{inset+bevel,half}};
        for(auto &pt:pts){
            pt=CGPointApplyAffineTransform(pt,tr);
            pt.x=std::round(pt.x*64)/64;
            pt.y=std::round(pt.y*64)/64;
        }
        CGPathAddLines(path,nullptr,pts,6);
        CGPathCloseSubpath(path);
    }
    if(count>=paths.size())abort();
    keys[count]=bits;paths[count++]=path;
    return path;
}
static void glyph(CGContextRef ctx,unsigned bits,double x,double y,double size,bool ghost=false){
    CGContextSaveGState(ctx);
    CGContextTranslateCTM(ctx,std::round(x*4)/4,std::round(y*4)/4);
    CGContextScaleCTM(ctx,size/14,size/14);
    if(ghost){
        CGContextSaveGState(ctx);
        CGContextSetAlpha(ctx,.068);
        CGContextAddPath(ctx,stencil(65535));
        CGContextFillPath(ctx);
        CGContextRestoreGState(ctx);
    }
    CGContextAddPath(ctx,stencil(bits));
    CGContextFillPath(ctx);
    CGContextRestoreGState(ctx);
}
static void row(NSString *s,NSColor *light,double x,double y,double size,double pitch,bool center=false){
    auto ctx=NSGraphicsContext.currentContext.CGContext;
    CGContextSaveGState(ctx);
    CGContextSetFillColorWithColor(ctx,light.CGColor);
    if(center){
        CGFloat width=0;
        for(NSUInteger i=0;i<s.length;i++){
            auto c=[s characterAtIndex:i];
            width+=(c==':'||c=='.')?pitch*.5:pitch;
        }
        x-=width*.5;
    }
    for(NSUInteger i=0;i<s.length;i++){
        auto c=[s characterAtIndex:i];
        if(c==':'||c=='.'){
            double w=pitch*.5,rad=size*.068;
            double cx=x+w*.5;
            auto dot=[&](double at){
                CGContextFillEllipseInRect(ctx,CGRectMake(cx-rad,y+size*at-rad,rad*2,rad*2));
            };
            if(c==':'){dot(.25);dot(.75);}else dot(.975);
            x+=w;
        }else{
            glyph(ctx,code(c),x+(pitch-size*8/14)*.5,y,size,true);
            x+=pitch;
        }
    }
    CGContextRestoreGState(ctx);
}
}
