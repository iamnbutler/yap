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
        if(state!=Taken||t!=token||at!=offset||round!=probe||round>3)return false;
        ++probe;return true;
    }
    bool advance(Token t,Token at,Token to){
        if(state!=Taken||t!=token||at!=offset||to<=at||to>size)return false;
        previous=at;offset=to;state=to==size?Closed:Ready;return true;
    }
    void close(Token t){if(t==token)state=Closed;}
};
}
