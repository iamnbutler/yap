#pragma once
#import <AppKit/AppKit.h>
#include <algorithm>
#include <cmath>
namespace optics {
struct Glass {
    NSBitmapImageRep *back=nil,*front=nil;
    void expose(int x0,int y0,int w,int h,int r,bool editor){
        auto sq=[](float x){return x*x;};
        auto smooth=[](float x,float a,float b){
            float f=std::clamp((x-a)/(b-a),0.f,1.f);
            return f*f*(3.f-2.f*f);
        };
        auto px=[](float x){return (unsigned char)std::clamp(int(x+.5f),0,255);};
        unsigned char *b=back.bitmapData,*f=front.bitmapData;
        int stride=back.bytesPerRow;
        for(int j=0;j<h;j++){
            float y=j+.5f;
            float dy=std::max(std::abs(y-h*.5f)-h*.5f+r,0.f);
            float by=editor?y-std::clamp(y-24.f,0.f,float(h-48))*((h-199.f)/(h-48)):y;
            float v=by/(editor?199.f:h);
            for(int i=0;i<w;i++){
                float x=i+.5f,u=x/w;
                float dx=std::max(std::abs(x-w*.5f)-w*.5f+r,0.f);
                float d=std::min(std::min({x,y,w-x,h-y}),r-std::sqrt(dx*dx+dy*dy));
                if(d<-.5f)continue;
                int index=(j+y0)*stride+(i+x0)*4;
                float a=smooth(d,-.5f,.5f);
                float t=u+.106f*(v-.5f)+.034f*sq(v-.55f)+.014f*sq(u-.5f);
                float left=(1-smooth(t,.226f,.272f))*(1-smooth(v,-.6f,1.6f))*(.67f+.33f*u);
                float soft=std::exp(-sq((t-.182f)*3.8f)-sq(v*1.9f));
                float beam=std::exp(-sq((t-.252f)*55)-sq(v));
                float right=(smooth(t,.836f,.85f)-smooth(t,.855f,.99f))*(1-smooth(v,-.2f,.89f));
                float flare=.127f*left+.076f*soft+.044f*beam+.042f*right+.024f*std::exp(-v*3);
                flare+=(smooth(t,.046f,.052f)-smooth(t,.316f,.332f))*(.067f*std::pow(1-v,1.72f))+
                    .045f*std::exp(-sq((t-.320f)*128))*sq(1-v);
                flare+=.094f*std::exp(-sq((d-2.1f)/1.25f))*sq(1-v)+.034f*std::exp(-sq((d-3.7f)/1.8f))*sq(sq(v));
                float mesh=editor?((i&1)?.021f:0.f)+((j&1)?.062f:0.f):0.f;
                float glint=(editor?.31f:.27f)*flare;
                float glow=std::exp(-sq((u-.48f)*1.6f)-sq((v-.37f)*1.31f));
                uint32_t grain=i*0x93782317u+int(std::round(by-.5f))*0x291a1895u;
                grain=(grain^(grain>>16))*0x58a291b5u;
                float noise=float(grain>>24)/90.f-1.4f;
                float fade=1-.34f*std::exp(-std::max(0.f,d)/5.5f);
                float inner=smooth(d,.35f,2.8f);
                float rim=3+19*v*v*v;
                float light=(editor?6.f:9.f)+glow*(editor?11.f:10.f)+noise+(editor?1.6f-16*mesh:0);
                float base=std::lerp(rim,light*fade,inner);
                b[index]=px(base*a);b[index+1]=px((base+1)*a);b[index+2]=px((base+3+glow*2)*a);b[index+3]=px(255*a);
                float amount=glint*inner*a;
                f[index]=px(194*amount);f[index+1]=px(221*amount);f[index+2]=px(246*amount);
                f[index+3]=px(255*(amount+.31f*mesh*inner*a*(1-amount)));
            }
        }
    }
    void prepare(int w,int h){
        auto image=[&](){
            auto r=[[NSBitmapImageRep alloc]initWithBitmapDataPlanes:nil pixelsWide:w pixelsHigh:h bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:w*4 bitsPerPixel:32];
            r.size=NSMakeSize(w*.5,h*.5);
            memset(r.bitmapData,0,w*h*4);
            return r;
        };
        back=image();front=image();
        expose(231,23,610,183,21,false);
        expose(48,236,974,h-265,14,true);
    }
};
static Glass stack[3];
static void plate(double w,double h,bool front){
    auto &g=stack[h==232?0:h==249?1:2];
    if((front?g.front:g.back).pixelsHigh!=h*2)g.prepare(w*2,h*2);
    auto img=front?g.front:g.back;
    [img drawInRect:NSMakeRect(0,0,w,h) fromRect:NSZeroRect operation:NSCompositingOperationSourceOver fraction:1 respectFlipped:YES hints:nil];
}
static NSShadow *bloom(){
    static NSShadow *s=[](){
        auto a=[NSShadow new];
        a.shadowColor=[NSColor colorWithSRGBRed:1 green:.984 blue:.945 alpha:.49];
        a.shadowBlurRadius=2.85;
        a.shadowOffset=NSZeroSize;
        return a;
    }();
    return s;
}
}
