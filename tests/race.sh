#!/bin/bash
set -euo pipefail
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
cp src/limits.hpp "$work/"
compile() { "${CXX:-clang++}" -std=c++23 -O1 -Wfunction-effects -Werror -fno-omit-frame-pointer "$@"; }
cp src/ingress.hpp "$work/"
sed 's/return queue.push/auto p=malloc(n);free(p);return queue.push/' tests/race.cpp >"$work/race.cpp"
if compile -fsyntax-only "$work/race.cpp" >"$work/diagnostics" 2>&1;then exit 2;fi
grep -q 'nonblocking' "$work/diagnostics" && grep -q 'malloc' "$work/diagnostics" || { cat "$work/diagnostics";exit 2; }
echo 'Rejected allocation during capture'
cp tests/race.cpp "$work/"
for condition in 'end' 'true';do
 sed "s/if(!end)firstHost.store/if($condition)firstHost.store/" src/ingress.hpp >"$work/ingress.hpp"
 compile "$work/race.cpp" -o "$work/race"
 code=0;"$work/race" >"$work/log" 2>&1 || code=$?
 test "$code" = 11 || { echo "Accepted faulty first timestamp rule $condition";exit 4; }
 echo "Rejected timestamp overwrite or loss ($condition)"
done
export TSAN_OPTIONS=halt_on_error=1:exitcode=66:abort_on_error=0:symbolize=0:ignore_interceptors_accesses=0
for mode in original publish recycle;do
 case "$mode" in
    original) cp src/ingress.hpp "$work/";;
    publish) sed 's/end,end+n,std::memory_order_release/end,end+n,std::memory_order_relaxed/' src/ingress.hpp >"$work/ingress.hpp";;
    recycle) sed 's/tail.store(end,std::memory_order_release)/tail.store(end,std::memory_order_relaxed)/' src/ingress.hpp >"$work/ingress.hpp";;
 esac
 compile -fsanitize=thread "$work/race.cpp" -o "$work/race"
 for ((trial=0;trial<10;trial++));do
    code=0;"$work/race" >"$work/log" 2>&1 || code=$?
    if [[ "$mode" == original ]];then
        if [[ $code == 0 ]] && grep -qx 'Verified 131072 samples' "$work/log" && ! grep -q ThreadSanitizer "$work/log";then continue;fi
    elif [[ $code == 66 ]] && grep -q 'ThreadSanitizer: data race' "$work/log";then continue
    fi
    echo "Unexpected $mode outcome on run $trial ($code)";head -18 "$work/log";exit 3
 done
 echo "TSan $mode passed 10/10"
done
