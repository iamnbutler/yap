#pragma once
#include "gate.hpp"
namespace yap {
struct Cursor {
    Token token,offset,size;
    Token previous=0;
    unsigned probe=0;
    enum Phase : unsigned { Closed,Ready,Taken } state;
    bool begin(Token t,Token n){
        if(!n||t<=token||state!=Closed)return false;
        token=t;offset=previous=0;size=n;state=Ready;return true;
    }
    bool take(Token t,Token at,Token n){
        if(state!=Ready||t!=token||at!=offset||n!=size||at>=n)return false;
        state=Taken;probe=0;return true;
    }
    bool inspect(Token t,Token at,unsigned round){
        if(state!=Taken||t!=token||at!=offset||round!=probe||round>6)return false;
        ++probe;return true;
    }
    bool advance(Token t,Token at,Token to){
        if(state!=Taken||t!=token||at!=offset||to<=at||to>size)return false;
        previous=at;offset=to;state=to==size?Closed:Ready;probe=0;return true;
    }
    bool confirmOnce(Token t,unsigned retry){
        if(state!=Closed||!size||offset!=size||t!=token||retry>3||probe!=3-retry)return false;
        ++probe;return true;
    }
    void close(Token t){if(t==token)state=Closed;}
};
inline unsigned substitutionBit(unsigned short a,unsigned short b){
    if(a==b)return 0;
    if((a=='\''&&(b==0x2019||b==0x2018))||(b=='\''&&(a==0x2019||a==0x2018))||
       (a=='"'&&(b==0x201C||b==0x201D))||(b=='"'&&(a==0x201C||a==0x201D)))return 1;
    if((a==' '&&b==0x00A0)||(a==0x00A0&&b==' '))return 2;
    return 4;
}
inline unsigned combineMismatch(unsigned acc,unsigned short a,unsigned short b){
    unsigned bit=substitutionBit(a,b);
    return (acc|bit)&4u?4u:(acc|bit);
}
inline bool newSmartQuote(bool web,Token offset,Token sent,unsigned short a,unsigned short b){
    return web&&offset>=sent&&(a=='\''||a=='"')&&substitutionBit(a,b)==1;
}
inline bool contextualSmartQuote(bool enabled,unsigned short from,unsigned short to){
    return enabled&&from!=to&&(((from==39||from==0x2018||from==0x2019)&&(to==0x2018||to==0x2019))||
           ((from==34||from==0x201C||from==0x201D)&&(to==0x201C||to==0x201D)));
}
}
