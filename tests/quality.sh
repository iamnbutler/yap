#!/bin/bash
set -eu
work=$(mktemp -d)
trap 'find "$work" -type f -delete; rmdir "$work"' EXIT
cat >"$work/inputs" <<'TEXT'
Please move the meeting to Thursday morning and let me know when the new room is ready.
I left the first recording in the session folder and marked the take with the cleanest ending.
Could we make the screen a little darker without changing the color of the circuit board?
When I finish talking I want the text to appear exactly where the cursor is.
I think the original waveform was better but the black plastic looks quite good.
Open the terminal and run the tests before you push the next build to the server.
The folder has projects called Reforge and MyGo and both of them have a new version.
Can we move the Metal shader into a separate file and test it in Xcode?
TEXT
i=0
while IFS= read -r phrase;do
  case "$i" in 1|4|6) voice=Daniel;; 2|5) voice=Karen;; *) voice=Samantha;; esac
  for rate in 160 245; do say -v "$voice" -r "$rate" -o "$work/$i-$rate.aiff" "$phrase"; done
  i=$((i+1))
done <"$work/inputs"
"$1" "$work"
