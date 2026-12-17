#pragma once
#include "gate.hpp"
#include "dictionary.hpp"
#include "limits.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <bit>
#include <cstdint>
#include <deque>
#include <string>
#include <vector>
#include <span>
#include <string_view>
#include <utility>

namespace yap {
using std::string;
using std::string_view;
inline bool space(char c) {return c==' '||c=='\n'||c=='\t'||c=='\r';}
inline bool in(char c,string_view set){return set.find(c)!=string_view::npos;}
inline string strip(string_view a){
    while(!a.empty() && space(a.front())) a.remove_prefix(1);
    while(!a.empty() && space(a.back())) a.remove_suffix(1);
    return string(a);
}
inline char lower(char c){return c>='A'&&c<='Z'?char(c+32):c;}
inline string spoken(string_view x){
    string r,prev;
    Quotes spans(x);
    auto next=spans.regions.begin();
    for(size_t i=0,j;i<x.size();i=j){
        j=i+1;
        if(space(x[i]))continue;
        bool quoted=false;
        j=i;
        while(j<x.size()&&!space(x[j])){
            if(next!=spans.regions.end()&&next->first==j){
                j=next->second;++next;quoted=true;
            }else ++j;
        }
        auto w=x.substr(i,j-i);
        string key;
        if(!quoted){
            auto stem=w.substr(0,w.find_first_of(",.!?"));
            if(stem.size()<=6&&w.find_first_not_of(",.!?",stem.size())==w.npos)
                for(char c:stem)key+=lower(c);
        }
        bool filler=key=="um"||key=="umm"||key=="uh"||key=="uhh"||key=="erm";
        bool repeated=key==prev&&(key=="the"||key=="i"||key=="a"||key=="we"||key=="please");
        switch(wordAction(quoted,filler,repeated,r.empty()?0:r.back(),w.back())){
            case Retain:break;
            case Omit:continue;
            case RemoveComma:r.pop_back();continue;
            case MoveStop:
                if(r.back()==',')r.pop_back();
                r+=w.back();continue;
        }
        prev=key;
        if(!r.empty()&&!in(w.front(),".,?!:;)"))r+=' ';
        r+=w;
    }
    return r;
}
inline bool possibleSigns(string_view raw,string_view hint){
    bool plus=hint.find('+')!=hint.npos||hint.find("plus")!=hint.npos||hint.find("Plus")!=hint.npos;
    if(!plus&&raw.find("??")==raw.npos)return false;
    auto text=spoken(raw);
    if(plus&&standardDictionary().format(text,hint).find("C++")!=string::npos)return false;
    auto w=symbolWords(text);
    if(w.size()<3)return false;
    Quotes quote(text);
    for(size_t i=0;i<w.size();++i){
        auto &v=w[i];
        if(v.key!="c"||text[v.start]!='C'||quote.contains(v.start,v.end))continue;
        size_t end=v.end;
        if(text.compare(end,2,"??")==0)end+=2;
        else if(!plus)continue;
        if(!spokenSpan(text,v.start,end)||!contextOK(w,i,i,"cplusplus"))continue;
        if(i+1<w.size()&&(w[i+1].key=="plus"||w[i+1].key=="sharp"))continue;
        if(i&&w[i-1].key=="letter")continue;
        return true;
    }
    return false;
}
struct Run {
    bool typed=false, final=false;
    string literal, stable, tail, follow, support;
    bool complete=false;
    uint64_t version=0;
    uint64_t position=0;
    string value(bool clean) const {
        switch(choose(typed,clean)){
        case 0: return literal;
        case 2: return spoken(stable);
        default: return strip(stable+(stable.empty()||tail.empty()?"":" ")+tail);
        }
    }
};
struct Piece { string text; bool typed=false, volatileText=false; };
inline size_t scalarStart(string_view s,size_t offset){
    offset=std::min(s.size(),offset);
    while(offset && offset<s.size() && (static_cast<uint8_t>(s[offset])&192)==128)--offset;
    return offset;
}
struct Revision {
    string before;
    size_t lo,hi;
    string literal;
    static bool contracted(string_view old,string_view current){
        if(current=="cannot"||current=="can't"||current=="can’t")return old=="can";
        if(current=="won't"||current=="won’t")return old=="will";
        if(current=="shan't"||current=="shan’t")return old=="shall";
        if(!current.starts_with(old))return false;
        auto end=current.substr(old.size());
        return end=="n't"||end=="n’t";
    }
    static auto editWords(string_view s){
        auto v=symbolWords(s);
        size_t n=0;
        for(size_t i=0;i<v.size();++i){
            auto& it=v[i];
            if(it.key.ends_with('n')&&i+1<v.size()&&v[i+1].key=="t"&&it.end+1==v[i+1].start&&s[it.end]=='\''){
                it.end=v[i+1].end;
                it.key+="'t";++i;
            }
            if(&v[n]!=&it)v[n]=std::move(it);
            ++n;
        }
        v.resize(n);
        return v;
    }
    std::pair<size_t,size_t> range(string_view now) const {
        if(now==before)return {lo,hi};
        bool grows=now.starts_with(before);
        bool last=hi==before.size();
        if(grows&&(!last||in(now[hi]," \t\r\n.,?!:;)]}\"")))return {lo,hi};
        if(lo<hi&&(!lo||space(before[lo-1]))&&(last||space(before[hi])||in(before[hi],".?!,:;"))&&
           string_view(before).substr(lo,hi-lo).find_first_of(" \r\n\t")==string::npos){
            auto a=editWords(before);
            auto i=std::lower_bound(a.begin(),a.end(),lo,[](auto& x,size_t pos){return x.start<pos;});
            if(i!=a.end()&&i->start==lo&&i->end==hi){
                auto b=editWords(now);
                size_t n=i-a.begin();
                if(n<b.size()){
                    auto target=[&](size_t k){return std::pair{b[k].start,b[k].end};};
                    bool equal=a[n].key==b[n].key;
                    bool same=std::equal(a.begin(),i,b.begin(),[](auto &x,auto &y){return x.key==y.key;});
                    bool anchors=n&&(a[n-1].key==b[n-1].key||a[0].key==b[0].key);
                    unsigned scan=editHorizon(n,b.size(),last,same,equal||contracted(i->key,b[n].key),anchors);
                    if(scan==1)return target(n);
                    if(scan>1){
                        auto split=[](string_view v){
                            for(auto sep:{"or","and","but","nor","instead","rather","vs","versus","by","than","with","without","beside","before","after","between","except","to","for","from","in","when","then","that","as","near"})if(v==sep)return true;
                            return false;
                        };
                        size_t pos=n;
                        for(size_t j=n;j+1<n+scan;++j){
                            auto sep=now.substr(b[j].end,b[j+1].start-b[j].end);
                            if(sep!=" "||split(b[j].key))break;
                            if(guarded(b[j].key)&&!guarded(i->key)){
                                if(j>n&&b[j-1].key!="do"&&b[j-1].key!="please")break;
                                pos=j+1;
                            }
                            if(b[j+1].key==i->key)return target(j+1);
                        }
                        return target(pos);
                    }
                }
            }
        }
        if(grows)return {lo,hi};
        auto limit=std::min(before.size(),now.size());
        size_t prefix=0,suffix=0;
        while(prefix<limit && before[prefix]==now[prefix])++prefix;
        while(suffix<limit-prefix && before[before.size()-1-suffix]==now[now.size()-1-suffix])++suffix;
        if(hi<=prefix)return {lo,hi};
        if(lo>=before.size()-suffix)return {now.size()-(before.size()-lo),now.size()-(before.size()-hi)};
        auto old=string_view(before);
        auto locate=[&](size_t k,bool right){
            if(k<=prefix)return k;
            if(k>before.size()-suffix)return now.size()-(before.size()-k);
            for(size_t n=std::min<size_t>(40,old.size()-k);n>=3;n--){
                auto key=old.substr(k,n);
                auto found=now.find(key);
                if(found!=string::npos && now.find(key,found+1)==string::npos)return found;
            }
            for(size_t n=std::min<size_t>(40,k);n>=3;n--){
                auto key=old.substr(k-n,n);
                auto found=now.find(key);
                if(found!=string::npos && now.find(key,found+1)==string::npos)return found+n;
            }
            size_t a=prefix,b=prefix;
            while(a<k && b<now.size()){
                if(space(old[a])){
                    while(a<k && space(old[a]))++a;
                    while(b<now.size() && space(now[b]))++b;
                }else{
                    auto start=a;
                    while(a<k&&!space(old[a]))++a;
                    if(a==k && k<old.size()&&!space(old[k]))b=std::min(now.size(),b+k-start);
                    else while(b<now.size()&&!space(now[b]))++b;
                }
            }
            if(right && k==before.size() && suffix && old.ends_with(now.substr(now.size()-suffix)))return now.size();
            return b;
        };
        size_t a=scalarStart(now,locate(lo,false)),b=lo==hi?a:scalarStart(now,locate(hi,true));
        return {a,std::max(a,b)};
    }
    bool apply(std::vector<Piece>& p)const {
        string now;for(const auto& v:p)now+=v.text;
        auto [a,b]=range(now);
        size_t negate=0;
        if(hi==before.size()&&lo<hi&&!literal.empty()&&(!lo||space(before[lo-1]))){
            auto old=string_view(before).substr(lo,hi-lo),word=string_view(now).substr(a,b-a);
            if(word.size()>1&&(word.ends_with("'t")||word.ends_with("’t")||word.ends_with("not"))){
                auto x=string(old),y=string(word);
                for(auto &c:x)c=lower(c);
                for(auto &c:y)c=lower(c);
                if(contracted(x,y)){
                    auto typed=editWords(literal);
                    if(!typed.empty()&&std::none_of(typed.begin(),typed.end(),[](auto &w){return guarded(w.key);})){
                        negate=literal.find_last_not_of(".!?,:; \t\r\n")+1;
                    }
                }
            }
            if(b+1==now.size()&&in(literal.back(),".!?")&&in(now[b],".!?"))++b;
        }
        if(!lo && hi==before.size() && literal.empty() && !before.empty()){
            while(b<now.size() && (in(now[b],".,!?")||space(now[b])))++b;
        }
        std::vector<Piece> next;
        auto copy=[&](size_t start,size_t end){
            size_t pos=0;
            for(const auto& v:p){
                auto l=std::max(pos,start),r=std::min(pos+v.text.size(),end);
                if(l<r)next.push_back({v.text.substr(l-pos,r-l),v.typed,v.volatileText});
                pos+=v.text.size();
            }
        };
        copy(0,a);
        if(negate){
            next.push_back({literal.substr(0,negate),true,false});
            next.push_back({" not"});
        }
        if(negate<literal.size())next.push_back({literal.substr(negate),true,false});
        copy(b,now.size());
        p.swap(next);
        return b==now.size();
    }
};
struct Session {
    Gate gate{};
    std::shared_ptr<const Dictionary> dictionary;
    bool useDictionary=true;
    std::vector<Run> runs;
    std::vector<Revision> edits;
    bool incomplete=false;
    int active=-1;
    bool apply(Op op, Token t, bool fresh=true) {
        auto c=step(gate,{t,op,fresh}); gate=c.state; return c.accepted;
    }
    bool start() {
        if(gate.token==~0ULL || !apply(Open,gate.token+1))return false;
        runs.clear(); edits.clear(); incomplete=false; active=-1; return true;
    }
    int voice(uint64_t sample){
        if(active>=0 || !apply(Attach,gate.token))return -1;
        active=int(runs.size());
        runs.emplace_back().position=sample;
        return active;
    }
    int closeVoice(){return std::exchange(active,-1);}
    void edit(string s,uint64_t sample){
        if(gate.phase!=Live||active>=0)return;
        if(runs.empty()||!runs.back().typed){
            if(s.empty())return;
            auto &v=runs.emplace_back();
            v.typed=v.final=true; v.position=sample;
        }
        runs.back().literal=std::move(s);
    }
    bool hear(Token t,unsigned i,string settled,string tail,bool done,bool error=false) {
        if(i>=runs.size())return false;
        auto &v=runs[i];
        if(!acceptsVoice(gate,t,i,runs.size(),v.typed,v.final))return false;
        if(done && !apply(Settle,t,!v.final))return false;
        v.final=done; incomplete|=error;
        v.stable=std::move(settled); v.tail=std::move(tail);
        return true;
    }
    bool assist(Token t,unsigned i,uint64_t version,string text,bool done){
        if(i>=runs.size())return false;
        auto &r=runs[i];
        if(!canFollow(gate,t,i,runs.size(),r.typed,!edits.empty(),r.complete,!text.empty(),version>r.version))return false;
        r.follow=std::move(text);r.complete=done;r.version=version;
        return true;
    }
    std::vector<Piece> parts(bool clean=false,bool *atTail=nullptr) const {
        std::vector<Piece> p;
        auto add=[&](string s,bool typed,bool pending=false){
            if(s.empty())return;
            if(!p.empty()){
                char previous=p.back().text.back();
                if(!(typed&&p.back().typed)&&!space(previous)&&!space(s.front())&&!in(previous,"([{$")&&!in(s.front(),".,:;?!)]}"))
                    p.push_back({" "});
            }
            p.push_back({std::move(s),typed,pending});
        };
        for(auto &v:runs){
            bool pending=!clean&&!v.typed&&!v.final;
            auto s=pending?spoken(v.stable):v.value(true);
            bool justTail=pending && s.empty();
            if(justTail)s=strip(v.tail);
            bool joined=false;
            if(!v.typed&&!v.follow.empty()){
                auto local=pending&&!justTail?strip(s+" "+v.tail):s;
                auto candidate=blend(local,spoken(v.follow),v.complete);
                if(candidate!=local){s=std::move(candidate);joined=true;justTail=false;}
            }
            if(s.empty())continue;
            if(!p.empty()&&v.typed&&!p.back().typed && p.back().text.size()>1 &&
               ((p.back().text.ends_with('.')&&!p.back().text.ends_with(".."))||
                (in(s.front(),"?!")&&p.back().text.back()==s.front()&&p.back().text[p.back().text.size()-2]!=s.front())))
                p.back().text.pop_back();
            if(!v.typed){
                if(p.empty()&&s[0]>='a'&&s[0]<='z')s[0]-=32;
                if(!p.empty()&&p.back().typed){
                    auto first=s.substr(0,s.find_first_of(" ,.!?"));
                    for(auto w:{"And","Then","To","In","With","For","From","On","At","Before","After","Into","Is","As","Or","Please","But","Under","Using","So"})
                        if(first==w){s[0]=lower(s[0]);break;}
                }
            }
            if(useDictionary&&!v.typed){
                auto &book=dictionary?*dictionary:standardDictionary();
                s=book.format(s,v.support,!pending,!v.typed);
                book.separate(s,v.follow,v.final&&runs.size()==1&&edits.empty());
            }
            add(std::move(s),v.typed,justTail);
            if(pending&&!justTail&&!joined)add(strip(v.tail),false,true);
        }
        if(clean&&!p.empty()&&!p.back().typed&&p.back().text.ends_with(','))p.back().text.back()='.';
        bool period=clean&&!p.empty()&&!p.back().typed&&!in(p.back().text.back(),".?!:;)]}\"'");
        bool tail=false;
        for(const auto &e:edits)tail=e.apply(p);
        if(atTail)*atTail=tail;
        if(period&&!p.empty()&&!in(p.back().text.back(),".?!:;)]}\"'")&&
           std::any_of(p.begin(),p.end(),[](auto& part){return !part.typed&&!strip(part.text).empty();})){
            if(p.back().typed)p.push_back({"."});else p.back().text+='.';
        }
        return p;
    }
    bool replace(Token t,size_t a,size_t b,string inserted){
        string before=output(false);
        if(!canEdit(gate,t,before.size(),a,b)||scalarStart(before,a)!=a||scalarStart(before,b)!=b)return false;
        if(!edits.empty()){
            auto &e=edits.back();
            if(a==b && a==e.lo+e.literal.size() && before==e.before.substr(0,e.lo)+e.literal+e.before.substr(e.hi)){
                e.literal+=inserted;return true;
            }
        }
        edits.push_back({std::move(before),a,b,std::move(inserted)});
        return true;
    }
    string output(bool clean=true) const {
        string s; for(auto &p:parts(clean))s+=p.text;return s;
    }
    bool issue(){
        auto c=step(gate,{gate.token,Cleaned,true});gate=c.state;return c.send;
    }
};
struct Bar {float rms=0,peak=0;bool typed=false;};
struct Tape {
    static constexpr int capacity=soundBins;
    std::array<Bar,capacity> bars{};
    uint64_t bins=0,frames=0;
    int width=480,count=0;
    double hz=48000,sum=0;
    float peak=0,noise=.00014f;
    bool typing=false,waiting=false;
    std::vector<float> roll;
    void setRate(double rate){
        hz=rate;width=std::max(1,int(std::round(rate*.01)));roll.reserve(width*48);
    }
    void reset(double rate){*this=Tape{};setRate(rate);}
    void key(){
        matches=contour=voicing=0;typing=waiting=true;roll.clear();
        if(bins)bars[(bins-1)%capacity].typed=true;
    }
    double seconds()const{return frames/hz;}
    Bar ago(int i) const{return i>=capacity||uint64_t(i)>=bins?Bar{}:bars[(bins-1-i)%capacity];}
    bool stationary()const{
        if(!shortEnvelope(bins))return false;
        float levels[capacity];
        for(unsigned i=0;i<bins;++i)levels[i]=bars[i].rms;
        auto pos=levels+bins/10;
        std::nth_element(levels,pos,levels+bins);
        float low=*pos;
        unsigned strong=0,run=0;
        for(unsigned i=0;i<bins;++i){
            float rms=bars[i].rms;
            strong+=rms>2*low;
            run=rms>1.25f*low?run+1:0;
            if(!levelSound(strong,run))return false;
        }
        return true;
    }
    double energy=0;float maxPeak=0;unsigned editHits=0;int firstRestart=-1,lastRestart=-1;
    unsigned matches=0,contour=0,voicing=0,candidates=0,pitched=0,firstGate=0,restarts=0;
    bool evidence(unsigned n,float floor,float high){
        if(width<80||n<4||high<.00003f||high<floor*1.25f)return false;
        float x[320],energy=0,smooth=0,raw=0;
        auto audio=roll.data()+roll.size()-4*width;
        for(int j=0;j<320;j++){
            int a=j*width/80,b=(j+1)*width/80;
            float sum=0;
            for(int i=a;i<b;i++){sum+=audio[i];raw+=audio[i]*audio[i];}
            x[j]=sum/(b-a);
            energy+=x[j]*x[j];
            if(j)smooth+=x[j]*x[j-1];
        }
        if(energy<1.e-9f||energy*width<raw*80*.85f)return false;
        if(smooth>energy*.77f)matches|=1;
        if(smooth<energy*.55f)return false;
        float best=0,fast=0,opposite=0;
        for(int lag=6;lag<=108;lag++){
            float prod=0,power=0;
            for(int i=lag;i<320;i++){
                float a=x[i],b=x[i-lag];
                prod+=a*b;power+=a*a+b*b;
            }
            float &score=lag<20?fast:best;
            if(power>energy*.65f){
                if(prod*2>power*score)score=prod*2/power;
                if(prod*2<power*opposite)opposite=prod*2/power;
            }
        }
        return best>.42f&&best>fast+.12f&&fast<.78f&&best+opposite>.09f;
    }
    bool returned() {
        unsigned n=std::min<unsigned>(roll.size()/width,22);
        if(n<4)return false;
        float levels[22],high=0;
        for(unsigned i=0;i<n;++i){
            levels[i]=ago(i).rms;
            if(i<12)high=std::max(high,levels[i]);
        }
        auto pivot=levels+n/10;
        std::nth_element(levels,pivot,levels+n);
        float floor=std::max(.000020f,*pivot);
        unsigned heard=0,strong=0;
        for(unsigned i=0;i<std::min(n,12u);++i){
            float level=ago(i).rms;
            if(level>floor*1.61f)heard|=1u<<i;
            if(level>high*.21f)strong|=1u<<i;
        }
        matches<<=1;voicing=(voicing<<1)|evidence(n,floor,high);
        contour=(contour<<1)|canResume(heard,strong,high>floor*2.15f);
        if(typing)editHits+=contour&1u;
        candidates+=contour&1u;pitched+=voicing&1u;
        if(n<6||!(contour&1023u))return false;
        unsigned rising=0,lasting=0,build=0,flat=0;
        for(unsigned i=0;i+1<std::min(n,16u);i++){
            float a=ago(i).rms,b=ago(i+1).rms;
            if(a>floor*1.6f&&a>high*.18f){
                ++lasting;
                if(a>=b*.96f&&a<=b*1.04f&&a>=high*.65f)++flat;
                if(a>b*1.12f&&a<b*2.5f)++rising;
                if(i+2<n){
                    float c=ago(i+2).rms;
                    if(a>=b*.91f&&b>=c*.91f&&a>=c*.98f&&a<=b*2.5f&&b<=c*2.5f)++build;
                }
            }
        }
        bool pitch=std::popcount(voicing&255u)>=2;
        bool low=std::popcount(matches&255u)>=3;
        return startSpeech(n,contour,pitch,low,high>3*floor,rising,build,lasting,flat);
    }
    template<class Push> void feed(std::span<const float> a,Push push) {
        size_t offset=0;
        while(offset<a.size()){
            size_t n=std::min<size_t>(width-count,a.size()-offset);
            auto x=a.subspan(offset,n);
            for(float v:x){sum+=double(v)*v;peak=std::max(peak,std::abs(v));}
            if(waiting)roll.insert(roll.end(),x.begin(),x.end());
            else push(x,false);
            offset+=n;count+=n;frames+=n;
            if(count!=width)continue;
            energy+=sum;maxPeak=std::max(maxPeak,peak);
            float rms=std::sqrt(sum/width);
            if(bins>=5&&(bins%5)==0){
                float floor[80];
                int length=int(std::min<uint64_t>(bins,80)),k=length/10;
                for(int i=0;i<length;i++)floor[i]=ago(i).rms;
                std::nth_element(floor,floor+k,floor+length);
                noise=std::clamp(floor[k],.000025f,.002f);
            }
            bars[bins++%capacity]={rms,peak,typing};
            if(waiting){
                if(returned()){
                    if(!firstGate)firstGate=unsigned(std::lround(1000*seconds()));
                    if(typing){lastRestart=int(std::lround(1000*seconds()));if(!restarts)firstRestart=lastRestart;}
                    restarts+=typing;typing=waiting=false;
                    size_t keep=std::min(roll.size(),size_t(width*46));
                    while(keep>=size_t(width*21)&&ago(int(keep/width)-1).rms<.000015f)keep-=width;
                    push(std::span<const float>(roll).last(keep),true);
                    roll.clear();
                }else if(roll.size()>size_t(width*46))roll.erase(roll.begin(),roll.begin()+width);
            }
            count=0;sum=peak=0;
        }
    }
};
}
