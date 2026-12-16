#!/bin/bash
set -euo pipefail
temp=$(mktemp -d)
trap 'find "$temp" -type f -delete; rmdir "$temp"' EXIT
cat >"$temp/lines" <<'TEXT'
Leave it alone.
Those files can wait until the weekend.
Find out who has the keys.
Nobody has called me back yet.
Go ahead.
Did you ever get an answer?
Change the order of the last two sections.
Cancel the second request.
Not now.
There should be another tab behind it.
Search for the sample from last Friday.
It should already be on the server.
Try again.
What was the name of the other studio?
Remove the preview but keep the title.
That is exactly what I meant.
Hold on.
My train is due to arrive soon.
Do not forget the light above the sink.
Maybe we should draw a smaller version.
Looks good.
Bring the recording back to the beginning.
Keep the rest of the paragraph intact.
The second one sounds much clearer to me.
TEXT
i=0
voices=(Karen Samantha Daniel)
while IFS= read -r line;do
  say -v "${voices[i%3]}" -r "$((174+13*(i%8)))" -o "$temp/input.aiff" "$line"
  ffmpeg -nostdin -loglevel error -i "$temp/input.aiff" -f f32le -ar 16000 -ac 1 "$temp/$i.pcm"
  i=$((i+1))
done <"$temp/lines"
for run in "$@";do "$run" "$temp";done
