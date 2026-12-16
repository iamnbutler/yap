#include "parakeet.hpp"
#include <fstream>
int main(int argc,const char **argv){
 @autoreleasepool{
    if(argc!=13)return 1;
    auto spoken=[](std::string s){
        while(!s.empty()&&std::strchr(".,!? ",s.back()))s.pop_back();
        return s;
    };
    rnnt::Models models;
    if(!models.open())return 2;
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
