#include "gate.hpp"
#include "cursor.hpp"
#include "option.hpp"
#include "limits.hpp"
using namespace yap;
extern unsigned nondet_uint();
extern Token nondet_ull();
extern bool nondet_bool();
bool inv(Gate g) {
    return g.phase <= Aborted && g.pending <= 4096 &&
      (g.phase == Idle ? g.token == 0 : g.token > 0) &&
      (g.phase == Live || (g.phase == Drain ? g.pending != 0 : g.pending == 0));
}
#define claim(x) __CPROVER_assert((x), #x)
int main() {
    Gate start = {0, Idle, 0};
    claim(inv(start));
    OptionTap tap={nondet_uint(),nondet_bool()};
    unsigned held=tap.held;
    bool solo=tap.clean;
    unsigned key=nondet_uint();
    bool down=nondet_bool(), chord=nondet_bool();
    bool fire=releaseOption(tap,key,down,chord);
    claim(!fire || (key && key==held && !down && !chord && solo));
    claim(!key || key!=held || down || chord || !solo || fire);
    claim(!chord || !tap.clean);
    claim(!fire || !tap.held);
    {
        unsigned said=nondet_uint(),strong=nondet_uint(),run=0,total=0;
        bool loud=nondet_bool(),streak=false;
        for(unsigned i=0;i<12;i++){
            bool active=(said>>i)&1u;
            if(active)++total;
            if(active&&((strong>>i)&1u))++run;
            else run=0;
            if(run>=5)streak=true;
        }
        claim(canResume(said,strong,loud)==(streak&&total>=6&&loud));
        unsigned windows=nondet_uint(),mask=nondet_uint(),rises=nondet_uint(),build=nondet_uint(),duration=nondet_uint(),flat=nondet_uint();
        bool pitch=nondet_bool(),low=nondet_bool();
        bool begin=startSpeech(windows,mask,pitch,low,loud,rises,build,duration,flat);
        bool shaped=pitch&&(rises>=3||(rises==2&&build!=0));
        bool stable=low&&loud&&(flat>3||(duration>9&&build>2&&rises>2));
        bool varied=duration>11&&rises>4;
        claim(!begin||(windows>5&&mask%1024!=0));
        claim(!begin||shaped||stable||varied);
        claim(windows<6||!(mask%1024)||(!shaped&&!stable&&!varied)||begin);
    }
    unsigned count=nondet_uint();
    claim(rows(count)>=5 && rows(count)<=6);
    claim(count>=5 || rows(count)==5);
    claim(count<5 || count>6 || rows(count)==count);
    claim(count<=6 || rows(count)==6);
    claim((rows(count)==5)==(count<=5));
    claim((rows(count)==6)==(count>=6));
    claim(panelPoints(count)==(count<6?232u:249u));
    claim(panelPoints(count)-rows(count)*pitch==147u);
    claim(caseWidth()==543u&&bodyWidth==526u&&loopWidth==17u);
    unsigned fast=nondet_uint(), full=nondet_uint();
    bool hasFast=nondet_bool(),hasFull=nondet_bool(),expired=nondet_bool();
    Verdict answer=decide(fast,full,hasFast,hasFull,expired);
    claim(answer!=Full || full==1);
    claim(answer!=Quick || (fast==1 && hasFast));
    claim(answer!=Quick || (full!=1 || !hasFull));
    claim(answer!=Quick || full!=0 || expired);
    claim(full!=1 || !hasFull || answer==Full);
    claim(fast!=1 || !hasFast || full!=0 || !expired || answer==Quick);
    claim(fast<=1 || full<=1 || answer==Failed);
    unsigned p = nondet_uint(), o = nondet_uint();
    __CPROVER_assume(p <= Aborted && o <= Cancel);
    Gate g = {nondet_ull(), (Phase)p, nondet_uint()};
    Action a = {nondet_ull(), (Op)o, nondet_bool()};
    {
        unsigned strong=nondet_uint(),streak=nondet_uint();
        Token bins=nondet_ull(),slots=nondet_ull();
        claim(shortEnvelope(bins)==(bins>=12&&bins<=384));
        claim(levelSound(strong,streak)==(strong<=2&&streak<=3));
        bool spoken=nondet_bool(),corrected=nondet_bool(),exercise=nondet_bool(),text=nondet_bool(),steady=nondet_bool();
        Change release=finishChoice(g,slots,spoken,corrected,exercise,text,steady);
        bool ready=g.phase==Polish&&!g.pending;
        claim(release.accepted==ready);
        claim(release.state.token==g.token);
        claim(!release.send||(ready&&release.state.phase==Issued));
        claim(!ready||release.send||release.state.phase==Aborted);
        claim(!ready||slots!=1||!spoken||corrected||exercise||!text||!steady||!release.send);
        claim(!ready||release.send||(slots==1&&spoken&&text&&steady&&!exercise&&!corrected));
        Change replay=finishChoice(release.state,slots,spoken,corrected,exercise,text,false);
        claim(!ready||(!replay.accepted&&!replay.send));
        claim(!ready||release.send||!permit(release.state,g.token,g.token,true,true,true,false,true,true));
    }
    __CPROVER_assume(inv(g));
    {
    Press keypress={static_cast<Trigger>(nondet_uint()%5u),nondet_ull()};
    unsigned elapsed=nondet_uint();
    bool valid=nondet_bool(),up=nondet_bool(),demo=nondet_bool();
    Effect act=optionStep(keypress,g,valid,up,elapsed,demo);
    bool current=keypress.token==g.token;
    bool idle=g.phase==Idle||g.phase==Issued||g.phase==Aborted;
    bool armed=keypress.state==Trigger::Start;
    bool heldOpen=keypress.state==Trigger::Pressed;
    bool latched=keypress.state==Trigger::End;
    bool record=act==Effect::Tap||act==Effect::Begin;
    claim(act==Effect::None||current);
    claim(act!=Effect::Send||(up&&valid&&g.phase==Live&&!demo));
    claim(act!=Effect::Send||latched||(heldOpen&&elapsed>=300));
    claim(act!=Effect::Cancel||(heldOpen&&g.phase==Live&&!valid&&!demo));
    claim(valid||act==Effect::Cancel||act==Effect::None);
    claim(!record||(valid&&current&&!demo&&idle&&armed));
    claim(!record||(up?elapsed<300:elapsed>=300));
    claim(act!=Effect::Latch||(up&&heldOpen&&g.phase==Live&&elapsed<300&&valid&&!demo));
    claim(act!=Effect::ClosePreview||(keypress.state==Trigger::Preview&&demo&&up&&valid));
    claim(act!=Effect::Late||(up&&elapsed>=300&&armed&&idle&&valid&&!demo));
    claim(!current||!armed||!idle||!valid||demo||!up||elapsed>=300||act==Effect::Tap);
    claim(!current||!armed||!idle||!valid||demo||up||elapsed<300||act==Effect::Begin);
    claim(!current||!heldOpen||g.phase!=Live||valid||demo||act==Effect::Cancel);
    claim(!current||!heldOpen||g.phase!=Live||!valid||demo||!up||elapsed<300||act==Effect::Send);
    claim(!current||!latched||g.phase!=Live||!valid||demo||!up||act==Effect::Send);
    }
    {
        Cursor c;c.token=nondet_ull();c.offset=nondet_ull();c.size=nondet_ull();c.state=static_cast<Cursor::Phase>(nondet_uint()%3u);
        __CPROVER_assume(c.state==Cursor::Closed||(c.token&&c.offset<c.size));
        Token t=nondet_ull(),at=nondet_ull(),len=nondet_ull(),end=nondet_ull();
        c.probe=nondet_uint();
        c.previous=nondet_ull();
        Cursor d=c;
        unsigned round=nondet_uint();
        bool entered=d.inspect(t,at,round);
        claim(entered==(c.state==Cursor::Taken&&t==c.token&&at==c.offset&&round==c.probe&&round<=6));
        claim(d.probe==(entered?round+1:c.probe));
        claim(c.token==d.token&&c.offset==d.offset&&c.size==d.size&&c.state==d.state);
        if(entered){
            bool duplicate=d.inspect(t,at,round);claim(!duplicate);
        }
        d=c;
        bool ok=d.begin(t,len);
        claim(ok==(c.state==Cursor::Closed&&t>c.token&&len>0));
        claim(!ok||(d.token==t&&d.offset==0&&d.size==len&&d.state==Cursor::Ready));
        claim(ok||(c.token==d.token&&c.offset==d.offset&&c.size==d.size&&c.state==d.state));
        d=c;
        bool accepted=d.take(t,at,len);
        claim(accepted==(c.state==Cursor::Ready&&c.token==t&&at==c.offset&&len==c.size));
        claim(d.state==(accepted?Cursor::Taken:c.state));
        claim(c.token==d.token&&c.offset==d.offset&&c.size==d.size);
        if(accepted){
            claim(d.probe==0);
            bool again=d.take(t,at,len);
            claim(!again);
            bool overwrite=d.begin(nondet_ull(),nondet_ull());
            claim(!overwrite);
        }
        d=c;
        bool sent=d.advance(t,at,end);
        claim(sent==(c.state==Cursor::Taken&&c.token==t&&at==c.offset&&end>at&&end<=c.size));
        claim(d.token==c.token&&d.size==c.size);
        claim(sent||(d.state==c.state&&d.offset==c.offset));
        if(sent){
            claim(d.offset==end&&d.offset>c.offset);
            claim(d.previous==at);
            claim(d.probe==0);
            claim(d.state==(end==c.size?Cursor::Closed:Cursor::Ready));
            bool stale=d.take(t,at,c.size);
            claim(!stale);
            bool replay=d.advance(t,at,end);
            claim(!replay);
        }
        d=c;d.close(t);
        claim(d.state==(t==c.token?Cursor::Closed:c.state));
        bool reopened=d.begin(c.token,len);
        claim(!reopened);
        d=c;
        d.state=static_cast<Cursor::Phase>(nondet_uint()%3u);
        bool isClosed=d.state==Cursor::Closed;
        bool confirmed=d.confirmOnce(t,round);
        claim(confirmed==(isClosed&&c.size!=0&&c.offset==c.size&&c.token==t&&round<4&&c.probe==3-round));
        claim(d.probe==(confirmed?c.probe+1:c.probe));
        if(confirmed){bool repeat=d.confirmOnce(t,round);claim(!repeat);}
        unsigned short ca=static_cast<unsigned short>(nondet_uint()),cb=static_cast<unsigned short>(nondet_uint());
        unsigned bit=substitutionBit(ca,cb);
        bool eq=ca==cb;
        bool typo=(ca=='\''&&(cb==0x2019||cb==0x2018))||(cb=='\''&&(ca==0x2019||ca==0x2018))||
                  (ca=='"'&&(cb==0x201C||cb==0x201D))||(cb=='"'&&(ca==0x201C||ca==0x201D));
        bool nbsp=(ca==' '&&cb==0x00A0)||(ca==0x00A0&&cb==' ');
        claim(bit==(eq?0u:typo?1u:nbsp?2u:4u));
        claim(substitutionBit(ca,cb)==substitutionBit(cb,ca));
        bool web=nondet_bool();
        bool smart=newSmartQuote(web,at,c.previous,ca,cb);
        bool forward=(ca==39&&(cb==8216||cb==8217))||(ca==34&&(cb==8220||cb==8221));
        claim(smart==(web&&at>=c.previous&&forward));
        bool contextual=contextualSmartQuote(web,ca,cb);
        bool turn=(ca==8216&&cb==8217)||(ca==8217&&cb==8216)||
                  (ca==8220&&cb==8221)||(ca==8221&&cb==8220);
        claim(contextual==(web&&(forward||turn)));
        unsigned acc=nondet_uint()%5u;
        unsigned next=combineMismatch(acc,ca,cb);
        claim(next<=4u);
        claim(acc!=4u||next==4u);
        claim(bit!=4u||next==4u);
        claim(next==4u||next==(acc|bit));
    }

    Change c = step(g,a);
    Gate n = c.state;
    claim(inv(n));
    claim(n.token >= g.token);
    claim(c.accepted || (n.token == g.token && n.phase == g.phase && n.pending == g.pending));
    claim(a.op == Open || a.token == g.token || !c.accepted);
    claim(a.op != Settle || a.fresh || !c.accepted);
    claim(!c.send || (a.token == g.token && g.phase == Polish && g.pending == 0 && a.op == Cleaned && n.phase == Issued));
    claim(g.phase != Issued || n.token > g.token || (n.phase == Issued && !c.send));
    claim(g.phase != Aborted || n.token > g.token || (n.phase == Aborted && !c.send));
    claim(a.op != Cancel || !c.accepted || n.phase == Aborted);
    claim(g.phase != Live || a.op != Seal || a.token != g.token || (c.accepted && n.phase == (g.pending ? Drain : Polish)));
    claim(g.phase != Drain || a.op != Settle || !a.fresh || a.token != g.token || (c.accepted && n.pending + 1 == g.pending));
    claim(g.phase != Polish || a.op != Cleaned || a.token != g.token || c.send);
    bool trust = nondet_bool(), target = nondet_bool(), text = nondet_bool(), ok = nondet_bool();
    Token finishing=nondet_ull();
    bool hidden=nondet_bool(),secure=nondet_bool();
    bool authorized=permit(g,a.token,finishing,trust,target,hidden,secure,text,ok);
    claim(authorized == (g.token==a.token && g.phase==Issued && trust && target && text && ok && finishing==a.token && hidden && !secure));
    {
        bool quoted=nondet_bool(),filler=nondet_bool(),repeated=nondet_bool();
        char prev=char(nondet_uint()),last=char(nondet_uint());
        auto op=wordAction(quoted,filler,repeated,prev,last);
        bool closed=prev=='?'||prev=='.'||prev=='!';
        bool punctuation=last=='!'||last=='.'||last=='?';
        claim(!quoted||op==Retain);
        claim(op==Retain||filler||repeated);
        claim(op!=RemoveComma||prev==',');
        claim(op!=MoveStop||(prev&&punctuation&&!closed));
        claim(!closed||filler||op==Retain);
        claim(quoted||!filler||op!=Retain);
        claim(quoted||!prev||closed||!punctuation||(!filler&&!repeated)||op==MoveStop);
        claim(quoted||prev!=','||(!repeated&&(!filler||last!=','))||punctuation||op==RemoveComma);
    }
    bool typed = nondet_bool();
    claim((choose(typed,ok) == 0) == typed);
    Token i=nondet_ull(), len=nondet_ull();
    bool edited=nondet_bool(),done=nondet_bool(),updated=nondet_bool();
    bool follow=canFollow(g,a.token,i,len,typed,edited,done,text,updated);
    claim(!follow || (g.phase==Live||g.phase==Drain));
    claim(!follow || (a.token==g.token&&i<len&&!typed&&!edited&&!done&&text&&updated));
    claim(g.phase!=Live||a.token!=g.token||i>=len||typed||edited||done||!text||!updated||follow);
    Token match=nondet_ull(),adj=nondet_ull();
    bool combine=joinable(i,len,match,adj);
    claim(!combine || (match&&adj&&adj<=match&&match<=i&&match<=len));
    claim(!combine || (i==len&&match==len) || (match>=3&&adj>=2));
    claim(!combine || (i<14&&len<14) || match>=7);
    claim(!i||i!=len||match!=i||!adj||adj>match||combine);
    bool anchoredPair=anchored(i,len,match,adj);
    claim(!anchoredPair || (i && len && match<=i && match<=len && adj<=4));
    claim(!anchoredPair || (match>=i-i/3 && match>=len-len/3));
    claim(!anchoredPair || (match>=3 || (i==len && i==match)));
    claim(!i||!len||match!=i||i!=len||adj>4||anchoredPair);
    Token assigned=nondet_ull(),currentID=nondet_ull();
    unsigned line=nondet_uint();
    bool showing=nondet_bool(),issued=nondet_bool();
    auto route=review(assigned,currentID,line,showing,issued);
    claim((route==CheckResult::Outside)==!assigned);
    claim((route==CheckResult::Score)==(assigned&&assigned==currentID&&line<50&&showing&&issued));
    claim(!assigned||assigned==currentID||route==CheckResult::Drop);
    unsigned segment=nondet_uint();
    bool validPair=nondet_bool(),recorded=nondet_bool();
    bool compare=compareReading(assigned,currentID,line,segment,showing,validPair,recorded);
    claim(!compare||(assigned&&assigned==currentID&&line<50));
    claim(!compare||(!segment&&showing&&validPair&&!recorded));
    claim(!compare||!compareReading(assigned,currentID,line,segment,showing,validPair,true));
    claim(!assigned||assigned!=currentID||line>=50||segment||!showing||!validPair||recorded||compare);
    {
        bool signedIn=nondet_bool(),sealed=nondet_bool(),known=nondet_bool(),acked=nondet_bool(),whole=nondet_bool();
        unsigned elapsed=nondet_uint();
        Receipt x=remoteReading(g,assigned,line,showing,signedIn,validPair,recorded,sealed,known,acked,whole,elapsed);
        bool accepted=x!=Receipt::Drop;
        claim(!accepted||(g.phase==Issued&&g.token==assigned&&assigned!=0&&line<50));
        claim(!accepted||(showing&&signedIn&&validPair&&!recorded&&sealed&&elapsed<2000000));
        claim(!accepted||known||(!acked&&!whole));
        claim(x!=Receipt::Score||(known&&acked&&whole));
        claim(x!=Receipt::Listen||!acked||!whole);
        claim(remoteReading(g,assigned,line,showing,signedIn,validPair,true,sealed,known,acked,whole,elapsed)==Receipt::Drop);
        bool valid=g.phase==Issued&&assigned&&g.token==assigned&&line<50&&showing&&signedIn&&validPair&&!recorded
            &&sealed&&elapsed<2000000&&(known||(!acked&&!whole));
        claim(!valid||accepted);
        claim(!valid||!whole||!acked||x==Receipt::Score);
        claim(!valid||(whole&&acked)||x==Receipt::Listen);
        bool partial=nondet_bool(),writing=nondet_bool(),waiting=nondet_bool();
        bool tail=sealedReading(line,segment,partial,writing,acked,waiting);
        claim(!tail||(line==1&&segment==0&&!partial&&!writing));
        claim(!tail||((acked||waiting)&&!(acked&&waiting)));
        claim(line!=1||segment||partial||writing||acked==waiting||tail);
    }
    unsigned hits=nondet_uint(),run=nondet_uint();
    bool amb=nondet_bool(),tech=nondet_bool(),special=nondet_bool(),same=nondet_bool(),near=nondet_bool(),risk=nondet_bool();
    bool patch=patchAllowed(hits,run,same,near,amb,tech,special,risk);
    claim(!patch || (!risk && (!amb||tech)));
    claim(!patch || (run<=hits && hits<=10 && run<=5));
    claim(!patch || same || (run>=2 && hits>=3));
    claim(!patch || same || near);
    claim(!patch || hits || (same&&!amb&&special));
    claim(risk||hits!=6||run!=3||amb||!near||patch);
    unsigned cap=nondet_uint(),samples=nondet_uint();
    claim(indexMask+1==spill && (spill<<1)==stopped);
    bool capture=fits(i,len,samples,cap);
    claim(!capture || (i<=len && len<spill && samples && samples<=cap));
    claim(!capture || (len+samples<spill && len+samples-i<=cap));
    claim(!capture || (len&~indexMask)==0u);
    claim(!cap||i!=len||samples!=cap||len>spill-1-cap||capture);
    claim(!samples||i>=spill||len!=i||i>=spill-samples||samples>cap||capture);
    bool voice=nondet_bool(),closed=nondet_bool(),digits=nondet_bool(),custom=nondet_bool(),alias=nondet_bool();
    bool ordinary=nondet_bool();
    {
        Token width=nondet_ull(),name=nondet_ull(),dest=nondet_ull();
        bool final=nondet_bool(),known=nondet_bool(),literal=nondet_bool(),agree=nondet_bool();
        unsigned gap=brandGap(width,name,dest,final,tech,known,literal,agree);
        claim(gap<=2);
        claim(!gap||agree);
        claim(!gap||final);
        claim(!gap||tech);
        claim(!gap||known);
        claim(!gap||!literal);
        claim(!gap||(name>=3&&dest>=3&&name<=24&&dest<=24));
        claim(!gap||name<width);
        claim(gap!=1||width-name==2);
        claim(gap!=2||name+2<width);
        claim(gap!=2||width-name-2==dest);
        bool allowed=final&&tech&&known&&!literal&&agree&&name>=3&&name<=24&&dest>=3&&dest<=24;
        claim(!allowed||width!=name+2||gap==1);
        claim(!allowed||width!=name+2+dest||gap==2);
    }
    bool term=personalTerm(voice,risk,digits,custom,alias,tech,ordinary);
    claim(!term||(voice&&!risk&&digits&&tech));
    claim(!term||!alias||custom);
    claim(!term||!ordinary||alias);
    claim(!voice||risk||!digits||!tech||!custom||!alias||term);
    claim(!voice||risk||!digits||!tech||alias||ordinary||term);
    claim(!personalTerm(false,risk,digits,custom,alias,tech,ordinary));
    claim(!personalTerm(voice,true,digits,custom,alias,tech,ordinary));
    claim(!personalTerm(voice,risk,digits,custom,false,tech,true));
    {
        Gate g={nondet_ull(),Phase(nondet_uint()),nondet_uint()};
        Token t=nondet_ull();
        unsigned slot=nondet_uint(),runs=nondet_uint(),age=nondet_uint();
        bool local=nondet_bool(),free=nondet_bool(),clean=nondet_bool(),unresolved=nondet_bool();
        Token closing=nondet_ull();
        bool released=resumeStop(g,t,closing,free);
        claim(!released||(t!=0&&g.token==t&&closing==t&&free));
        claim(!released||(g.phase==Drain||g.phase==Polish));
        claim(!t||g.token!=t||closing!=t||!free||(g.phase!=Drain&&g.phase!=Polish)||released);
        claim(!resumeStop(g,t,closing,false));
        unsigned wait=signBudget(g,t,slot,runs,local,free,clean,unresolved,age);
        claim(!wait||(g.token==t&&g.phase==Drain&&g.pending==1&&slot==0&&runs==1));
        claim(!wait||(local&&free&&clean&&unresolved&&age<96000));
        claim(!wait||wait==96000-age);
        claim(g.token!=t||g.phase!=Drain||g.pending!=1||slot||runs!=1||!local||!free||!clean||!unresolved||age>=96000||wait);
        int status=int(nondet_uint());
        SignReply reply=signReply(status,age);
        claim((reply==ReadSigns)==(status==1&&age<96000));
        claim((reply==ContinueSigns)==(status!=1&&status!=2&&status!=3&&status!=8));
        claim(!wait||signReply(1,age+wait)==CloseSigns);
    }
    bool plus=plusEvidence(voice,closed,same,amb,hits,risk);
    claim(!plus||(voice&&closed&&same&&!amb&&!risk&&hits>=2&&hits<=10));
    claim(!voice||!closed||!same||amb||risk||hits<2||hits>10||plus);
    bool primary=nondet_bool(),installed=nondet_bool(),leading=nondet_bool();
    bool allow=previewAllowed(primary,installed,leading,hasFast,hasFull,text);
    claim(!allow||!primary||(installed&&!hasFull&&text));
    claim(!allow||primary||(!hasFast&&!leading));
    claim(!primary||!installed||hasFull||!text||allow);
    claim(primary||hasFast||leading||allow);
    unsigned base=nondet_uint(),stored=nondet_uint(),through=nondet_uint();
    AudioWindow w=clips(base,stored,through);
    claim(!w.valid || (base<=10000000 && stored<=150000 && w.length>=320 && w.length<=107520));
    claim(!w.valid || (w.offset<=stored && w.length<=stored-w.offset));
    claim(!w.valid || (base+w.offset+w.length==through && base+w.offset==1280*w.first));
    claim(!w.valid || !w.first || w.length>107520-1280);
    claim(base||through>107520||through<320||through>stored||stored>150000||w.valid);
    unsigned left=nondet_uint(),seen=nondet_uint(),size=nondet_uint();
    DecodeWindow d=decodeWindow(left,seen,size,done,primary);
    claim(!d.valid || (d.start<=d.stop && d.stop<=size && size<=85));
    claim(!d.valid || (d.start+left==seen && d.next>=seen));
    claim(!d.valid || (primary?d.next==seen:d.next==left+d.stop));
    claim(!d.valid || d.stop+(primary||done?0:7)==size);
    claim(!d.valid || !done || !primary);
    claim(left>8000 || size>85 || seen!=left || size<7 || (done&&primary) || d.valid);
    {
        bool sameH=nondet_bool(),sameC=nondet_bool();
        bool hit=predictorHit(left,size,sameH,sameC);
        claim(!hit||(size<1025&&left==size));
        claim(!hit||(sameH&&sameC));
        claim(left!=size||left>=1025||!sameH||!sameC||hit);
        unsigned cell=predictorIndex(seen,size);
        claim(cell<8);
        claim(size!=1024||cell==seen%8);
        claim(size==1024||cell==((seen%8)+1)%8);
    }
    unsigned hop=spectrumHop(left,size,seen);
    claim(!hop||(left<=8000&&size<=672&&size>=4&&seen>=2&&seen<size-1));
    claim(hop||left>8000||size>672||size<4||seen<2||seen>=size-1);
    claim(!hop||(hop>=2&&hop<=64670&&hop==8*left+seen));
    claim(!hop||(hop*160>=1280*left+201&&hop*160+200<=1280*left+160*size));
    unsigned origin=nondet_uint(),rowCount=nondet_uint(),sample=nondet_uint();
    unsigned otherHop=spectrumHop(origin,rowCount,sample);
    claim(!hop||hop!=otherHop||1280*left+seen*160==1280*origin+sample*160);
    bool cacheOn=openSpectra(seen,through,done);
    claim(!cacheOn||(!done&&seen>=17920&&through>seen));
    claim(done||seen<17920||through<=seen||cacheOn);
    claim(!cacheOn||!tryLead(base,stored,through,done,primary));
    bool eligible=tryLead(base,stored,through,done,primary);
    claim(!eligible || (base==0&&!done&&!primary&&through==17920&&through<=stored&&stored<=33920));
    claim(!eligible || (stored+leadSamples<=150000&&through+leadSamples==23040));
    claim(base||done||primary||through!=17920||stored<17920||stored>33920||eligible);
    bool oldWord=nondet_bool(),firstWord=nondet_bool(),disagree=nondet_bool(),confirmed=nondet_bool();
    bool context=nondet_bool(),nextFirst=nondet_bool(),nextSecond=nondet_bool();
    bool shifted=useLead(oldWord,firstWord,disagree,confirmed,context,nextFirst,nextSecond,left,size);
    claim(!shifted || (oldWord&&firstWord&&disagree&&confirmed&&context));
    claim(!shifted || nextFirst||nextSecond);
    claim(!shifted || (left>=7&&left<=81&&size>left&&size<=85&&size-left==4));
    claim(!oldWord||!firstWord||!disagree||!confirmed||!context||(!nextFirst&&!nextSecond)||left<7||left>81||size!=left+4||shifted);
    Token fixed=nondet_ull(),shown=nondet_ull(),draft=nondet_ull();
    bool aligned=nondet_bool();
    Preview take=previewChoice(fixed,shown,draft,aligned,done);
    Token rendered=take==LongerDraft?draft:take==KeepWords?shown:fixed;
    claim(rendered>=fixed);
    claim(done?take==FixedWords:true);
    claim(take!=KeepWords||(aligned&&shown>=fixed));
    claim(take!=LongerDraft||(draft>fixed&&!done));
    claim(done||!aligned||rendered>=shown);
    claim(done||!aligned||shown<fixed||draft>shown||take==KeepWords);
    claim(done||draft<=fixed||(aligned&&draft<=shown)||take==LongerDraft);
    bool closed=nondet_bool();
    Token end=nondet_ull();
    {
        bool tail=nondet_bool(),sameLeft=nondet_bool(),sameWord=nondet_bool(),close=nondet_bool();
        unsigned scan=editHorizon(i,len,tail,sameLeft,sameWord,close);
        claim(!scan||(i<len&&scan<=len-i&&scan<=(i?3u:5u)));
        claim(!scan||(sameLeft&&(tail||sameWord))||(sameWord&&tail&&close));
        claim(i>=len||!sameWord||(!sameLeft&&!(tail&&close))||scan==1);
        claim(scan<=1||(sameLeft&&tail&&!sameWord));
        claim(i>=len||!sameLeft||!tail||scan);
        claim(i>=len||!sameLeft||!tail||sameWord||scan==len-i||scan==(i?3u:5u));
    }
    claim(!canEdit(g,a.token,len,i,end) || (g.phase==Live && g.token==a.token && i<=end && end<=len));
    bool write=acceptsVoice(g,a.token,i,len,typed,closed);
    claim(!write || (g.token==a.token && i<len));
    claim(!write || (!typed && !closed));
    claim(!write || g.phase==Live || g.phase==Drain);
    claim(a.op!=Attach || !c.accepted || (g.phase==Live && n.phase==Live && n.pending==g.pending+1));
    claim(a.op!=Settle || !c.accepted || (n.pending+1==g.pending && a.fresh));
    claim(a.op!=Open || !c.accepted || (n.token>g.token && !n.pending && n.phase==Live));
    claim(n.phase!=Polish || g.phase==Polish || (g.phase==Live && a.op==Seal && !g.pending) || (g.phase==Drain && a.op==Settle && g.pending==1));
}
