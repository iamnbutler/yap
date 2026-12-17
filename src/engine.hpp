#pragma once
#include "tape.hpp"
#include <map>
extern "C" {
void *speech_begin(uint64_t,int,double,bool);
void speech_push(void*,const float*,int);
void speech_end(void*,bool);
void speech_drop(void*);
void speech_install();
}
namespace yap {
struct Decoder {
    void *(*create)(Token,unsigned,double);
    void (*append)(void*,const float*,int);
    void (*end)(void*,bool);
    void (*release)(void*);
};
struct Engine {
    const Decoder *preferred=nullptr;
    void (*relay)(Token,unsigned,double,const float*,int)=nullptr;
    Tape tape;
    Session session;
    struct Pair {
        void *fast,*full;
        int fastStatus=0,fullStatus=0;
        string fastText,fullText;
        const Decoder *native=nullptr;
        bool leading=false,signs=false;
        void push(const float *data,int n) {
            if(!fastStatus)speech_push(fast,data,n);
            if(!fullStatus)(native?native->append:speech_push)(full,data,n);
        }
        void end(bool abort) {
            if(fast)speech_end(fast,abort);
            (native?native->end:speech_end)(full,abort);
        }
        void drop() {
            end(true);
            if(fast)speech_drop(fast);
            (native?native->release:speech_drop)(full);
        }
    };
    std::map<unsigned,Pair> streams;
    std::vector<float> staging;
    int fault=0;
    unsigned fullWins=0,quickWins=0,failedSegments=0,createFallback=0;
    unsigned nativeFinals=0,nativeOpens=0;
    bool start(double rate){
        if(!session.start())return false;
        tape.reset(rate);tape.waiting=true; staging.clear(); fault=0;fullWins=quickWins=failedSegments=createFallback=0;nativeFinals=nativeOpens=0;
        return true;
    }
    void flush(){
        if(staging.empty())return;
        if(auto p=streams.find(session.active);p!=streams.end()){
            if(relay)relay(session.gate.token,p->first,tape.hz,staging.data(),int(staging.size()));
            p->second.push(staging.data(),int(staging.size()));
        }
        staging.clear();
    }
    void close(){
        flush();
        int i=session.closeVoice();
        if(auto p=streams.find(i);p!=streams.end()){
            if(relay)relay(session.gate.token,p->first,tape.hz,nullptr,0);
            std::vector<float> pad(int(.24*tape.hz),0);
            if(!p->second.native)p->second.push(pad.data(),int(pad.size()));
            else if(!p->second.fastStatus)speech_push(p->second.fast,pad.data(),int(pad.size()));
            p->second.end(false);
        }
    }
    bool feed(std::span<const float> pcm){
        if(session.gate.phase!=Live)return false;
        bool resumed=false;
        tape.feed(pcm,[&](auto samples,bool restart){
            if(restart)resumed=true;
            if(session.active<0){
                if(std::all_of(samples.begin(),samples.end(),[](float sample){return sample==0;}))return;
                int slot=session.voice(tape.frames-(restart?samples.size():0));
                if(slot<0){session.incomplete=true;fault=2;return;}
                auto t=session.gate.token;
                auto full=preferred?preferred->create(t,slot,tape.hz):nullptr;
                auto native=full?preferred:nullptr;
                if(preferred&&!full)++createFallback;
                if(!full)full=speech_begin(t,slot,tape.hz,false);
                else ++nativeOpens;
                streams.emplace(slot,Pair{speech_begin(t,slot,tape.hz,true),full,0,0,{},{},native,false});
            }
            staging.insert(staging.end(),samples.begin(),samples.end());
            if(staging.size()>=tape.hz*.04)flush();
        });
        return resumed;
    }
    void typed(string s){
        if(session.gate.phase!=Live)return;
        if(!tape.typing && s.empty())return;
        close();
        tape.key();
        session.edit(std::move(s),tape.frames);
    }
    bool waiting(Token t,int slot)const{
        auto k=streams.find(slot);
        return session.gate.token==t&&k!=streams.end()&&k->second.signs;
    }
    unsigned signs(Token t,int slot,string_view stable,unsigned age){
        auto found=streams.find(slot);
        if(found==streams.end()||session.runs.size()!=1||stable.find('C')==stable.npos)return 0;
        auto &pair=found->second;
        auto &v=session.runs.front();
        bool open=!pair.fastStatus&&!pair.fullStatus&&pair.fast&&session.active<0;
        bool clean=!session.incomplete&&!v.typed&&!v.final&&session.edits.empty()&&session.useDictionary;
        unsigned wait=signBudget(session.gate,t,unsigned(slot),unsigned(session.runs.size()),pair.native,open,clean,possibleSigns(stable,v.support),age);
        if(wait){
            pair.signs=true;pair.fullStatus=1;pair.fullText=stable;
        }
        return wait;
    }
    bool receive(Token t,int slot,string stable,string tail,int status,void** comparison=nullptr,unsigned age=signLimit){
        if(t!=session.gate.token || !streams.contains(slot))return false;
        auto &pair=streams.at(slot);
        if(pair.signs){
            auto answer=signReply(status,age);
            if(answer==ContinueSigns)return false;
            if(answer==ReadSigns)session.runs[0].support=stable;
        }
        if(pair.native&&(status==0||status==1)&&!pair.fastStatus&&!pair.fullStatus&&unsigned(slot)<session.runs.size()&&session.edits.empty()){
            auto &v=session.runs[slot];
            if(!v.typed&&!v.final){
                bool symbol=stable.find('+')!=string::npos||tail.find('+')!=string::npos||stable.find("plus")!=string::npos||tail.find("plus")!=string::npos;
                if(symbol)v.support=strip(stable+" "+tail);
                else if(status==1||!tail.empty())v.support.clear();
            }
        }
        if((status==9||status==0)&&!previewAllowed(status==9,pair.native,pair.leading,pair.fastStatus,pair.fullStatus,!tail.empty()))return false;
        if(status==9){
            pair.leading=true;
            return session.hear(t,slot,"",std::move(tail),false);
        }
        if(status==0)return session.hear(t,slot,std::move(stable),std::move(tail),false);
        if(status<4){
            pair.fastStatus=status; pair.fastText=std::move(stable);
            if(!pair.leading&&!pair.fullStatus&&status==1)session.hear(t,slot,pair.fastText,"",false);
        }else if(status!=8){
            pair.fullStatus=status-4;pair.fullText=std::move(stable);
            if(pair.fullText.empty())pair.leading=false;
        }
        auto decision=decide(pair.fastStatus,pair.fullStatus,!pair.fastText.empty(),!pair.fullText.empty(),status==8);
        if(decision==Wait)return true;
        bool error=decision==Failed;
        fullWins+=decision==Full;quickWins+=decision==Quick;failedSegments+=error;
        if(error)fault=pair.fastStatus==3||pair.fullStatus==3?3:2;
        string text=decision==Full?pair.fullText:pair.fastText;
        if(error && unsigned(slot)<session.runs.size())text=session.runs[slot].value(false);
        if(pair.native&&decision==Full&&!text.empty())++nativeFinals;
        else if(unsigned(slot)<session.runs.size())session.runs[slot].support.clear();
        if(comparison&&!*comparison&&pair.native&&decision==Full&&(status==5||pair.signs)&&!pair.fastStatus&&
           session.gate.phase==Drain&&session.active<0&&slot==0&&session.runs.size()==1&&session.edits.empty())
            *comparison=std::exchange(pair.fast,nullptr);
        pair.drop();streams.erase(slot);
        return session.hear(t,slot,std::move(text),"",true,error);
    }
    Change finishIntent(bool exercise,bool text){
        auto &s=session;
        bool spoken=!s.runs.empty()&&!s.runs[0].typed&&s.runs[0].final&&!s.incomplete;
        auto c=finishChoice(s.gate,s.runs.size(),spoken,!s.edits.empty(),exercise,text,tape.stationary());
        s.gate=c.state;
        return c;
    }
    void seal(){close();session.apply(Seal,session.gate.token);}
    void abort(){
        session.apply(Cancel,session.gate.token);
        for(auto &k:streams)k.second.drop();
        streams.clear(); staging.clear();
    }
};
}
