#pragma once
#include "gate.hpp"
#include <algorithm>
#include <string>
#include <vector>
#include <string_view>
namespace yap {
struct Lexeme {size_t start,end;std::string key;};
inline std::vector<Lexeme> lex(std::string_view s){
    std::vector<Lexeme> w;
    auto word=[](unsigned char c){
        return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c>=128;
    };
    for(size_t i=0;i<s.size();){
        if(!word(s[i])){i++;continue;}
        auto begin=i;
        std::string key;
        while(i<s.size()&&word(s[i])){
            char c=s[i++];
            key+=c>='A'&&c<='Z'?char(c+32):c;
        }
        w.push_back({begin,i,std::move(key)});
    }
    return w;
}
inline constexpr std::string_view hints[]={"Hive","Reforge","GitHub","Yap","MyGo","Codex","OpenAI","Claude","macOS","SwiftUI","AppKit","Xcode","Metal","Core Audio","C++","TypeScript","iOS","API","UI"};
inline bool technical(const std::vector<Lexeme>& w){
    for(auto &v:w){
        for(auto x:{"app","apps","api","application","applications","project","references","repository","repo","code","branch","commit","test","tests","build","settings","release","releases","shader","gpu","mac","macos","ios","compiler","library","software","developer","ui","menu","panel","widget","window","model","recording","dictation","transcript","swift","swiftui","file","render","frame","terminal","github","debugger","cli","thread","prompt","agent","agents","version","product","framework","issue","merge","deploy","editor","desktop","javascript","server"})
            if(v.key==x)return true;
    }
    return false;
}
inline bool guarded(std::string_view w){
    return w=="no"||w=="not"||w=="never"||w=="without"||w=="none"||w=="nothing"||
        w=="cannot"||w=="neither"||w=="nor"||w=="t"||w.ends_with("n’t")||w.ends_with("n't");
}
struct Quotes {
    std::vector<std::pair<size_t,size_t>> regions;
    explicit Quotes(std::string_view s){
        for(size_t p=0;p<s.size();){
            p=s.find_first_of("\"'\x60\xE2",p);
            if(p==s.npos)break;
            auto tail=s.substr(p);
            std::string_view close;
            size_t size=1;
            if(tail.starts_with("“")){close="”";size=3;}
            else if(tail.starts_with("‘")){close="’";size=3;}
            else if(s[p]=='"'||s[p]=='\x60'||(s[p]=='\''&&(!p||std::string_view(" \n\r\t([{:,").find(s[p-1])!=s.npos)))close=s.substr(p,1);
            else{++p;continue;}
            auto end=s.find(close,p+size);
            auto interior=[](unsigned char c){
                return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c>=128;
            };
            while(end!=s.npos){
                size_t start=end,following=end+close.size();
                while(start>p+size&&s[start-1]=='\\')--start;
                bool apostrophe=(close=="'"||close=="’")&&end>p+size&&following<s.size()&&
                    interior(s[end-1])&&interior(s[following]);
                if(!apostrophe&&!((end-start)&1))break;
                end=s.find(close,following);
            }
            size_t after=end==s.npos?s.size():end+close.size();
            regions.emplace_back(p,after);
            p=after;
        }
    }
    bool contains(size_t begin,size_t end)const{
        auto found=std::lower_bound(regions.begin(),regions.end(),begin,[](auto pair,size_t lo){return pair.second<=lo;});
        return found!=regions.end()&&found->first<end;
    }
};
inline bool spokenSpan(std::string_view s,size_t begin,size_t end){
    if(begin>=end||end>s.size())return false;
    if(begin&&std::string_view(" \t\r\n([{").find(s[begin-1])==s.npos)return false;
    if(end==s.size())return true;
    if(std::string_view(" \t\r\n)]}\"").find(s[end])!=s.npos)return true;
    return std::string_view(".,?!:;").find(s[end])!=s.npos&&
        (end+1==s.size()||std::string_view(" \t\r\n)]}\"").find(s[end+1])!=s.npos);
}
inline bool contextOK(const std::vector<Lexeme>& words,size_t first,size_t last,std::string_view target){
    auto at=[&](int i)->std::string_view{return i>=0&&size_t(i)<words.size()?std::string_view(words[i].key):std::string_view{};};
    auto left=at(int(first)-1),right=at(int(last)+1);
    auto around=[&](std::initializer_list<std::string_view> hints,int n=4){
        for(int i=int(first)-n;i<=int(last)+n;++i){
            if(i>=int(first)&&i<=int(last))continue;
            auto word=at(i);
            if(!word.empty()&&std::find(hints.begin(),hints.end(),word)!=hints.end())return true;
        }
        return false;
    };
    if(around({"literally","literal","exact","exactly","verbatim","lowercase","uppercase","case-sensitive","identifier","variable","slug","filename","spelled","spelling","regex","token","substring","logged"},5))return false;
    if(left=="word"||left=="string"||left=="label"||left=="package"||left=="import"||right=="shim"||right=="package"||right=="label")return false;
    if(target=="openai"&&((left=="an"||left=="one"||right=="on")&&words[last].key=="eye"))return false;
    if(target=="mygo"){
        if(around({"game","turn","again","next","first","second","mark","board"})||right=="to"||right=="code"||right=="program"||right=="function")return false;
    }
    if(target=="swift"||target=="rust"){
        if(right=="you"||right=="bird"||left=="a"||left=="the")return false;
        if(!around({"compiler","app","language","module","library","source","code","core","native","metal","debugger","macos","interface","backend","package","xcode","build","api","framework","programming","written","rewrite","function","files","file","developer","implementation","project","use","using","learn","write","linux","c","swift","rust","go","server"},7))return false;
    }
    if(target=="metal"){
        return around({"shader","shaders","gpu","kernel","compute","graphics","pipeline","renderer","render","rendering","waveform","texture","textures","vertex","fragment","buffer","swift","rust","macos","api","appkit","displaylink","accelerate"},6)&&
            !around({"button","buttons","case","plate","frame","shelf","contacts","surface","port","jack","switch","hinge","ring","screw","cover","chassis","finish","wood","plastic","aluminum","aluminium","steel","copper","material","door","window"},1);
    }
    if(target=="yap"||target=="hive"||target=="reforge"||target=="swift"||target=="rust")
        return !around({"bee","bees","orchard","garden","honey","swarm","dog","dogs","bark","barking","train","bird","birds","birding","flying","steel","iron","metalwork","stain","stains","paint","sword","cage"},7);
    return true;
}
inline bool backed(std::string_view local,std::string_view target){
    if(target=="reforge")return local=="reeforge"||local=="reforgee";
    if(target=="github")return local=="gethub";
    if(target=="openai")return local=="openeye";
    if(target=="xcode")return local=="excode";
    if(target=="swiftui")return local=="swiftyoueye";
    if(target=="typescript")return local=="typeskript";
    if(target=="api")return local=="apeye";
    if(target=="cplusplus")return local=="seeplusplus";
    return false;
}
inline std::string blend(const std::string &local,const std::string &cloud,bool final){
    if(local.empty()||cloud.empty()||local==cloud)return local;
    auto a=lex(local),b=lex(cloud);
    if(a.empty()||b.empty())return local;
    int n=int(a.size()),m=int(b.size());
    if(m>n+std::max(4,n/5))return local;
    bool topic=technical(a);
    Quotes quoted(local),remote(cloud);
    int previous=0,drift=0;
    std::string out;
    size_t pos=0;
    for(int j=0;j<m;++j){
        auto raw=std::string_view(cloud).substr(b[j].start,b[j].end-b[j].start);
        int count=1;
        std::string key=b[j].key;
        if(raw=="Core"&&j+1<m&&b[j+1].key=="audio"){
            raw="Core Audio";key="coreaudio";count=2;
        }else if(raw=="C"&&std::string_view(cloud).substr(b[j].end,2)=="++"){
            raw="C++";key="cplusplus";
        }
        if(remote.contains(b[j].start,b[j+count-1].end))continue;
        if(!spokenSpan(cloud,b[j].start,b[j+count-1].end+(key=="cplusplus"?2:0)))continue;
        if(raw.empty()||raw.front()<65||raw.front()>122)continue;
        if(std::find(std::begin(hints),std::end(hints),raw)==std::end(hints))continue;
        bool ambiguous=key=="mygo"||key=="metal"||key=="yap"||key=="hive"||key=="claude";
        bool distinctive=key=="openai"||key=="github"||key=="appkit"||key=="reforge"||key=="swiftui"||key=="xcode";
        int best=-1,end=-1,score=-1000;
        for(int i=std::max(previous,j+drift-5);i<std::min(n,j+drift+6);++i){
            std::string phrase;
            for(int k=i;k<std::min(n,i+5);++k){
                if(guarded(a[k].key)||a[k].key.find_first_not_of("abcdefghijklmnopqrstuvwxyz")!=std::string::npos)break;
                if(k>i&&std::string_view(local).substr(a[k-1].end,a[k].start-a[k-1].end).find_first_not_of(" ")!=std::string_view::npos)break;
                phrase+=a[k].key;
                if(phrase.size()>key.size()+5)break;
                bool equal=phrase==key;
                bool near=backed(phrase,key);
                if(!equal&&!near)continue;
                if(quoted.contains(a[i].start,a[k].end))continue;
                if(!spokenSpan(local,a[i].start,a[k].end)||!contextOK(a,i,k,key))continue;
                int left=0,right=0;
                while(left<5&&i>left&&j>left&&a[i-left-1].key==b[j-left-1].key)++left;
                while(right<5&&k+right+1<n&&j+count+right<m&&a[k+right+1].key==b[j+count+right].key)++right;
                int hits=left+right,run=std::max(left,right);
                bool hazard=false;
                for(int d=-5;d<=5;d++){
                    int l=d<0?i+d:k+d;
                    int r=d<0?j+d:j+count-1+d;
                    if(!d)continue;
                    bool la=l>=0&&l<n,rb=r>=0&&r<m;
                    if(la&&rb&&a[l].key==b[r].key)continue;
                    if((la&&guarded(a[l].key))||(rb&&guarded(b[r].key)))hazard=true;
                }
                if(!patchAllowed(hits,run,equal,near,ambiguous,topic,distinctive,hazard))continue;
                int value=hits*6+std::min(left,right)*4-std::abs(i-j-drift)*4+(equal?32:16);
                if(value>score){score=value;best=i;end=k;}
            }
        }
        if(best<0)continue;
        auto stop=a[end].end;
        if(a[best].start<pos)continue;
        out.append(local,pos,a[best].start-pos);out+=raw;
        pos=stop;previous=end+1;drift=previous-j-count;j+=count-1;
    }
    if(!pos)out=local;
    else out.append(local,pos);
    if(final&&cloud.size()==out.size()+1&&cloud.starts_with(out)&&std::string_view(".?!").find(cloud.back())!=std::string_view::npos)
        out+=cloud.back();
    if(final&&out.size()>1&&out.ends_with('.')&&cloud.size()==out.size()&&
       (cloud.ends_with('!')||cloud.ends_with('?'))&&out.compare(0,out.size()-1,cloud,0,cloud.size()-1)==0)
        out.back()=cloud.back();
    return out;
}
}
