#pragma once
#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif
void yap_result(uint64_t token, int32_t slot, const char * _Nonnull stable, const char * _Nonnull tail, int32_t status);
void yap_installed(bool ok);
#ifdef __cplusplus
}
#endif
#ifdef __OBJC__
#import <AVFoundation/AVFoundation.h>
static inline bool yap_convert(AVAudioConverter * _Nonnull converter,const float * _Nullable samples,uint32_t n,
                              bool (^ _Nonnull accept)(AVAudioPCMBuffer * _Nonnull,bool)) {
    AVAudioFormat *src=converter.inputFormat,*dst=converter.outputFormat;
    if(!src||!dst||src.channelCount!=1||!(src.sampleRate>0)||!(dst.sampleRate>0)||(n&&!samples))return false;
    double size=ceil(n*dst.sampleRate/src.sampleRate);
    if(!(size>=0&&size<=UINT32_MAX-512))return false;
    AVAudioFrameCount cap=(AVAudioFrameCount)size+512;
    AVAudioPCMBuffer *in=n?[[AVAudioPCMBuffer alloc]initWithPCMFormat:src frameCapacity:MIN(n,4096u)]:nil;
    if(n&&!in.floatChannelData)return false;
    __block uint32_t offset=0;
    __block bool invalid=false;
    AVAudioPCMBuffer *tail=nil;
    for(unsigned round=0;round<32;++round){
        AVAudioPCMBuffer *out=[[AVAudioPCMBuffer alloc]initWithPCMFormat:dst frameCapacity:cap];
        if(!out)return false;
        NSError *err=nil;
        AVAudioConverterOutputStatus status=[converter convertToBuffer:out error:&err withInputFromBlock:^AVAudioBuffer *(AVAudioPacketCount request,AVAudioConverterInputStatus *flag){
            if(offset==n){
                *flag=n?AVAudioConverterInputStatus_NoDataNow:AVAudioConverterInputStatus_EndOfStream;
                return nil;
            }
            AVAudioFrameCount count=MIN(MIN(request,in.frameCapacity),n-offset);
            if(!count){invalid=true;*flag=AVAudioConverterInputStatus_NoDataNow;return nil;}
            in.frameLength=count;
            memcpy(in.floatChannelData[0],samples+offset,count*sizeof(float));offset+=count;
            *flag=AVAudioConverterInputStatus_HaveData;
            return in;
        }];
        if(err||invalid||status==AVAudioConverterOutputStatus_Error)return false;
        if(out.frameLength){
            if(n){if(!accept(out,false))return false;}
            else{
                if(tail&&!accept(tail,false))return false;
                tail=out;
            }
        }
        if(status==AVAudioConverterOutputStatus_EndOfStream)return !n&&accept(tail?:out,true);
        if(status==AVAudioConverterOutputStatus_InputRanDry)return n&&offset==n;
        if(status!=AVAudioConverterOutputStatus_HaveData||!out.frameLength)return false;
    }
    return false;
}
#endif
