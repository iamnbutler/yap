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
    std::pair<size_t,size_t> range(string_view now) const {
        if(now==before||now.starts_with(before))return {lo,hi};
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
    void apply(std::vector<Piece>& p)const {
        string now;for(const auto& v:p)now+=v.text;
        auto [a,b]=range(now);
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
        if(!literal.empty())next.push_back({literal,true,false});
        copy(b,now.size());
        p.swap(next);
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
    std::vector<Piece> parts(bool clean=false) const {
        std::vector<Piece> p;
        auto add=[&](string s,bool typed,bool pending=false){
            if(s.empty())return;
            if(!p.empty()){
                char previous=p.back().text.back();
                if(!space(previous)&&!space(s.front())&&!in(previous,"([{$")&&!in(s.front(),".,:;?!)]}"))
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
            if(!p.empty()&&v.typed&&!p.back().typed && p.back().text.ends_with('.') && !p.back().text.ends_with("..") && p.back().text.size()>1)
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
        for(const auto &e:edits)e.apply(p);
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
    static constexpr int capacity=384;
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
        typing=waiting=true;roll.clear();
        if(bins)bars[(bins-1)%capacity].typed=true;
    }
    double seconds()const{return frames/hz;}
    Bar ago(int i) const{return i>=capacity||uint64_t(i)>=bins?Bar{}:bars[(bins-1-i)%capacity];}
    bool returned() const {
        unsigned n=std::min<unsigned>(roll.size()/width,22);
        if(n<6)return false;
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
        return canResume(heard,strong,high>floor*2.15f);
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
                    typing=waiting=false;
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
