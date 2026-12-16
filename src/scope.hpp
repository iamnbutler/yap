#pragma once
#import <MetalKit/MetalKit.h>
#import <QuartzCore/QuartzCore.h>
#include "motion.hpp"
namespace scope {
using namespace yap;
static id<MTLDevice> gpu;
static id<MTLCommandQueue> queue;
static id<MTLRenderPipelineState> pipeline;
static constexpr double x=12,y=9,w=502,h=106;
static bool prepare(){
    if(pipeline)return true;
    gpu=MTLCreateSystemDefaultDevice();
    queue=[gpu newCommandQueue];
    NSError *err=nil;
    auto url=[NSBundle.mainBundle URLForResource:@"Wave" withExtension:@"metallib"];
    auto lib=url?[gpu newLibraryWithURL:url error:&err]:nil;
    if(!lib){
        auto source=[NSString stringWithContentsOfURL:[NSBundle.mainBundle URLForResource:@"Wave" withExtension:@"metal"] encoding:NSUTF8StringEncoding error:&err];
        if(source)lib=[gpu newLibraryWithSource:source options:nil error:&err];
    }
    if(lib){
        auto desc=[MTLRenderPipelineDescriptor new];
        desc.vertexFunction=[lib newFunctionWithName:@"scopeVertex"];
        desc.fragmentFunction=[lib newFunctionWithName:@"scopeFragment"];
        desc.colorAttachments[0].pixelFormat=MTLPixelFormatBGRA8Unorm;
        pipeline=[gpu newRenderPipelineStateWithDescriptor:desc error:&err];
    }
    if(!pipeline)NSLog(@"Yap scope unavailable: %@",err);
    return pipeline!=nil;
}
static id<MTLCommandBuffer> encode(Uniforms u,id<MTLTexture> tex,id<CAMetalDrawable> surface){
    if(!tex||!pipeline)return nil;
#ifdef YAP_SCOPE_STAMP
    YAP_SCOPE_STAMP(u.marks);
#endif
    u.size[0]=tex.width;u.size[1]=tex.height;u.scale=tex.width/w;
    auto pass=[MTLRenderPassDescriptor renderPassDescriptor];
    pass.colorAttachments[0].texture=tex;
    pass.colorAttachments[0].loadAction=MTLLoadActionDontCare;
    pass.colorAttachments[0].storeAction=MTLStoreActionStore;
    auto cmd=[queue commandBuffer];
    auto enc=[cmd renderCommandEncoderWithDescriptor:pass];
    [enc setRenderPipelineState:pipeline];
    [enc setFragmentBytes:&u length:sizeof(u) atIndex:0];
    [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    [enc endEncoding];
    if(surface)[cmd presentDrawable:surface];
    [cmd commit];
    return cmd;
}
static NSBitmapImageRep* image(Uniforms u){
    if(!prepare())return nil;
    auto desc=[MTLTextureDescriptor texture2DDescriptorWithPixelFormat:MTLPixelFormatBGRA8Unorm width:w*2 height:h*2 mipmapped:NO];
    desc.storageMode=MTLStorageModeShared;desc.usage=MTLTextureUsageRenderTarget;
    auto tex=[gpu newTextureWithDescriptor:desc];
    auto cmd=encode(u,tex,nil);
    [cmd waitUntilCompleted];
    if(cmd.status!=MTLCommandBufferStatusCompleted)return nil;
    auto rep=[[NSBitmapImageRep alloc]initWithBitmapDataPlanes:nil pixelsWide:w*2 pixelsHigh:h*2 bitsPerSample:8 samplesPerPixel:4 hasAlpha:YES isPlanar:NO colorSpaceName:NSDeviceRGBColorSpace bytesPerRow:w*8 bitsPerPixel:32];
    [tex getBytes:rep.bitmapData bytesPerRow:w*8 fromRegion:MTLRegionMake2D(0,0,w*2,h*2) mipmapLevel:0];
    for(int i=0;i<w*h*4;i++)std::swap(rep.bitmapData[4*i],rep.bitmapData[4*i+2]);
    return rep;
}
static NSBitmapImageRep* frame(const Tape &t,bool live){
    Motion m;
    m.update(t,0,false);
    return image(m.at(0,t.seconds(),live,NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion));
}
}
