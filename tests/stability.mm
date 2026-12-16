#include "parakeet.hpp"
#include <fstream>
#include <random>
static bool sameLevels(MLMultiArray *a,const std::vector<float>& levels){
    const auto *raw=levels.data();
    auto stride=a.strides[1].integerValue;
    if(stride<673||stride>1000000||a.strides[2].integerValue!=1)return false;
    __block bool good=false;
    [a getBytesWithHandler:^(const void *bytes,NSInteger size){
        if(size/4<127*stride+673)return;
        for(int i=0;i<128;i++)
            if(memcmp(static_cast<const float*>(bytes)+i*stride,raw+673*i,673*sizeof(float)))return;
        good=true;
    }];
    return good;
}
static bool spectra(){
    constexpr int stride=673;
    static_assert(sizeof(rnnt::LogMel)*yap::spectrumRows<=340*1024);
    auto shape=@[@1,@128,@(stride)];
    rnnt::Spectra cached,direct;
    auto x=rnnt::tensor(shape),y=rnnt::tensor(shape);
    if(!x||!y)return false;
    std::mt19937 noise(39712);
    unsigned matches=0,rejected=0;
    for(unsigned t=0;t<4;++t)@autoreleasepool{
        std::vector<rnnt::LogMel> bank(yap::spectrumRows);
        std::vector<float> pcm;
        unsigned base=0;
        for(unsigned i=0;i<108;++i)@autoreleasepool{
            unsigned add=i%6==2?1:i%7==3?8960:3200+noise()%6433;
            for(unsigned j=0;j<add;++j)pcm.push_back((int(noise()%6001)-3000)/(t&1?9000000.f:40000.f));
            auto end=base+unsigned(pcm.size());
            auto g=yap::clips(base,unsigned(pcm.size()),end);
            if(!g.valid)return false;
            auto clip=std::span<const float>(pcm).subspan(g.offset,g.length);
            if(!direct.compute(clip,stride,x)||!cached.compute(clip,stride,y,bank,g.first))return false;
            auto same=[&]{
                size_t bytes=128*stride*sizeof(float);
                return direct.features.size()==stride*128&&cached.features.size()==stride*128&&
                        !memcmp(direct.features.data(),cached.features.data(),bytes)&&
                        sameLevels(x,direct.features)&&sameLevels(y,direct.features);
            };
            if(!same())return false;
            ++matches;
            if(i==8||i==87){
                auto key=yap::spectrumHop(g.first,g.length/160,2);
                if(!key)return false;
                auto& row=bank[key%yap::spectrumRows];
                if(row.hop!=key)return false;
                row.levels[40]+=8;
                if(!cached.compute(clip,stride,y,bank,g.first)||same())return false;
                ++rejected;
                row.hop=key+yap::spectrumRows;
                if(!cached.compute(clip,stride,y,bank,g.first)||!same())return false;
            }
            if(g.offset){
                pcm.erase(pcm.begin(),pcm.begin()+g.offset);
                base+=g.offset;
            }
        }
    }
    printf("spectrum windows=%u corrupted=%u bytes=%zu\n",matches,rejected,sizeof(rnnt::LogMel)*yap::spectrumRows);
    return matches==432&&rejected==8;
}
static bool identical(rnnt::Array a,rnnt::Array b){
    if(!a||!b||a.dataType!=MLMultiArrayDataTypeFloat32||a.dataType!=b.dataType||
       ![a.shape isEqualToArray:b.shape]||![a.strides isEqualToArray:b.strides])return false;
    if(a==b)return true;
    NSInteger n=1;
    for(int i=int(a.shape.count)-1;i>=0;--i){
        NSInteger width=a.shape[i].integerValue;
        if(width<=0||width>1280||n>1280/width||(width>1&&a.strides[i].integerValue!=n))return false;
        n*=width;
    }
    if(n!=640&&n!=1280)return false;
    __block bool same=false;
    [a getBytesWithHandler:^(const void *x,NSInteger first){
        [b getBytesWithHandler:^(const void *y,NSInteger second){
            same=first>=4*n&&second>=4*n&&!memcmp(x,y,4*n);
        }];
    }];
    return same;
}
static bool recurrence(rnnt::Models& m){
    using P=rnnt::Models::Prediction;
    auto same=[](const P& a,const P& b){
        return identical(a.h,b.h)&&identical(a.c,b.c)&&identical(a.next,b.next);
    };
    rnnt::Models::Records past;
    P state;
    if(m.advance(state,-1,past)||m.advance(state,1025,past))return false;
    unsigned matched=0,corrupt=0;
    for(int i=0;i<=32;++i)@autoreleasepool{
        int token=i?(i*197)%1024:1024;
        auto ref=state,one=state,two=state;
        if(!m.direct(ref,token)||!m.advance(one,token,past)||!same(ref,one))return false;
        if(!m.advance(two,token,past)||one.next!=two.next||one.h!=two.h||one.c!=two.c)return false;
        ++matched;
        auto index=i%8;
        auto& entry=past.rows[index];
        if(entry.value!=one.next)return false;
        auto save=entry;
        if(i){
            auto other=state;
            if(!m.advance(other,token^41,past)||same(other,ref))return false;
            auto again=state;
            if(!m.advance(again,token,past)||!same(ref,again))return false;
            ++matched;
            for(int alternative=0;alternative<2;++alternative){
                entry=save;
                auto altered=state;
                if(alternative)altered.h=other.h;
                else altered.c=other.c;
                auto expected=altered;
                if(!m.direct(expected,token)||same(ref,expected)||!m.advance(altered,token,past)||!same(expected,altered))return false;
                ++matched;
            }
            entry=save;
            entry.value=other.next;
            auto damaged=state;
            if(!m.advance(damaged,token,past)||same(ref,damaged))return false;
            ++corrupt;
            entry=save;
        }
        state=one;
        state.symbols=i;
    }
    printf("prediction matches=%u corrupt=%u\n",matched,corrupt);
    return matched==129&&corrupt==32;
}
int main(int argc,const char **argv){
 @autoreleasepool{
    if(!spectra())return 6;
    if(argc==2&&!strcmp(argv[1],"--spectra"))return 0;
    if(argc!=13)return 1;
    auto spoken=[](std::string s){
        while(!s.empty()&&std::strchr(".,!? ",s.back()))s.pop_back();
        return s;
    };
    rnnt::Models models;
    if(!models.open())return 2;
    if(!recurrence(models))return 7;
    int total=0,back=0,cycles=0,held=0;
    for(int i=1;i<argc;i++)@autoreleasepool{
        std::ifstream f(argv[i],std::ios::binary|std::ios::ate);
        int n=int(f.tellg())/4;if(n<=1000||n>160000)return 3;
        std::vector<float> pcm(n+16000*4);
        f.seekg(0);if(!f.read((char*)pcm.data(),4*n))return 3;
        rnnt::Stream s(models);std::string preview,old,prev;
        int gone=0,flash=0,retract=0,first=0;
        for(size_t k=0;k+640<=pcm.size();k+=640)@autoreleasepool{
            if(!s.write(std::span<const float>(pcm).subspan(k,640),false,preview))return 4;
            if(!preview.starts_with(s.state.words))++gone;
            if(preview.empty()){if(first)++retract;continue;}
            if(!first)first=(k+640)/16;
            if(preview==old)continue;
            if(preview.size()<old.size()&&old.starts_with(preview))++retract;
            if(!prev.empty()&&preview==prev)++flash;
            prev=old;old=preview;
        }
        if(!s.write({},true,preview))return 5;
        printf("case=%d first=%d violations=%d shrink=%d repeat=%d\n",i,first,gone,retract,flash);
        total+=gone;back+=retract;cycles+=flash;
        held+=first&&preview==s.state.words&&!spoken(old).empty()&&spoken(old)==spoken(s.state.words);
        models.clear();
    }
    printf("%d cases violations=%d shrink=%d repeat=%d match=%d\n",argc-1,total,back,cycles,held);
    return total||back||cycles||held!=argc-1;
 }
}
