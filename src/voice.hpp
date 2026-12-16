#pragma once
#include "tape.hpp"
namespace yap::voice {
inline constexpr string_view groups[]={"Conversation","Quick speech","Night voice","Technical terms","Changes of mind"};
inline constexpr string_view tips[]={
    "Speak at your normal pace. Keep the pauses you’d use in conversation.",
    "Use your normal fast pace. Let the short words run together.",
    "Speak as quietly as you would late at night. Keep the mic where it is.",
    "Use your usual pronunciation. Read the symbols aloud.",
    "Read the whole thought, including the correction. Pause where you like."
};
struct Prompt {string_view text,term={};};
inline constexpr Prompt list[]={
    {"Actually, that sounds pretty good to me."},
    {"Can we move the whole thing down just a little?"},
    {"I like the smaller version with the red button."},
    {"The last word should stay there when I stop talking."},
    {"Let's leave it alone and come back to it tomorrow."},
    {"I thought we already fixed that part of the recording."},
    {"Where did the rest of my sentence go?"},
    {"It feels faster when the window opens right away."},
    {"The cable is still on the counter next to the kettle."},
    {"Did you get a chance to look at that second draft?"},
    {"Put it back in the middle and make it slightly taller."},
    {"I think we can probably get this done before lunch."},
    {"Can you take a look at what happens when I let go?"},
    {"We should have enough time to run through the whole thing again."},
    {"This is the part where the words start showing up out of order."},
    {"I don't really want to have to think about it every time."},
    {"Could you bring the other version up so I can compare them?"},
    {"It usually takes a second to get going and then it's fine."},
    {"If the train comes early we might get there before it starts."},
    {"There's a little bit of room at the top of the second page."},
    {"Please keep this exactly as it is."},
    {"Is this still picking up my voice?"},
    {"That's close enough for tonight."},
    {"Could you turn the volume down a little?"},
    {"Don't change the first line."},
    {"The rest of the house is asleep."},
    {"Put this in the same place as before."},
    {"Can you hear the end of this question?"},
    {"I never said to delete the file."},
    {"There should be a small gap between those two words."},
    {"Keep the C++ core and use Metal for the waveform.","C++"},
    {"Open the latest build of Yap in Hive.","Yap"},
    {"Push the new branch to Reforge before you close the window.","Reforge"},
    {"Does AppKit already have a text view for that?","AppKit"},
    {"Can we try the OpenAI API with a quiet recording?","OpenAI"},
    {"I'd like to compare SwiftUI with the native view.","SwiftUI"},
    {"Run the same test in Xcode on the Mac.","Xcode"},
    {"Use MyGo for the menu and keep the existing layout.","MyGo"},
    {"Please check the WKWebView example in the project.","WKWebView"},
    {"Compare the C version with the C++ version of the library.","C++"},
    {"Make it wider. Actually, make it a little narrower."},
    {"I meant the second paragraph, not the first one."},
    {"Wait, I said the text should move, not the screen."},
    {"Let's do that on Monday. Sorry, I meant Tuesday."},
    {"Do not send this yet. Just save a draft."},
    {"Start with the blue one. No, use the black one."},
    {"The first take was clearer, but the last one sounded natural."},
    {"Use the top row instead of the bottom row."},
    {"There were fifteen people there, not fifty."},
    {"Leave the original in place and move the copy instead."}
};
static_assert(std::size(list)==50&&std::size(groups)*10==std::size(list));
inline std::vector<string> tokens(string_view s){
    std::vector<string> result;
    for(size_t i=0;i<s.size();){
        auto letter=[](unsigned char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9');};
        if(!letter(s[i])){++i;continue;}
        string word;
        while(i<s.size()){
            if(letter(s[i])){word+=lower(s[i]);++i;}
            else if(s[i]=='\''&&i+1<s.size()&&letter(s[i+1]))++i;
            else if(s.substr(i,3)=="’"&&i+3<s.size()&&letter(s[i+3]))i+=3;
            else break;
        }
        if(word=="c"){
            if(s.substr(i,2)=="++"){word+="++";i+=2;}
            else if(s.substr(i,1)=="#"){word+="#";++i;}
        }
        result.push_back(std::move(word));
    }
    return result;
}
inline unsigned errors(const std::vector<string>&a,const std::vector<string>&b){
    std::vector<unsigned>d(a.size()+1);
    for(size_t j=0;j<d.size();j++)d[j]=unsigned(j);
    for(auto&word:b){
        auto p=d[0]++;
        for(size_t j=0;j<a.size();j++){
            auto next=d[j+1];
            d[j+1]=std::min({p+(word!=a[j]),d[j]+1,next+1});p=next;
        }
    }
    return d.back();
}
inline bool exactTerm(string_view s,string_view term){
    if(term.empty())return false;
    auto word=[](unsigned char c){return c>=128||(c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='+'||c=='#'||c=='_';};
    size_t pos=0;
    while((pos=s.find(term,pos))!=s.npos){
        auto end=pos+term.size();
        if((!pos||!word(s[pos-1]))&&(end==s.size()||!word(s[end])))return true;
        ++pos;
    }
    return false;
}
struct Score {
    unsigned reads=0,words=0,base=0,local=0,delivered=0,first=0,tail=0,exact=0,terms=0,named=0;
    Score&operator+=(const Score& x){
        reads+=x.reads;words+=x.words;base+=x.base;local+=x.local;delivered+=x.delivered;first+=x.first;
        tail+=x.tail;exact+=x.exact;terms+=x.terms;named+=x.named;return *this;
    }
};
inline Score score(Prompt p,string_view before,string_view normalized,string_view actual){
    auto want=tokens(p.text),got=tokens(actual);
    if(want.empty())return {};
    return {1,unsigned(want.size()),errors(want,tokens(before)),errors(want,tokens(normalized)),errors(want,got),
        got.empty()||want.front()!=got.front(),got.empty()||want.back()!=got.back(),actual==p.text,
        !p.term.empty(),exactTerm(actual,p.term)};
}
enum class State : unsigned { Empty,Read,Rephrased,Edited,Skipped };
enum Signal : unsigned { Unknown=3,Early=1,Later=2 };
constexpr unsigned openingBins=240;
inline Signal opening(const Tape& tape){
    if(tape.bins<30||tape.bins>Tape::capacity)return Unknown;
    unsigned n=unsigned(std::min<uint64_t>(tape.bins,openingBins));
    std::array<float,openingBins> x;
    for(unsigned i=0;i<n;++i){
        auto v=tape.bars[i].rms;
        if(!std::isfinite(v)||v<0)return Unknown;
        x[i]=v;
    }
    auto p=x.begin()+n/10,q=x.begin()+n*9/10;
    std::nth_element(x.begin(),p,x.begin()+n);
    std::nth_element(p+1,q,x.begin()+n);
    if(*q<=.000001f||*q<=*p*3.f)return Unknown;
    float threshold=std::max(*p*2.25f,*q*.20f);
    auto strong=[&](unsigned i){return tape.bars[i].rms>threshold;};
    for(unsigned i=0;i+2<n;i++)
        if(strong(i)&&strong(i+1)&&strong(i+2))return i<4?Early:Later;
    return Unknown;
}
template<class Feed>
inline bool readOpening(const Tape& tape,std::span<const float> x,unsigned& entry,Feed feed){
    auto horizon=uint64_t(tape.width)*openingBins;
    if(entry||tape.frames>=horizon||horizon-tape.frames>x.size())return feed(x);
    size_t n=horizon-tape.frames;
    bool resumed=feed(x.first(n));
    entry=opening(tape);
    if(n==x.size())return resumed;
    return feed(x.subspan(n))||resumed;
}
struct Sample {
    unsigned build=0,source=0,cloud=0,audio=0,level=0,first=0,finish=0,apple=0,elapsed=0,onset=0,drain=0,entry=0,remote=0,lag=0;
    bool valid(bool read)const{
        if(!build)return !source&&!cloud&&!audio&&!level&&!first&&!finish&&!apple&&!elapsed&&!onset&&!drain&&!entry&&!remote&&!lag;
        return read&&source<=2&&cloud<=3&&level<=121&&finish&&
            bool(apple)==bool(elapsed)&&(!apple||source==2)&&onset<=drain&&
            bool(remote)==bool(lag)&&(!remote||(cloud&&lag<=2001))&&
            entry<=Unknown&&(!entry||entry==Unknown||(audio>=300&&level));
    }
};
struct Readout {
    State state=State::Empty;
    Score score;
    Sample sample{};
};
struct Study{
    std::array<Readout,50> rows{};
    unsigned page=0;
    bool measured(unsigned i)const{return i<rows.size()&&rows[i].state==State::Read;}
    bool label(unsigned i,bool omit){
        if(i>=rows.size()||(!measured(i)&&rows[i].state!=State::Rephrased))return false;
        rows[i].state=omit?State::Rephrased:State::Read;
        return true;
    }
    Score total(int group=-1,int withheld=-1)const{
        Score sum;
        for(unsigned j=0;j<rows.size();j++)if(measured(j)&&(group<0||int(j/10)==group)&&(withheld<0||int(j%10>=8)==withheld))sum+=rows[j].score;
        return sum;
    }
    void receive(unsigned i,const Session &s,const string &result){
        if(i>=rows.size())return;
        if(!s.edits.empty()||std::any_of(s.runs.begin(),s.runs.end(),[](auto& r){return r.typed;})){
            rows[i]={State::Edited,{}};return;
        }
        auto alt=s;
        for(auto &r:alt.runs)r.follow.clear();
        auto normalized=alt.output();alt.useDictionary=false;
        rows[i]={State::Read,score(list[i],alt.output(),normalized,result)};
    }
};
}
