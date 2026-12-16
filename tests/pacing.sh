#!/bin/bash
set -eu
dir=$(mktemp -d)
trap 'find "$dir" -type f -delete; rmdir "$dir"' EXIT
say -v Samantha -r 160 -o "$dir/pulse.aiff" "Please open the file and check the spelling before we ship it. Bring the blue folder to the studio on Monday."
"$1" --pacing "$dir/pulse.aiff" >"$dir/stats" 2>&1 &
pid=$!
for n in {1..90};do
    wid=$(sed -n 's/^window=\([0-9]*\) .*/\1/p' "$dir/stats")
    if test -n "$wid"; then break; fi
    sleep .05
done
if test -n "$wid" && test "${CAPTURE:-0}" = 1; then
    mkdir -p build/shots
    sleep 1.7
    if kill -0 "$pid" 2>/dev/null; then screencapture -x -o -l "$wid" "build/shots/${SHOT:-panel}.png" || echo 'Capture unavailable'; fi
fi
r=0; wait "$pid" || r=$?
cat "$dir/stats"
exit "$r"
