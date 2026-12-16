#include <voice.hpp>
#include "parakeet.hpp"
#include <cstdio>
#include <fstream>
#include <random>
using namespace yap;
static auto words(const string& s){return voice::tokens(s);}
static int distanceWords(const string& expected,const string& actual){return int(voice::errors(words(expected),words(actual)));}
int main(int argc,const char **argv){
    @autoreleasepool{
        if(argc!=2)return 1;
        rnnt::Models models;
        if(!models.open())return 2;
        string dir=argv[1];
        std::mt19937 rng(714883);
        std::normal_distribution<float> white;
        auto gain=[](int db){return std::pow(10.f,db*.05f);};
        bool pass=true;
        for(unsigned kind=0;kind<4;++kind){
            std::ifstream lines(dir+"/lines");
            string ref;
            int count=0,miss=0,cut=0,early=0,errors=0,total=0,first=0,exact=0;
            int snr=kind==0?24:kind==1?15:kind==2?10:6;
            int db=kind==0?-32:kind==1?-58:kind==2?-66:-62;
            while(getline(lines,ref))@autoreleasepool{
                std::ifstream f(dir+"/"+std::to_string(count)+".pcm",std::ios::binary|std::ios::ate);
                int n=int(f.tellg())/4;if(n<2000||n>=160000)return 3;
                std::vector<float> dry(n);
                f.seekg(0);if(!f.read((char*)dry.data(),4*n))return 4;
                float peak=0;for(auto x:dry)peak=std::max(peak,std::abs(x));
                int lo=0,hi=n;
                while(lo<n&&std::abs(dry[lo])<peak*.035f)++lo;
                while(hi>lo&&std::abs(dry[hi-1])<peak*.035f)--hi;
                if(hi-lo<640)return 5;
                lo=std::max(0,lo-60);hi=std::min(n,hi+120);
                double energy=0;for(int i=lo;i<hi;i++)energy+=dry[i]*dry[i];
                float scale=gain(db)/std::sqrt(energy/(hi-lo));
                int gap=(count%4==0?0:count%4==1?480:count%4==2?1712:4288);
                std::vector<float> pre(13200+int(rng()%160)),clip(gap+hi-lo+3520);
                float r=0,phi=float(rng()%9000);
                auto background=[&](){
                    r=r*.958f+.287f*white(rng);phi+=.0314f;
                    return r*.66f+.65f*white(rng)+.30f*std::sin(phi);
                };
                for(auto& x:pre)x=gain(-25)*background();
                for(auto& x:clip)x=gain(db-snr)*background();
                for(int i=lo;i<hi;++i)clip[i-lo+gap]+=dry[i]*scale;
                Tape t;t.reset(16000);t.feed(pre,[](auto,bool){});t.key();
                std::vector<float> kept;
                int onset=-1;
                for(size_t i=0;i<clip.size();i+=353){
                    t.feed(std::span(clip).subspan(i,std::min<size_t>(353,clip.size()-i)),[&](auto s,bool start){
                        if(start)onset=int(t.frames-pre.size());
                        kept.insert(kept.end(),s.begin(),s.end());
                    });
                }
                if(kept.size()>clip.size()||!std::equal(kept.rbegin(),kept.rend(),clip.rbegin()))return 6;
                if(onset<0)++miss;
                else{
                    if(onset<gap)++early;
                    if(clip.size()-kept.size()>size_t(gap+320))++cut;
                }
                string out;
                if(!kept.empty()){
                    rnnt::Stream stream(models);
                    for(size_t i=0;i<kept.size();i+=640){
                        if(!stream.write(std::span(kept).subspan(i,std::min<size_t>(640,kept.size()-i)),false,out))return 7;
                    }
                    if(!stream.write({},true,out))return 8;
                    out=stream.text();models.clear();
                }
                auto a=words(ref),b=words(out);
                total+=a.size();errors+=distanceWords(ref,out);first+=!b.empty()&&a.front()==b.front();exact+=a==b;
                count++;
            }
            if(count!=24||total==0)return 9;
            printf("db=%d snr=%d n=%d missed=%d early=%d cut=%d words=%d errors=%d first=%d exact=%d\n",db,snr,count,miss,early,cut,total,errors,first,exact);fflush(stdout);
            pass&=!early&&!cut&&!miss&&first>=22&&errors*10<=total;
        }
        return pass?0:10;
    }
}
