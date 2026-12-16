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
for mutation in 's/!agreed||!finished/!finished/' 's/!finished||!scope/!scope/' 's/!scope||!known/!known/' 's/!known||literal/literal/' 's/||literal||product/||product/' 's/product<3/product<2/' 's/product>24/product>25/' 's/host<3/host<2/' 's/host>24/host>25/' 's/width==product+2)/width==product+1)/' 's/width==product+2+host/width==product+1+host/' 's/width==product+2)return 1/width==product+2)return 0/' 's/width==product+2+host?2/width==product+2+host?0/' 's/g.phase!=Issued||!compareReading/false||!compareReading/' 's/||!consent||/||/' 's/||!sealed||/||/' 's/age>=scoreLimit/age>scoreLimit/' 's/(committed||completed)\&\&!identified/false/' 's/return committed\&\&completed/return committed||completed/' 's/segments==1\&\&pending==0/segments==1/' 's/!partial\&\&!writing/!partial/' 's/committed!=waiting/committed||waiting/' 's/quoted||(!filler/(!filler/' 's/!filler\&\&!repeated/!filler||!repeated/' 's/if(!filler\&\&end)/if(false)/' 's/if(!preceding||end)/if(end)/' 's/if(!preceding||end)/if(!preceding)/' 's/return MoveStop;/return Omit;/' 's/return RemoveComma;/return Omit;/' 's/blocked\&\&t\&\&pending==t/t\&\&pending==t/' 's/blocked\&\&t\&\&pending==t/blocked\&\&pending==t/' 's/pending==t\&\&t==g.token/t==g.token/' 's/pending==t\&\&t==g.token/pending==t/' 's/g.phase==Drain||g.phase==Polish/g.phase==Drain/' 's/g.phase==Drain||g.phase==Polish/true/' 's/g.token==token \&\& g.phase==Drain/g.phase==Drain/' 's/g.phase==Drain \&\& g.pending==1/g.pending==1/' 's/g.pending==1 \&\& slot==0/slot==0/' 's/slot==0 \&\& runs==1/runs==1/' 's/slot==0 \&\& runs==1/slot==0/' 's/local \&\& available \&\& clean/available \&\& clean/' 's/local \&\& available \&\& clean/local \&\& clean/' 's/available \&\& clean \&\& unresolved/available \&\& unresolved/' 's/available \&\& clean \&\& unresolved/available \&\& clean/' 's/signLimit-age/signLimit/' 's/status==1\&\&age<signLimit/status==1\&\&age<=signLimit/' 's/status==3||status==8/status==3/' 's/status==1||status==2/status==2/' 's/pin!=0/true/' 's/pin==source/true/' 's/prompt<50/prompt<=50/' 's/index==0/true/' 's/visible\&\&eligible/eligible/' 's/visible\&\&eligible/visible/' 's/\&\&!scored//' 's/!scored/scored/' 's/if(!pinned)/if(true)/' 's/pinned!=take/false/' 's/id>=50/id>50/' 's/!shown||!issued/!shown/' 's/!shown||!issued/!issued/' 's/spoken\&\&!protectedSpan/spoken/' 's/\&\&sameDigits\&\&scoped/\&\&scoped/' 's/alias?personal:!ordinary/alias?true:!ordinary/' 's/alias?personal:!ordinary/alias?personal:true/' 's/alias?personal:!ordinary/alias?false:!ordinary/' 's/alias?personal:!ordinary/alias?personal:false/' 's/letter\&\&completed\&\&exactPlus/letter\&\&exactPlus/' 's/!collision\&\&hits>=2/hits>=2/' 's/hits>=2\&\&hits<=10/hits<=10/' 's/installed\&\&!fullDone/!fullDone/' 's/!fastDone\&\&!leading/!fastDone/' 's/hazard || (ambiguous/false || (ambiguous/' 's/ambiguous\&\&!technical/false/' 's/if(!similar)/if(false)/' 's/gap>4/false/' 's/hits>=n-n\/3/true/' 's/hits>=m-m\/3/true/' 's/!literal \&\& !edited/!edited/' 's/!edited \&\& !complete/!complete/' 's/g.token==epoch/true/' 's/adjacent>=2/adjacent>=1/' 's/key==tap.held \&\& !chord \&\& tap.clean/key==tap.held/' 's/n>6?6/n>6?7/' 's/!full \&\& !expired/false/' 's/!typed \&\& !final/!final/' 's/e.token != g.token/false/' 's/g.phase != Polish || g.pending/false/' 's/typed ? 0/typed ? 2/' 's/trusted \&\& sameTarget/trusted/' 's/hidden \&\& !secure/hidden/' 's/hidden \&\& !secure/!secure/' 's/token == finishing/true/' 's/n<5?5/n<5?4/' 's/pitch=17/pitch=18/' 's/bodyWidth=526/bodyWidth=528/' 's/loopWidth=17/loopWidth=19/'; do
  sed "$mutation" src/gate.hpp > build/mutant/gate.hpp
  code=0; reject build/mutant/proof.cpp > build/mutant/log || code=$?
  test "$code" = 10 && grep -q 'VERIFICATION FAILED' build/mutant/log || { cat build/mutant/log; exit 1; }
  echo "Rejected $mutation"
done
cp src/gate.hpp build/mutant/
for mutation in 's/!base \&\& !final \&\& !early/!base \&\& !early/' 's/!base \&\& !final \&\& !early/!final \&\& !early/' 's/!final \&\& !early/!final/' 's/end==openingSamples/end>=openingSamples/' 's/stored>=end/true/' 's/openingSamples+16000/openingSamples+16001/' 's/oldWord \&\& firstWord/firstWord/' 's/oldWord \&\& firstWord/oldWord/' 's/disagree \&\& confirmed/disagree/' 's/disagree \&\& confirmed/confirmed/' 's/confirmed \&\& context/confirmed/' 's/nextFirst || nextSecond/nextSecond/' 's/nextFirst || nextSecond/nextFirst/' 's/nextFirst || nextSecond/true/' 's/before>=7/before>=6/' 's/before<=81/before<=82/' 's/after==before+4/after>=before+4/' 's/4095u/2047u/' 's/\&strong/\&4095u/' 's/!contrast||!five/!five/' 's/first\*31u/first*15u/' 's/aligned\&\&shown>=fixed/shown>=fixed/' 's/draft>fixed/true/' 's/draft>shown/true/' 's/if(final)return FixedWords;/if(false)return FixedWords;/' 's/end-base>stored/false/' 's/pos<base/false/' 's/+1279/+1278/' 's/tentative?decoded/false?decoded/' 's/n>85/false/' 's/read<=write/true/' 's/write<spill/true/' 's/n<=capacity-(write-read)/true/' 's/n<spill-write/true/'; do
  sed "$mutation" src/limits.hpp > build/mutant/limits.hpp
  code=0; reject build/mutant/proof.cpp > build/mutant/log || code=$?
  test "$code" = 10 && grep -q 'VERIFICATION FAILED' build/mutant/log || { cat build/mutant/log; exit 1; }
  echo "Rejected $mutation"
done
cp src/limits.hpp build/mutant/
for mutation in 's/t<=token/t<token/' 's/||state!=Closed//' 's/state!=Ready/false/' 's/at!=offset/false/g' 's/state=Taken/state=Ready/' 's/round>3/false/' 's/round!=probe/false/' 's/++probe/probe=0/' 's/previous=at/previous=0/' 's/to<=at/to<at/' 's/to>size/false/' 's/to==size/false/' 's/if(t==token)/if(true)/'; do
  sed "$mutation" src/cursor.hpp > build/mutant/cursor.hpp
  code=0; reject build/mutant/proof.cpp > build/mutant/log || code=$?
  test "$code" = 10 && grep -q 'VERIFICATION FAILED' build/mutant/log || { cat build/mutant/log; exit 1; }
  echo "Rejected $mutation"
done
cp src/cursor.hpp build/mutant/
for mutation in 's/tapTime=300/tapTime=301/' 's/p.token!=g.token/false/' 's/if(!valid)return Effect::Cancel;/if(false)return Effect::Cancel;/' 's/if(!release)return Effect::None;/if(false)return Effect::None;/' 's/g.phase==Live\&\&release/release/' 's/if(!valid)return Effect::None;/if(false)return Effect::None;/'; do
  sed "$mutation" src/option.hpp > build/mutant/option.hpp
  code=0; reject build/mutant/proof.cpp > build/mutant/log || code=$?
  test "$code" = 10 && grep -q 'VERIFICATION FAILED' build/mutant/log || { cat build/mutant/log; exit 1; }
  echo "Rejected $mutation"
done
