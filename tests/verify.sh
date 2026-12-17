#!/bin/sh
set -eu
checker=${CBMC:-cbmc}
if ! command -v "$checker" >/dev/null && test -x build/checker; then checker=build/checker; fi
"$checker" --version
mkdir -p build/mutant
check() { "$checker" "$1" --cpp11 --unsigned-overflow-check --unwinding-assertions; }
reject() { "$checker" "$1" --cpp11 --unsigned-overflow-check --unwinding-assertions --stop-on-fail; }
mkdir -p build/original
cp tests/proof.cpp src/gate.hpp src/limits.hpp src/option.hpp src/cursor.hpp build/original/
check build/original/proof.cpp
cp tests/proof.cpp src/limits.hpp src/cursor.hpp src/option.hpp build/mutant/
for mutation in 's/bins>=12/bins>12/' 's/bins<=soundBins/bins<soundBins/' 's/soundBins=384/soundBins=385/' 's/strong<3/strong<4/' 's/run<4/run<3/' 's/strong<3\&\&run<4/strong<3||run<4/' 's/hold=g.phase==Polish\&\&/hold=/' 's/Polish\&\&!g.pending\&\&slots/Polish\&\&slots/' 's/slots==1\&\&verbal/verbal/' 's/slots==1\&\&verbal/slots==1/' 's/\&\&!edited\&\&!exercise/\&\&!exercise/' 's/\&\&!exercise\&\&text/\&\&text/' 's/\&\&text\&\&steady/\&\&steady/' 's/\&\&text\&\&steady/\&\&text/' 's/hold?Cancel:Cleaned/hold?Cleaned:Cancel/' 's/pos>=count/pos>count/' 's/trailing\&\&anchored/trailing/' 's/trailing\&\&anchored/anchored/' 's/matches\&\&(samePrefix/(samePrefix/' 's/!samePrefix||!trailing/!trailing/' 's/!samePrefix||!trailing/!samePrefix/' 's/pos?3u:5u/pos?4u:5u/' 's/pos?3u:5u/pos?3u:4u/' 's/count-pos<cap/false/' 's/!agreed||!finished/!finished/' 's/!finished||!scope/!scope/' 's/!scope||!known/!known/' 's/!known||literal/literal/' 's/||literal||product/||product/' 's/product<3/product<2/' 's/product>24/product>25/' 's/host<3/host<2/' 's/host>24/host>25/' 's/width==product+2)/width==product+1)/' 's/width==product+2+host/width==product+1+host/' 's/width==product+2)return 1/width==product+2)return 0/' 's/width==product+2+host?2/width==product+2+host?0/' 's/g.phase!=Issued||!compareReading/false||!compareReading/' 's/||!consent||/||/' 's/||!sealed||/||/' 's/age>=scoreLimit/age>scoreLimit/' 's/(committed||completed)\&\&!identified/false/' 's/return committed\&\&completed/return committed||completed/' 's/segments==1\&\&pending==0/segments==1/' 's/!partial\&\&!writing/!partial/' 's/committed!=waiting/committed||waiting/' 's/quoted||(!filler/(!filler/' 's/!filler\&\&!repeated/!filler||!repeated/' 's/if(!filler\&\&end)/if(false)/' 's/if(!preceding||end)/if(end)/' 's/if(!preceding||end)/if(!preceding)/' 's/return MoveStop;/return Omit;/' 's/return RemoveComma;/return Omit;/' 's/blocked\&\&t\&\&pending==t/t\&\&pending==t/' 's/blocked\&\&t\&\&pending==t/blocked\&\&pending==t/' 's/pending==t\&\&t==g.token/t==g.token/' 's/pending==t\&\&t==g.token/pending==t/' 's/g.phase==Drain||g.phase==Polish/g.phase==Drain/' 's/g.phase==Drain||g.phase==Polish/true/' 's/g.token==token \&\& g.phase==Drain/g.phase==Drain/' 's/g.phase==Drain \&\& g.pending==1/g.pending==1/' 's/g.pending==1 \&\& slot==0/slot==0/' 's/slot==0 \&\& runs==1/runs==1/' 's/slot==0 \&\& runs==1/slot==0/' 's/local \&\& available \&\& clean/available \&\& clean/' 's/local \&\& available \&\& clean/local \&\& clean/' 's/available \&\& clean \&\& unresolved/available \&\& unresolved/' 's/available \&\& clean \&\& unresolved/available \&\& clean/' 's/signLimit-age/signLimit/' 's/status==1\&\&age<signLimit/status==1\&\&age<=signLimit/' 's/status==3||status==8/status==3/' 's/status==1||status==2/status==2/' 's/pin!=0/true/' 's/pin==source/true/' 's/prompt<50/prompt<=50/' 's/index==0/true/' 's/visible\&\&eligible/eligible/' 's/visible\&\&eligible/visible/' 's/\&\&!scored//' 's/!scored/scored/' 's/if(!pinned)/if(true)/' 's/pinned!=take/false/' 's/id>=50/id>50/' 's/!shown||!issued/!shown/' 's/!shown||!issued/!issued/' 's/spoken\&\&!protectedSpan/spoken/' 's/\&\&sameDigits\&\&scoped/\&\&scoped/' 's/alias?personal:!ordinary/alias?true:!ordinary/' 's/alias?personal:!ordinary/alias?personal:true/' 's/alias?personal:!ordinary/alias?false:!ordinary/' 's/alias?personal:!ordinary/alias?personal:false/' 's/letter\&\&completed\&\&exactPlus/letter\&\&exactPlus/' 's/!collision\&\&hits>=2/hits>=2/' 's/hits>=2\&\&hits<=10/hits<=10/' 's/installed\&\&!fullDone/!fullDone/' 's/!fastDone\&\&!leading/!fastDone/' 's/hazard || (ambiguous/false || (ambiguous/' 's/ambiguous\&\&!technical/false/' 's/if(!similar)/if(false)/' 's/gap>4/false/' 's/hits>=n-n\/3/true/' 's/hits>=m-m\/3/true/' 's/!literal \&\& !edited/!edited/' 's/!edited \&\& !complete/!complete/' 's/g.token==epoch/true/' 's/adjacent>=2/adjacent>=1/' 's/key==tap.held \&\& !chord \&\& tap.clean/key==tap.held/' 's/n>6?6/n>6?7/' 's/!full \&\& !expired/false/' 's/!typed \&\& !final/!final/' 's/e.token != g.token/false/' 's/g.phase != Polish || g.pending/false/' 's/typed ? 0/typed ? 2/' 's/trusted \&\& sameTarget/trusted/' 's/hidden \&\& !secure/hidden/' 's/hidden \&\& !secure/!secure/' 's/token == finishing/true/' 's/n<5?5/n<5?4/' 's/pitch=17/pitch=18/' 's/bodyWidth=526/bodyWidth=528/' 's/loopWidth=17/loopWidth=19/'; do
  sed "$mutation" src/gate.hpp > build/mutant/gate.hpp
  code=0; reject build/mutant/proof.cpp > build/mutant/log || code=$?
  test "$code" = 10 && grep -q 'VERIFICATION FAILED' build/mutant/log || { cat build/mutant/log; exit 1; }
  echo "Rejected $mutation"
done
cp src/gate.hpp build/mutant/
for mutation in 's/windows<6/windows<5/' 's/1023u/511u/' 's/pitch\&\&(build/(build/' 's/low\&\&(steady/(steady/' 's/steady>=4/steady>=3/' 's/rise>=5/rise>=4/' 's/lasting>=12/lasting>=11/' 's/saved==symbol/true/' 's/symbol<=1024/symbol<1024/' 's/symbol<=1024/symbol<=1025/' 's/\&\&sameH\&\&sameC/\&\&sameC/' 's/\&\&sameH\&\&sameC/\&\&sameH/' 's/symbol!=1024/symbol==1024/' 's/emitted\&7u/emitted\&3u/' 's/1024))\&7u/1024))/' 's/first>8000||frames/false||frames/' 's/frames>spectrumRows/false/' 's/frames<4/frames<5/' 's/index<2/index<1/' 's/index>=frames-1/index>=frames/' 's/return first\*8+index/return first*7+index/' 's/accepted>=openingSamples/accepted>openingSamples/' 's/!final\&\&accepted/accepted/' 's/until>accepted/until>=accepted/' 's/!base \&\& !final \&\& !early/!base \&\& !early/' 's/!base \&\& !final \&\& !early/!final \&\& !early/' 's/!final \&\& !early/!final/' 's/end==openingSamples/end>=openingSamples/' 's/stored>=end/true/' 's/openingSamples+16000/openingSamples+16001/' 's/oldWord \&\& firstWord/firstWord/' 's/oldWord \&\& firstWord/oldWord/' 's/disagree \&\& confirmed/disagree/' 's/disagree \&\& confirmed/confirmed/' 's/confirmed \&\& context/confirmed/' 's/nextFirst || nextSecond/nextSecond/' 's/nextFirst || nextSecond/nextFirst/' 's/nextFirst || nextSecond/true/' 's/before>=7/before>=6/' 's/before<=81/before<=82/' 's/after==before+4/after>=before+4/' 's/4095u/2047u/' 's/\&strong/\&4095u/' 's/!contrast||!five/!five/' 's/first\*31u/first*15u/' 's/aligned\&\&shown>=fixed/shown>=fixed/' 's/draft>fixed/true/' 's/draft>shown/true/' 's/if(final)return FixedWords;/if(false)return FixedWords;/' 's/end-base>stored/false/' 's/pos<base/false/' 's/+1279/+1278/' 's/tentative?decoded/false?decoded/' 's/n>85/false/' 's/read<=write/true/' 's/write<spill/true/' 's/n<=capacity-(write-read)/true/' 's/n<spill-write/true/'; do
  sed "$mutation" src/limits.hpp > build/mutant/limits.hpp
  code=0; reject build/mutant/proof.cpp > build/mutant/log || code=$?
  test "$code" = 10 && grep -q 'VERIFICATION FAILED' build/mutant/log || { cat build/mutant/log; exit 1; }
  echo "Rejected $mutation"
done
cp src/limits.hpp build/mutant/
for mutation in 's/t<=token/t<token/' 's/||state!=Closed//' 's/state!=Ready/false/' 's/state=Taken/state=Ready/' 's/round>6/false/' 's/round!=probe/false/' 's/previous=at/previous=0/' 's/to<=at/to<at/' 's/to>size/false/' 's/to==size/false/' 's/if(t==token)/if(true)/' 's/b==0x2019||b==0x2018/b==0x2018/' 's/b==0x201C||b==0x201D/b==0x201D/' 's/b==0x00A0/b==0x0020/' 's/return 4;/return 1;/' 's/(acc|bit)&4u?4u:(acc|bit)/acc|bit/'; do
  sed "$mutation" src/cursor.hpp > build/mutant/cursor.hpp
  code=0; reject build/mutant/proof.cpp > build/mutant/log || code=$?
  test "$code" = 10 && grep -q 'VERIFICATION FAILED' build/mutant/log || { cat build/mutant/log; exit 1; }
  echo "Rejected $mutation"
done
reject_cursor_site() {
  sed "$1" src/cursor.hpp > build/mutant/cursor.hpp
  test "$(diff -U0 src/cursor.hpp build/mutant/cursor.hpp | grep -c '^-[^-]')" = 1
  code=0; reject build/mutant/proof.cpp > build/mutant/log || code=$?
  test "$code" = 10 && grep -q 'VERIFICATION FAILED' build/mutant/log &&
    grep -A2 '^Violated property:' build/mutant/log | grep -Fq -e "$2" -e "${3:-$2}" || { cat build/mutant/log; exit 1; }
  echo "Rejected $1"
}
reject_cursor_site '/if(state!=Ready/s/at!=offset/false/' 'accepted==(c.state==Cursor::Ready'
reject_cursor_site '/if(state!=Taken.*round/s/at!=offset/false/' 'entered==(c.state==Cursor::Taken'
reject_cursor_site '/if(state!=Taken.*to<=at/s/at!=offset/false/' 'sent==(c.state==Cursor::Taken'
for mutation in 's/return web\&\&offset/return offset/' 's/offset>=sent/true/' 's/offset>=sent/offset>sent/' 's/(a==.*)\&\&substitutionBit(a,b)==1/substitutionBit(a,b)==1/' 's/substitutionBit(a,b)==1/substitutionBit(a,b)!=0/'; do
  reject_cursor_site "$mutation" 'smart==(web&&at>=c.previous&&forward)'
done
reject_cursor_site '/bool inspect(/,/^    }/s/++probe/probe=0/' 'd.probe==(entered?'
reject_cursor_site '/bool confirmOnce(/,/^    }/s/++probe/probe=0/' 'd.probe==(confirmed?'
reject_cursor_site '/previous=at/s/probe=0/probe=1/' 'd.probe==0'
for mutation in 's/state!=Closed||!size/!size/' 's/||!size||offset/||offset/' 's/||offset!=size||/||/' 's/t!=token||retry/retry/' 's/retry>3/retry>2/'; do
  reject_cursor_site "$mutation" 'confirmed==(isClosed'
done
reject_cursor_site 's/probe!=3-retry/false/' 'confirmed==(isClosed' '!repeat'
for mutation in 's/return enabled\&\&from/return from/' 's/from!=to/true/' 's/from==39||from==0x2018/from==39/' 's/to==0x2018||to==0x2019/to==0x2018||to==34/' 's/from==34||from==0x201C/from==39||from==0x201C/' 's/to==0x201C||to==0x201D/to==0x201C||to==34/'; do
  reject_cursor_site "$mutation" 'contextual==(web&&(forward||turn))'
done
cp src/cursor.hpp build/mutant/
for mutation in 's/tapTime=300/tapTime=301/' 's/p.token!=g.token/false/' 's/if(!valid)return Effect::Cancel;/if(false)return Effect::Cancel;/' 's/if(!release)return Effect::None;/if(false)return Effect::None;/' 's/g.phase==Live\&\&release/release/' 's/if(!valid)return Effect::None;/if(false)return Effect::None;/'; do
  sed "$mutation" src/option.hpp > build/mutant/option.hpp
  code=0; reject build/mutant/proof.cpp > build/mutant/log || code=$?
  test "$code" = 10 && grep -q 'VERIFICATION FAILED' build/mutant/log || { cat build/mutant/log; exit 1; }
  echo "Rejected $mutation"
done
