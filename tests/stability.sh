#!/bin/bash
set -euo pipefail
work=$(mktemp -d)
trap 'find "$work" -type f -delete; rmdir "$work"' EXIT
i=0
for phrase in 'Nice, that’s great.' 'When I stop talking the last word should stay where it is.' 'Please make sure it does not delete the last word.' 'I agree.';do
  i=$((i+1))
  for v in Samantha Daniel Karen;do
    file="$work/$i-$v"
    say -o "$file.aiff" -r 185 -v "$v" "$phrase"
    ffmpeg -nostdin -loglevel error -i "$file.aiff" -map 0:a -f f32le -ac 1 -ar 16000 "$file.pcm"
  done
done
"$1" "$work"/*.pcm
