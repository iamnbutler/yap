#pragma once
#import <CoreML/CoreML.h>
#import <Accelerate/Accelerate.h>
#include <algorithm>
#include <array>
#include <vector>
#include <cstring>
#include <string>
#include <cmath>
#include <span>
#include <memory>
#include <cstdint>
#include "limits.hpp"
namespace rnnt {
using std::string;
using Array=MLMultiArray *;
using Input=id<MLFeatureProvider>;
static Array tensor(NSArray<NSNumber *> *dims, MLMultiArrayDataType type=MLMultiArrayDataTypeFloat32){
    return [[MLMultiArray alloc] initWithShape:dims dataType:type error:nil];
}
static Input predict(MLModel *model,NSDictionary *args){
    auto data=[[MLDictionaryFeatureProvider alloc]initWithDictionary:args error:nil];
    return data?[model predictionFromFeatures:data error:nil]:nil;
}
static Array get(Input result,NSString *name){return [result featureValueForName:name].multiArrayValue;}
static bool shaped(Array a,NSArray<NSNumber *> *shape){
    return a&&a.dataType==MLMultiArrayDataTypeFloat32&&[a.shape isEqualToArray:shape];
}
static Array scalar(int value,bool two=false){
    Array n=tensor(two?@[@1,@1]:@[@1],MLMultiArrayDataTypeInt32);
    if(n)n[0]=@(value);
    return n;
}
static Array zeros(){
    auto z=tensor(@[@2,@1,@640]);
    [z getMutableBytesWithHandler:^(void *raw,NSInteger n,NSArray *){memset(raw,0,n);}];
    return z;
}
struct LogMel {
    unsigned hop=0;
    float levels[128];
};
struct Spectra {
    struct Band{
        float weights[32]{};
        int start=-1,n=0;
    };
    std::array<Band,128> filters;
    float hann[400];
    vDSP_DFT_Setup fft;
    Spectra(){
        fft=vDSP_DFT_zop_CreateSetup(nullptr,512,vDSP_DFT_FORWARD);
        for(int i=0;i<400;i++)hann[i]=.5f-.5f*cosf(2*float(M_PI)*i/399);
        auto corner=[](int i){
            float step=logf(6.4f)/27;
            float m=(15+logf(8)/step)*i/129;
            return m<=15?m*(200.f/3.f):1000.f*expf((m-15)*step);
        };
        for(int b=0;b<128;b++){
            auto &band=filters[b];
            float lo=corner(b),mid=corner(b+1),hi=corner(b+2);
            for(int k=0;k<257;k++){
                float hz=k*31.25f;
                float weight=std::min((hz-lo)/(mid-lo),(hi-hz)/(hi-mid));
                if(weight>0&&band.n<32){
                    if(band.start<0)band.start=k;
                    band.weights[band.n++]=weight*2.f/(hi-lo);
                }
            }
        }
    }
    ~Spectra(){if(fft)vDSP_DFT_DestroySetup(fft);}
    std::vector<float> features,filtered;
    bool compute(std::span<const float> pcm,int pitch,Array mel,std::span<LogMel> cache={},unsigned first=0){
        int n=int(pcm.size()),frames=n/160;
        if(!fft||frames<2||frames>=pitch||!shaped(mel,@[@1,@128,@(pitch)]))return false;
        features.resize(128*pitch);
        filtered.resize(n+400);
        std::fill(filtered.begin(),filtered.end(),0);
        filtered[200]=pcm[0];
        float pre=-.97f;
        vDSP_vsma(pcm.data(),1,&pre,pcm.data()+1,1,filtered.data()+201,1,n-1);
        filtered[200+n]=pre*pcm[n-1];
        float frame[512]{},zero[512]{},re[512],im[512],power[257];
        for(int f=0;f<frames;f++){
            auto key=cache.size()==yap::spectrumRows?yap::spectrumHop(first,frames,f):0;
            auto row=key?&cache[key%yap::spectrumRows]:nullptr;
            if(row&&row->hop==key){
                for(int i=0;i<128;++i)features[i*pitch+f]=row->levels[i];
                continue;
            }
            vDSP_vmul(filtered.data()+160*f,1,hann,1,frame+56,1,400);
            vDSP_DFT_Execute(fft,frame,zero,re,im);
            for(int j=0;j<257;j++)power[j]=re[j]*re[j]+im[j]*im[j];
            for(int i=0;i<128;i++){
                auto &b=filters[i];
                float s=0;
                for(int k=0;k<b.n;k++)s+=power[b.start+k]*b.weights[k];
                features[i*pitch+f]=logf(s+0x1p-24f);
                if(row)row->levels[i]=features[i*pitch+f];
            }
            if(row)row->hop=key;
        }
        for(int i=0;i<128;i++){
            float* row=features.data()+i*pitch;
            float sum=0,variance=0;
            for(int f=0;f<frames;f++)sum+=row[f];
            float mean=sum/frames;
            for(int f=0;f<frames;f++){row[f]-=mean;variance+=row[f]*row[f];}
            float div=sqrtf(variance/(frames-1))+1e-5f;
            for(int f=0;f<frames;f++)row[f]/=div;
            std::fill(row+frames,row+pitch,0.f);
        }
        __block bool ok=false;
        auto src=features.data();
        [mel getMutableBytesWithHandler:^(void *raw,NSInteger bytes,NSArray<NSNumber*> *steps){
            if(steps.count!=3||steps[2].integerValue!=1)return;
            auto stride=steps[1].integerValue;
            if(stride<pitch||stride>bytes/(127*4)||bytes/4<127*stride+pitch)return;
            for(int i=0;i<128;i++)memcpy(static_cast<float*>(raw)+i*stride,src+i*pitch,sizeof(float)*pitch);
            ok=true;
        }];
        return ok;
    }
};
static NSURL *directory(NSURL *home=NSFileManager.defaultManager.homeDirectoryForCurrentUser){
    auto fm=NSFileManager.defaultManager;
    auto base=[home URLByAppendingPathComponent:@"Library/Application Support" isDirectory:YES];
    auto local=[base URLByAppendingPathComponent:@"com.iamnbutler.yap/Models/parakeet-unified-en-0.6b" isDirectory:YES];
    if([fm fileExistsAtPath:local.path])return local;
    return [base URLByAppendingPathComponent:@"FluidAudio/Models/parakeet-unified-en-0.6b" isDirectory:YES];
}
struct Models {
    MLModel *encoder=nil,*predictor=nil,*joint=nil;
    std::array<string,1024> pieces;
    int stride=7,pitch=673;
    std::unique_ptr<Spectra> spectral;
    bool open(NSURL *folder=directory()){
        constexpr int k=7;
        stride=k;pitch=(70+2*k)*8+1;
        auto json=[NSData dataWithContentsOfURL:[folder URLByAppendingPathComponent:@"vocab.json"]];
        if(!json||json.length>131072)return false;
        id table=[NSJSONSerialization JSONObjectWithData:json options:0 error:nil];
        if(![table isKindOfClass:NSDictionary.class])return false;
        for(int i=0;i<1024;i++){
            NSString *piece=table[[@(i) stringValue]];
            if(![piece isKindOfClass:NSString.class]||piece.length>128)return false;
            pieces[i]=[piece stringByReplacingOccurrencesOfString:@"▁" withString:@" "].UTF8String;
        }
        auto load=[&](NSString *name,bool neural){
            MLModelConfiguration *cfg=[MLModelConfiguration new];
            cfg.computeUnits=neural?MLComputeUnitsCPUAndNeuralEngine:MLComputeUnitsCPUOnly;
            auto url=[folder URLByAppendingPathComponent:[name stringByAppendingString:@".mlmodelc"]];
            return [MLModel modelWithContentsOfURL:url configuration:cfg error:nil];
        };
        encoder=load([NSString stringWithFormat:@"parakeet_unified_encoder_streaming_70_%d_%d_int8",k,k],true);
        predictor=load(@"parakeet_unified_decoder",false);
        joint=load(@"parakeet_unified_joint_decision_single_step",false);
        spectral=std::make_unique<Spectra>();
        return encoder&&predictor&&joint&&spectral->fft;
    }
    struct Prediction {
        Array next=nil,h=nil,c=nil;
        string words;
        float confidence=0;
        int symbols=0;
    };
    void clear(){
        if(spectral){
            std::fill(spectral->features.begin(),spectral->features.end(),0);
            std::fill(spectral->filtered.begin(),spectral->filtered.end(),0);
        }
        std::fill(latent.begin(),latent.end(),0);
        mel=slice=nil;
    }
    struct Records {
        struct Entry{
            Array h=nil,c=nil,hidden=nil,carry=nil,value=nil;
            unsigned what=1025;
        };
        Entry rows[8];
    };
    bool advance(Prediction& p,int symbol,Records& past){
        if(symbol<0||symbol>1024||p.symbols<0)return false;
        auto &e=past.rows[yap::predictorIndex(p.symbols,symbol)];
        if(yap::predictorHit(e.what,symbol,e.h==p.h,e.c==p.c)){
            p.h=e.hidden;p.c=e.carry;p.next=e.value;
            return true;
        }
        auto previousH=p.h,previousC=p.c;
        if(!direct(p,symbol))return false;
        e={previousH,previousC,p.h,p.c,p.next,unsigned(symbol)};
        return true;
    }
    bool direct(Prediction& p,int symbol){
        auto target=scalar(symbol,true),length=scalar(1);
        if(!p.h)p.h=zeros();
        if(!p.c)p.c=zeros();
        if(!p.h||!p.c||!target||!length)return false;
        auto o=predict(predictor,@{@"targets":target,@"target_length":length,@"h_in":p.h,@"c_in":p.c});
        p.h=get(o,@"h_out");p.c=get(o,@"c_out");p.next=get(o,@"decoder");
        return shaped(p.h,@[@2,@1,@640])&&shaped(p.c,@[@2,@1,@640])&&shaped(p.next,@[@1,@640,@1]);
    }
    Array mel=nil,slice=nil;
    std::vector<float> latent;
    int encode(std::span<const float> pcm,std::span<LogMel> cache={},unsigned first=0){
        if(!mel)mel=tensor(@[@1,@128,@(pitch)]);
        if(!spectral->compute(pcm,pitch,mel,cache,first))return -1;
        auto count=scalar(int(pcm.size()/160));
        if(!count)return -1;
        auto output=predict(encoder,@{@"mel":mel,@"mel_length":count});
        auto h=get(output,@"encoder");
        auto length=get(output,@"encoder_length");
        if(!length||!shaped(h,@[@1,@1024,@(1+(pitch-1)/8)]))return -1;
        int n=[length[0] intValue];
        if(n<0||n>1+(pitch-1)/8)return -1;
        auto strides=h.strides;
        auto a=strides[1].integerValue,b=strides[2].integerValue;
        latent.resize(n*1024);
        auto out=latent.data();
        __block bool ok=false;
        [h getBytesWithHandler:^(const void *bytes,NSInteger size){
            if(a<=0||b<=0||a>1000000||b>1000000||size/4<=1023*a+(n-1)*b)return;
            const auto v=static_cast<const float*>(bytes);
            for(int t=0;t<n;t++)for(int i=0;i<1024;i++)out[t*1024+i]=v[i*a+t*b];
            ok=true;
        }];
        return ok?n:-1;
    }
    bool decode(Prediction& p,int begin,int end,Records& past){
        if(begin<0||end<begin||end*1024>int(latent.size()))return false;
        if(!p.next&&!advance(p,1024,past))return false;
        if(!slice)slice=tensor(@[@1,@1024,@1]);
        if(!slice)return false;
        for(int t=begin;t<end;++t)@autoreleasepool{
            auto src=latent.data()+1024*t;
            __block bool copied=false;
            [slice getMutableBytesWithHandler:^(void* raw,NSInteger size,NSArray<NSNumber*>* steps){
                if(size<4096||steps.count!=3||steps[1].integerValue!=1)return;
                memcpy(raw,src,4096);copied=true;
            }];
            if(!copied)return false;
            for(int k=0;k<10;++k){
                auto o=predict(joint,@{@"encoder_step":slice,@"decoder_step":p.next});
                auto token=get(o,@"token_id");
                if(!token)return false;
                int next=[token[0] intValue];
                if(next==1024)break;
                if(next<0||next>=1024||!advance(p,next,past))return false;
                auto score=get(o,@"token_prob");
                p.confidence+=[score[0] floatValue];
                ++p.symbols;
                if(next)p.words+=pieces[next];
            }
        }
        return true;
    }
};
struct Stream {
    Models& models;
    std::vector<LogMel> cache;
    std::vector<float> pcm;
    Models::Prediction state;
    Models::Records past;
    int base=0,consumed=0,decoded=0;
    string prior;
    int nextPreview=0;
    static constexpr int peek=5120;
    explicit Stream(Models& m):models(m){pcm.reserve(112000);}
    string text()const{return state.words.starts_with(' ')?state.words.substr(1):state.words;}
    struct Intro{
        string head,after;
        Intro(const string& line){
            size_t i=0;
            auto consume=[&](string& word){
                while(i<line.size()&&line[i]==' ')++i;
                while(i<line.size()){
                    char c=line[i];
                    if(c>='A'&&c<='Z')c+='a'-'A';
                    if(c>='a'&&c<='z')word+=c;
                    else if(c!='\''){
                        if(c==' '||c=='.'||c==','||c=='!'||c=='?')break;
                        word.clear();return;
                    }
                    ++i;
                }
            };
            consume(head);
            if(!head.empty())consume(after);
        }
    };
    void opening(Models::Prediction& trial,const string& seen,int end,int original){
        if(seen.empty())return;
        Intro early(seen),primary(trial.words);
        if(early.head.empty()||primary.head.empty()||early.head==primary.head)return;
        constexpr int lead=yap::leadSamples;
        std::vector<float> samples(lead);
        samples.insert(samples.end(),pcm.begin(),pcm.begin()+end);
        int n=models.encode(samples);
        auto range=yap::decodeWindow(0,0,unsigned(n),false,false);
        if(!range.valid)return;
        Models::Prediction next;
        if(!models.decode(next,0,range.stop,past))return;
        auto candidate=next;
        if(!models.decode(candidate,range.stop,n,past))return;
        Intro shifted(candidate.words);
        if(!yap::useLead(!primary.head.empty(),!early.head.empty(),primary.head!=early.head,
            shifted.head==early.head,!shifted.after.empty(),shifted.after==primary.head,shifted.after==primary.after,
            unsigned(original),unsigned(n)))return;
        pcm.insert(pcm.begin(),lead,0);
        state=std::move(next);trial=std::move(candidate);
        consumed+=lead;decoded=range.next;nextPreview+=lead;
    }
    bool window(int end,bool final,bool early,string &preview){
        auto area=yap::clips(base,unsigned(pcm.size()),end);
        if(!area.valid)return false;
        auto clip=std::span<const float>(pcm).subspan(area.offset,area.length);
        if(cache.empty()&&yap::openSpectra(consumed,end,final))cache.resize(yap::spectrumRows);
        int n=models.encode(clip,cache,area.first);
        auto range=yap::decodeWindow(area.first,decoded,unsigned(n),final,early);
        if(!range.valid)return false;
        if(!early){
            if(!models.decode(state,range.start,range.stop,past))return false;
            decoded=range.next;consumed=end;
            if(area.offset){
                pcm.erase(pcm.begin(),pcm.begin()+area.offset);
                base+=area.offset;
            }
            nextPreview=end+3200;
        }
        auto trial=state;
        size_t k=0;
        bool aligned=preview.starts_with(state.words);
        if(!final){
            if(!models.decode(trial,early?range.start:range.stop,n,past))return false;
            if(yap::tryLead(base,unsigned(pcm.size()),end,final,early)){
                opening(trial,preview,end,n);
                aligned=preview.starts_with(state.words);
            }
            auto& text=trial.words;
            auto endWord=text.find_last_of(' ');
            if(endWord!=string::npos&&trial.symbols>1&&trial.confidence>.62f*trial.symbols){
                size_t common=std::mismatch(prior.begin(),prior.end(),text.begin(),text.end()).second-text.begin();
                auto next=text.find(' ',std::max(common,state.words.size())+1);
                k=std::min(endWord,next);
                if(aligned&&preview.size()>state.words.size()&&!text.starts_with(preview))k=0;
            }
            prior=std::move(text);
        }
        switch(yap::previewChoice(state.words.size(),preview.size(),k,aligned,final)){
            case yap::FixedWords:preview=state.words;break;
            case yap::KeepWords:break;
            case yap::LongerDraft:preview.assign(prior,0,k);break;
        }
        return true;
    }
    bool write(std::span<const float> data,bool final,string& preview){
        if(data.size()>16000||pcm.size()+data.size()>150000||base>16000*610)return false;
        pcm.insert(pcm.end(),data.begin(),data.end());
        int total=base+int(pcm.size());
        int step=models.stride*1280;
        for(;;){
            int end=consumed?consumed+step:2*step;
            if(end>total)break;
            if(!window(end,final&&end==total,false,preview))return false;
            if(final&&end==total)return true;
            total=base+int(pcm.size());
        }
        if(final&&total>=320)return window(total,true,false,preview);
        if(!final&&total>=std::max(peek,nextPreview)){
            nextPreview=total+(consumed?3200:1920);
            return window(total,false,true,preview);
        }
        return true;
    }
};
}
