#pragma once
namespace yap {
typedef unsigned long long Token;
enum Phase : unsigned { Idle, Live, Drain, Polish, Issued, Aborted };
enum Op : unsigned { Open, Attach, Seal, Settle, Cleaned, Cancel };
struct Gate { Token token; Phase phase; unsigned pending; };
struct Action { Token token; Op op; bool fresh; };
struct Change { Gate state; bool accepted; bool send; };
inline Change step(Gate g, Action e) {
    Change r = {g, false, false};
    if (e.op == Open) {
        if ((g.phase == Idle || g.phase == Issued || g.phase == Aborted) &&
            g.token != ~0ULL && e.token == g.token + 1) {
            r.state.token = e.token;
            r.state.phase = Live;
            r.state.pending = 0;
            r.accepted = true;
        }
        return r;
    }
    if (e.token != g.token) return r;
    switch (e.op) {
    case Attach:
        if (g.phase != Live || g.pending >= 4096) return r;
        ++r.state.pending;
        break;
    case Seal:
        if (g.phase != Live) return r;
        r.state.phase = g.pending ? Drain : Polish;
        break;
    case Settle:
        if (!e.fresh || (g.phase != Live && g.phase != Drain) || !g.pending) return r;
        --r.state.pending;
        if (g.phase == Drain && !r.state.pending) r.state.phase = Polish;
        break;
    case Cleaned:
        if (g.phase != Polish || g.pending) return r;
        r.send = true;
        r.state.phase = Issued;
        break;
    case Cancel:
        if (g.phase != Live && g.phase != Drain && g.phase != Polish) return r;
        r.state.phase = Aborted;
        r.state.pending = 0;
        break;
    default: return r;
    }
    r.accepted = true;
    return r;
}
constexpr unsigned soundBins=384;
inline bool shortEnvelope(Token bins){return bins>=12&&bins<=soundBins;}
inline bool levelSound(unsigned strong,unsigned run){return strong<3&&run<4;}
inline Change finishChoice(Gate g,Token slots,bool verbal,bool edited,bool exercise,bool text,bool steady){
    bool hold=g.phase==Polish&&!g.pending&&slots==1&&verbal&&!edited&&!exercise&&text&&steady;
    Action a={g.token,hold?Cancel:Cleaned,true};
    return step(g,a);
}
inline bool resumeStop(Gate g,Token t,Token pending,bool blocked){
    return blocked&&t&&pending==t&&t==g.token&&(g.phase==Drain||g.phase==Polish);
}
inline bool permit(Gate g, Token token, Token finishing, bool trusted, bool sameTarget, bool hidden, bool secure, bool nonempty, bool complete) {
    return g.token == token && g.phase == Issued && token == finishing && finishing && trusted && sameTarget && hidden && !secure && nonempty && complete;
}
inline bool acceptsVoice(Gate g, Token t, Token slot, Token length, bool typed, bool final) {
    return g.token == t && (g.phase == Live || g.phase == Drain) &&
           slot < length && !typed && !final;
}
enum Verdict : unsigned { Wait, Full, Quick, Failed };
inline Verdict decide(unsigned fast, unsigned full, bool hasFast, bool hasFull, bool expired) {
    if(full==1 && hasFull)return Full;
    if(!fast || (!full && !expired))return Wait;
    if(fast==1 && hasFast)return Quick;
    if(full==1 && fast==1)return Full;
    return Failed;
}
struct OptionTap { unsigned held; bool clean; };
inline bool releaseOption(OptionTap &tap, unsigned key, bool down, bool chord) {
    if (key==0) {
        if(chord)tap.clean=false;
        return false;
    }
    if(down){
        bool solo=tap.held==0 && !chord;
        tap.held=key;tap.clean=solo;return false;
    }
    bool fire=key==tap.held && !chord && tap.clean;
    tap.held=0;tap.clean=false;
    return fire;
}
inline unsigned rows(unsigned n){return n<5?5:n>6?6:n;}
const unsigned pitch=17,restHeight=232;
inline unsigned panelPoints(unsigned n){return restHeight+pitch*(rows(n)-rows(0));}
const unsigned bodyWidth=526,loopWidth=17;
inline unsigned caseWidth(){return bodyWidth+loopWidth;}
inline unsigned editHorizon(Token pos,Token count,bool trailing,bool samePrefix,bool matches,bool anchored){
    if(pos>=count)return 0;
    if(matches&&(samePrefix||(trailing&&anchored)))return 1;
    if(!samePrefix||!trailing)return 0;
    unsigned cap=pos?3u:5u;
    return count-pos<cap?unsigned(count-pos):cap;
}
inline bool canEdit(Gate g, Token t, Token size,Token lo,Token hi){
    return g.phase==Live && g.token==t && lo<=hi && hi<=size;
}
inline bool canFollow(Gate g,Token epoch,Token slot,Token size,bool literal,bool edited,bool complete,bool nonempty,bool fresh){
    return (g.phase==Live||g.phase==Drain) && g.token==epoch && slot<size && !literal && !edited && !complete && nonempty && fresh;
}
inline bool joinable(Token x,Token y,Token matched,Token adjacent){
    if(!x||!y||!matched||!adjacent||matched>x||matched>y||adjacent>matched)return false;
    if(x==y&&matched==x)return true;
    Token longer=x>y?x:y;
    return adjacent>=2 && matched>=3 && matched>=(longer<14?(longer+1)/2:7);
}
inline bool anchored(Token n,Token m,Token hits,Token gap) {
    if(!n||!m||hits>n||hits>m||gap>4)return false;
    return hits>=n-n/3 && hits>=m-m/3 && (hits>=3||(n==m&&hits==n));
}
inline bool patchAllowed(unsigned hits,unsigned run,bool sameLetters,bool similar,bool ambiguous,bool technical,bool distinctive,bool hazard){
    if(hazard || (ambiguous&&!technical) || run>hits || hits>10 || run>5)return false;
    if(sameLetters)return hits||(!ambiguous&&distinctive);
    if(!similar)return false;
    Token size=hits+1;
    return joinable(size,size,hits,run)&&anchored(size,size,hits,1);
}
inline bool compareReading(Token pin,Token source,unsigned prompt,unsigned index,bool visible,bool eligible,bool scored){
    return pin!=0&&pin==source&&prompt<50&&index==0&&visible&&eligible&&!scored;
}
enum class Receipt { Drop, Listen, Score };
constexpr unsigned scoreLimit=2000000;
inline Receipt remoteReading(Gate g,Token pinned,unsigned line,bool visible,bool consent,bool clean,bool recorded,
    bool sealed,bool identified,bool committed,bool completed,unsigned age){
    if(g.phase!=Issued||!compareReading(pinned,g.token,line,0,visible,clean,recorded)
        ||!consent||!sealed||age>=scoreLimit)return Receipt::Drop;
    if((committed||completed)&&!identified)return Receipt::Drop;
    return committed&&completed?Receipt::Score:Receipt::Listen;
}
inline bool sealedReading(unsigned segments,unsigned pending,bool partial,bool writing,bool committed,bool waiting){
    return segments==1&&pending==0&&!partial&&!writing&&(committed!=waiting);
}
enum class CheckResult { Outside,Score,Drop };
inline CheckResult review(Token pinned,Token take,unsigned id,bool shown,bool issued){
    if(!pinned)return CheckResult::Outside;
    if(pinned!=take||id>=50||!shown||!issued)return CheckResult::Drop;
    return CheckResult::Score;
}
inline unsigned brandGap(Token width,Token product,Token host,bool finished,bool scope,bool known,bool literal,bool agreed){
    if(!agreed||!finished||!scope||!known||literal||product<3||product>24||host<3||host>24)return 0;
    if(width==product+2)return 1;
    return width==product+2+host?2:0;
}
inline bool personalTerm(bool spoken,bool protectedSpan,bool sameDigits,bool personal,bool alias,bool scoped,bool ordinary){
    return spoken&&!protectedSpan&&sameDigits&&scoped&&(alias?personal:!ordinary);
}
constexpr unsigned signLimit=96000;
inline unsigned signBudget(Gate g,Token token,unsigned slot,unsigned runs,bool local,bool available,bool clean,bool unresolved,unsigned age){
    return g.token==token && g.phase==Drain && g.pending==1 && slot==0 && runs==1 &&
        local && available && clean && unresolved && age<signLimit?signLimit-age:0;
}
enum SignReply { ContinueSigns, CloseSigns, ReadSigns };
inline SignReply signReply(int status,unsigned age){
    if(status==1&&age<signLimit)return ReadSigns;
    return status==1||status==2||status==3||status==8?CloseSigns:ContinueSigns;
}
inline bool plusEvidence(bool letter,bool completed,bool exactPlus,bool collision,unsigned hits,bool protectedSpan){
    return letter&&completed&&exactPlus&&!collision&&hits>=2&&hits<=10&&!protectedSpan;
}
inline bool previewAllowed(bool primary,bool installed,bool leading,bool fastDone,bool fullDone,bool nonempty){
    if(primary)return installed&&!fullDone&&nonempty;
    return !fastDone&&!leading;
}
enum WordAction { Retain, Omit, RemoveComma, MoveStop };
inline WordAction wordAction(bool quoted,bool filler,bool repeated,char preceding,char last){
    if(quoted||(!filler&&!repeated))return Retain;
    bool end=preceding=='.'||preceding=='?'||preceding=='!';
    if(!filler&&end)return Retain;
    if(!preceding||end)return Omit;
    if(last=='.'||last=='?'||last=='!')return MoveStop;
    if(preceding==','&&(repeated||last==','))return RemoveComma;
    return Omit;
}
inline unsigned choose(bool typed, bool cleaned) { return typed ? 0 : cleaned ? 2 : 1; }
}
