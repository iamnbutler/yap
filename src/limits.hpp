#pragma once
namespace yap {
constexpr unsigned long long stopped=1ULL<<63,spill=1ULL<<62;
constexpr unsigned long long indexMask=0x3fffffffffffffffULL;
inline bool fits(unsigned long long read,unsigned long long write,unsigned n,unsigned capacity){
    return n && read<=write && write<spill && write-read<=capacity && n<=capacity-(write-read) && n<spill-write;
}
inline bool canResume(unsigned heard,unsigned strong,bool contrast){
    unsigned bits=heard&4095u,streak=bits&strong;
    unsigned five=streak&(streak>>1)&(streak>>2)&(streak>>3)&(streak>>4);
    if(!contrast||!five)return false;
    unsigned first=five&(~five+1u);
    return (bits&~(first*31u))!=0;
}
inline bool startSpeech(unsigned windows,unsigned recent,bool pitch,bool low,bool contrast,unsigned rise,unsigned build,unsigned lasting,unsigned steady){
    if(windows<6||!(recent&1023u))return false;
    if(pitch&&(build||rise>=3)&&rise>=2)return true;
    if(low&&(steady>=4||(build>=3&&rise>=3&&lasting>=10))&&contrast)return true;
    return rise>=5&&lasting>=12;
}
struct AudioWindow { unsigned offset,length,first; bool valid; };
inline AudioWindow clips(unsigned base,unsigned stored,unsigned end){
    AudioWindow none={0,0,0,false};
    if(base>10000000||stored>150000||end<320||end<base||end-base>stored)return none;
    unsigned first=end<=107520?0:(end-107520+1279)/1280;
    unsigned pos=first*1280;
    if(pos<base||pos>=end)return none;
    AudioWindow valid={pos-base,end-pos,first,true};return valid;
}
constexpr unsigned openingSamples=14u*1280, leadSamples=4u*1280;
inline bool predictorHit(unsigned saved,unsigned symbol,bool sameH,bool sameC){
    return saved==symbol&&symbol<=1024&&sameH&&sameC;
}
inline unsigned predictorIndex(unsigned emitted,unsigned symbol){
    return ((emitted&7u)+unsigned(symbol!=1024))&7u;
}
constexpr unsigned spectrumRows=672;
inline bool openSpectra(unsigned accepted,unsigned until,bool final){
    return !final&&accepted>=openingSamples&&until>accepted;
}
inline unsigned spectrumHop(unsigned first,unsigned frames,unsigned index){
    if(first>8000||frames>spectrumRows||frames<4||index<2||index>=frames-1)return 0;
    return first*8+index;
}
inline bool tryLead(unsigned base,unsigned stored,unsigned end,bool final,bool early){
    return !base && !final && !early && end==openingSamples && stored>=end && stored<=openingSamples+16000;
}
inline bool useLead(bool oldWord,bool firstWord,bool disagree,bool confirmed,bool context,bool nextFirst,bool nextSecond,unsigned before,unsigned after){
    return oldWord && firstWord && disagree && confirmed && context && (nextFirst || nextSecond)
        && before>=7 && before<=81 && after==before+4;
}
enum Preview { FixedWords, KeepWords, LongerDraft };
inline Preview previewChoice(unsigned long long fixed,unsigned long long shown,unsigned long long draft,bool aligned,bool final){
    if(final)return FixedWords;
    bool keep=aligned&&shown>=fixed;
    if(draft>fixed&&(!keep||draft>shown))return LongerDraft;
    return keep?KeepWords:FixedWords;
}
struct DecodeWindow { unsigned start,stop,next; bool valid; };
inline DecodeWindow decodeWindow(unsigned first,unsigned decoded,unsigned n,bool final,bool tentative){
    DecodeWindow none={0,0,0,false};
    unsigned hold=final||tentative?0:7;
    if(n>85||n<hold||first>8000||decoded<first||decoded-first>n-hold|| (final&&tentative))return none;
    DecodeWindow valid={decoded-first,n-hold,tentative?decoded:first+(n-hold),true};return valid;
}
}
