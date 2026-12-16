#pragma once
#include "fusion.hpp"
#include <array>
#include <map>
#include <memory>
#include <utility>
namespace yap {
using std::string;
using std::string_view;
inline size_t doublePlus(string_view s,size_t start){
    if(start>=s.size()||(s[start]!='c'&&s[start]!='C'))return 0;
    auto tail=s.substr(start+1);
    for(int n=0;n<2;++n){
        while(!tail.empty()&&tail.front()==' ')tail.remove_prefix(1);
        if(tail.starts_with('+'))tail.remove_prefix(1);
        else if(tail.starts_with("plus")||tail.starts_with("Plus")||tail.starts_with("PLUS"))tail.remove_prefix(4);
        else return 0;
    }
    size_t end=s.size()-tail.size();
    if(!spokenSpan(s,start,end))return 0;
    if(tail.starts_with(" plus")||tail.starts_with(" +"))return 0;
    return end;
}
inline std::vector<Lexeme> symbolWords(string_view s){
    auto tokens=lex(s);
    size_t n=0,skip=0;
    for(auto &v:tokens){
        if(v.start<skip)continue;
        if(v.key=="c"){
            if(auto end=doublePlus(s,v.start)){v.end=skip=end;v.key="c++";}
            else if(s.substr(v.end).starts_with('#')){++v.end;v.key="c#";}
        }
        if(&v!=&tokens[n])tokens[n]=std::move(v);
        ++n;
    }
    tokens.resize(n);
    return tokens;
}
inline bool ambiguousName(string_view key){
    for(auto k:{"mygo","yap","hive","metal","rust","swift","reforge","claude","codex","terminal","cursor","react","linux","docker","kotlin","node","arc","ios","ui","api","ram","url","http","css","html","sql","json","audio","gpu","cpu"})
        if(key==k)return true;
    return false;
}
inline bool endangered(string_view key){
    if(guarded(key))return true;
    for(auto k:{"only","must","dont","cannot","wont","minus","plus","negative","zero","one","two","three","four","five","six","seven","eight","nine","ten","hundred","thousand","million","less","more","before","after","except","all","every","any","if","or"})if(key==k)return true;
    return false;
}
inline string_view trimTerm(string_view s){
    auto a=s.find_first_not_of(" \t\r");
    if(a==s.npos)return {};
    return s.substr(a,s.find_last_not_of(" \t\r")-a+1);
}
inline string joinKey(const std::vector<Lexeme>& words){
    string s;
    for(auto& x:words)s+=x.key;
    return s;
}
inline bool ordinaryUse(string_view text,const std::vector<Lexeme>& w,size_t a,size_t b,string_view name){
    if(name!="README"&&name!="iPhone"&&name!="Copilot"&&name!="Homebrew"&&name!="Cloudflare")return false;
    auto before=[&](size_t i){return i&&w[i].start==w[i-1].end+1&&text[w[i-1].end]==' '?string_view(w[i-1].key):string_view{};};
    auto left=before(a),right=b+1<w.size()&&!before(b+1).empty()?string_view(w[b+1].key):string_view{};
    using Set=std::initializer_list<string_view>;
    auto has=[](Set list,string_view v){return std::find(list.begin(),list.end(),v)!=list.end();};
    if(name=="README"||name=="iPhone"){
        if(a==b)return false;
        bool noun=has({"a","an","the","each","every","my","our","your","their","his","its","another"},left);
        return !noun&&!(name=="iPhone"&&has({"on","onto","to","from","for","with","using","vs","between"},left));
    }
    auto near=[&](Set list,int radius=6,bool clause=true){
        for(int d:{-1,1}){
            int pos=d<0?int(a):int(b);
            for(int i=0;i<radius;++i){
                int next=pos+d;
                if(next<0||size_t(next)>=w.size()||before(std::max(pos,next)).empty())break;
                auto &word=w[next].key;
                if(clause&&has({"and","or","but","then","while","although","because"},word))break;
                if(has(list,word))return true;
                pos=next;
            }
        }
        return false;
    };
    if(name=="Copilot"){
        if(has({"github","microsoft"},left))return false;
        bool software=right=="chat"||
            near({"editor","completions","completion","autocomplete","extension","extensions","vscode","xcode","plugin","ai","coding"})||
            (near({"code"})&&near({"write","complete","generate","suggest"},3));
        return !software||near({"pilot","flight","plane","airplane","cockpit","aircraft","crew","captain","helicopter","landing","landed","fly","flying"},8,false);
    }
    if(name=="Homebrew"){
        bool software=near({"install","installs","installed","installing","installation","uninstall","uninstalled","reinstall","updated","upgraded","package","packages","formula","cask","macos","linux","terminal","dependencies","dependency","command","repository"})||
            near({"update","upgrade"},1)||(near({"mac"})&&near({"use","using","via","with"},2));
        return !software||near({"beer","recipe","glass","bottle","bottles","taste","tastes","brewery","ale","wine","ferment","drink"});
    }
    return a!=b&&!near({"dns","server","proxy","account","domain","worker","workers","service","project","settings","network","cache","cdn","deploy","support","website","pages","hosting","api"});
}
struct Dictionary {
    struct Form{string text;bool needsContext;string exact;};
    std::map<string,Form,std::less<>> rules;
    std::array<bool,256> starts{};
    size_t limit=0;
    size_t personal=0;
    void add(string key,string spelling,string literal={}){
        if(key.empty())return;
        limit=std::max(limit,key.size());
        starts[static_cast<unsigned char>(key[0])]=true;
        bool topic=ambiguousName(key);
        rules[key]={std::move(spelling),topic,std::move(literal)};
    }
    Dictionary(){
        for(auto word:{"AppKit","SwiftUI","Core Audio","Core ML","Core Graphics","Core Animation","Core Data","Core Image","Core Text",
            "Core Foundation","WebKit","UIKit","TextKit","AVFoundation","JavaScript","TypeScript","WebSocket","WebGPU","OpenGL",
            "OpenCL","OpenAI","macOS","iOS","iPadOS","watchOS","visionOS","Xcode","GitHub","GitLab","SQLite","PostgreSQL","Node.js",
            "Swift","Rust","Metal","Codex","Claude","Reforge","Yap","Hive","MyGo","API","UI","GPU","CPU","JSON","URL","HTTP","HTTPS","HTML","CSS","SQL","USB-C","CMake","Visual Studio Code"}){
            add(joinKey(lex(word)),word);
        }
    }
    static string digits(string_view s){
        string d;for(char x:s)if(x>='0'&&x<='9')d+=x;return d;
    }
    static bool valueOK(string_view s){
        if(s.empty()||s.size()>80||s.find("  ")!=s.npos||s.front()=='-'||s.back()=='-')return false;
        for(unsigned char c:s)if(c<128&&!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c==' '||c=='.'||c=='#'||c=='+'))return false;
        return s.back()!='.'&&s.front()!='.'&&s.find("..")==s.npos;
    }
    unsigned parse(string_view text){
        if(text.size()>65536)return 1;
        Dictionary staged;
        std::map<string,string> assigned;
        unsigned line=0;
        while(!text.empty()){
            ++line;
            auto n=text.find('\n');
            auto row=trimTerm(text.substr(0,n));
            text.remove_prefix(n==text.npos?text.size():n+1);
            if(row.empty()||row.front()=='#')continue;
            auto pos=row.find("=>");
            string_view from=trimTerm(row.substr(0,pos)),to=pos==row.npos?from:trimTerm(row.substr(pos+2));
            if(!valueOK(from)||!valueOK(to)||digits(from)!=digits(to))return line;
            auto a=symbolWords(from),b=symbolWords(to);
            if(a.empty()||b.empty()||a.size()>6||b.size()>6)return line;
            if(a.front().start||b.front().start||a.back().end!=from.size()||b.back().end!=to.size())return line;
            for(auto& v:a)if(endangered(v.key))return line;
            for(auto& v:b)if(endangered(v.key))return line;
            auto key=joinKey(a);
            if(key.size()<2||key==digits(key))return line;
            if(auto it=assigned.find(key);it!=assigned.end()&&it->second!=to)return line;
            if(key!=joinKey(b)&&(staged.rules.contains(key)||guarded(key)))return line;
            if(auto it=staged.rules.find(key);it!=staged.rules.end()&&it->second.text!=to)return line;
            if(key=="c++"&&to!="C++")return line;
            if(key=="c#"&&to!="C#")return line;
            string exact;
            if(pos!=row.npos){
                for(size_t k=1;k<a.size();++k)if(from.substr(a[k-1].end,a[k].start-a[k-1].end)!=" ")return line;
                for(auto& word:a){if(!exact.empty())exact+=' ';exact+=word.key;}
            }
            assigned[key]=to;
            if(assigned.size()>512)return line;
            staged.add(key,string(to),std::move(exact));
        }
        staged.personal=assigned.size();
        *this=std::move(staged);
        return 0;
    }
    static bool corroborates(const std::vector<Lexeme>& w,size_t at,const std::vector<Lexeme>& support,bool completed){
        if(w[at].key!="c"||support.empty())return false;
        if((at&&w[at-1].key=="letter")||(at+1<w.size()&&(w[at+1].key=="plus"||w[at+1].key=="sharp")))return false;
        auto count=[](const std::vector<Lexeme>& x){
            return std::count_if(x.begin(),x.end(),[](auto& word){return word.key=="c"||word.key=="c++"||word.key=="c#";});
        };
        if(count(w)>1&&count(w)!=count(support))return false;
        int j=0,best=0;
        bool cpp=false,multiple=false;
        for(auto &e:support){
            int index=j++;
            if(e.key!="c++"&&e.key!="c"&&e.key!="c#")continue;
            int left=0,right=0;
            while(left<5&&int(at)>left&&index>left&&w[at-left-1].key==support[index-left-1].key)++left;
            while(right<5&&at+right+1<w.size()&&index+right+1<int(support.size())&&w[at+right+1].key==support[index+right+1].key)++right;
            int score=left+right;
            if(score<2)continue;
            if(score>best){best=score;cpp=e.key=="c++";multiple=false;}
            else if(score==best)multiple=true;
        }
        return plusEvidence(w[at].key=="c",completed,cpp,multiple,unsigned(best),!contextOK(w,at,at,"cplusplus"));
    }
    void separate(string &s,const string& witness,bool finished)const{
        if(!finished||witness.find(" in")==witness.npos||s.find("in")==s.npos)return;
        auto w=lex(s);
        auto view=string_view(s);
        auto member=[](string_view v,std::initializer_list<string_view> names){
            return std::find(names.begin(),names.end(),v)!=names.end();
        };
        for(size_t i=1;i<w.size();++i){
            auto &z=w[i];
            auto raw=view.substr(z.start,z.end-z.start);
            if(raw.size()<5||z.start!=w[i-1].end+1||s[z.start-1]!=' '||raw.find("in",3)==raw.npos)continue;
            auto prev=string_view(w[i-1].key);
            bool scope=member(prev,{"use","using","launch","install","open","run","test","testing","try","check","preview"});
            if(i>=2&&w[i-2].end+1==w[i-1].start&&s[w[i-2].end]==' '&&member(prev,{"of","for"}))
                scope=member(w[i-2].key,{"build","builds","version","versions","release","preview","update","updates","issue","settings","support"});
            if(!scope)continue;
            for(auto a:hints){
                if(a.size()<3||!raw.starts_with(a)||raw.substr(a.size(),2)!="in")continue;
                size_t cut=z.start+a.size()+2;
                bool fused=cut<z.end;
                if(!fused&&(i+1>=w.size()||w[i+1].start!=cut+1||s[cut]!=' '))continue;
                size_t j=i+!fused;
                auto host=view.substr(cut+!fused,w[j].end-cut-!fused);
                for(auto b:hints){
                    if(a==b||b.size()<3||host.size()!=b.size())continue;
                    auto lower=[](char c){return c>='A'&&c<='Z'?char(c+32):c;};
                    if(fused?!std::equal(host.begin(),host.end(),b.begin(),[&](char x,char y){return x==lower(y);}):host!=b)continue;
                    auto left=z.key.substr(0,a.size()),right=w[j].key.substr(fused?a.size()+2:0);
                    bool known=rules.contains(left)&&rules.contains(right);
                    bool literal=rules.contains(z.key)||rules.contains(left+"in"+right)||!spokenSpan(s,z.start,w[j].end)||
                        Quotes(s).contains(z.start,w[j].end)||!contextOK(w,i,j,left)||!contextOK(w,i,j,right);
                    auto v=lex(witness);
                    bool agree=v.size()>i+1&&v[i].key==left&&v[i+1].key=="in"&&
                        witness.compare(v[i].start,v[i+1].end-v[i].start,string(a)+" in")==0&&
                        (v.size()==i+2||v[i+2].key==right)&&
                        std::equal(w.begin(),w.begin()+i,v.begin(),[](auto &x,auto &y){return x.key==y.key;})&&
                        spokenSpan(witness,v[i].start,v[i+1].end)&&!Quotes(witness).contains(v[i].start,v[i+1].end)&&
                        contextOK(v,i,i+1,left)&&contextOK(v,i,i+1,right);
                    auto spaces=brandGap(raw.size(),a.size(),b.size(),finished,scope,known,literal,agree);
                    if(!spaces)continue;
                    if(spaces==2)s.replace(cut,b.size()," "+string(b));
                    s.insert(cut-2," ");
                    return;
                }
            }
        }
    }
    string format(const string& s,string_view witness={},bool completed=true,bool spoken=true)const{
        if(!spoken||s.size()<2)return s;
        auto w=symbolWords(s);
        bool topic=technical(w);
        Quotes quoted(s);
        std::vector<Lexeme> support;
        if(witness.find('+')!=witness.npos||witness.find("plus")!=witness.npos||witness.find("Plus")!=witness.npos){
            string aid(witness);
            for(size_t p=0;(p=aid.find("++",p))!=aid.npos;p+=2)
                if(p&&p+2<aid.size()&&aid[p-1]=='C'&&aid[p+2]>='a'&&aid[p+2]<='z')aid.insert(p+2,1,' ');
            support=symbolWords(aid);
        }
        string result;
        size_t last=0;
        for(size_t i=0;i<w.size();++i){
            auto& first=w[i];
            if(quoted.contains(first.start,first.end))continue;
            if(!first.key.size()||first.key.size()>limit)continue;
            if(first.key=="c++"||(first.key=="c"&&corroborates(w,i,support,completed))){
                size_t end=first.end;
                if(first.key=="c"&&s.compare(end,2,"??")==0)end+=2;
                if(spokenSpan(s,first.start,end)&&contextOK(w,i,i,"cplusplus")){
                    result.append(s,last,first.start-last);result+="C++";last=end;
                }
                continue;
            }
            if(!starts[static_cast<unsigned char>(first.key[0])])continue;
            string key;
            size_t best=i;
            const Form *chosen=nullptr;
            for(size_t k=i;k<w.size()&&k<i+6;++k){
                if(k>i&&string_view(s).substr(w[k-1].end,w[k].start-w[k-1].end)!=" ")break;
                if(guarded(w[k].key))break;
                key+=w[k].key;
                if(key.size()>limit)break;
                auto it=rules.find(key);
                if(it==rules.end())continue;
                auto &rule=it->second;
                bool scoped=!rule.needsContext||topic||key=="metal";
                if(!completed&&k+1==w.size()&&w[k].end==s.size())continue;
                bool protect=!spokenSpan(s,first.start,w[k].end)||!contextOK(w,i,k,key);
                if(!personalTerm(spoken,protect,digits(key)==digits(rule.text),personal!=0,!rule.exact.empty(),scoped,
                    personal&&ordinaryUse(s,w,i,k,rule.text)))continue;
                if(!rule.exact.empty()){
                    string match;
                    for(size_t u=i;u<=k;++u){if(u>i)match+=' ';match+=w[u].key;}
                    if(match!=rule.exact)continue;
                }
                best=k;chosen=&rule;
            }
            if(!chosen)continue;
            result.append(s,last,first.start-last);result+=chosen->text;
            last=w[best].end;i=best;
        }
        if(!last)return s;
        result.append(s,last);
        return result;
    }
};
inline const Dictionary& standardDictionary(){static const Dictionary value;return value;}
}
