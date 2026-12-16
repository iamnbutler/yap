#!/bin/sh
set -eu
dir=$(mktemp -d)
cleanup() {
   find "$dir" -type f \( -name 'deck.rgba' -o -name '*.aiff' \) -delete
   rmdir "$dir"
}
trap cleanup EXIT
say -v "${VOICE:-Samantha}" -r "${RATE:-170}" -o "$dir/before.aiff" 'Please open the file'
say -v "${VOICE:-Samantha}" -r "${RATE:-170}" -o "$dir/after.aiff" 'and check the spelling before we ship it.'
if [ "${2:-}" = film ]; then
    "$1" --film "$dir/before.aiff" "$dir/after.aiff" "$dir"
    ffmpeg -v error -y -f rawvideo -pixel_format rgba -video_size 1208x616 -framerate 120 -i "$dir/deck.rgba" -i "$dir/before.aiff" -i "$dir/after.aiff" \
      -filter_complex '[1:a]apad=pad_dur=2.04[a];[a][2:a]concat=n=2:v=0:a=1[sound]' \
      -map 0:v -map '[sound]' -c:v libx264 -threads 2 -preset veryfast -crf 14 -pix_fmt yuv420p -c:a aac -movflags +faststart build/dictation.mp4
else
    "$1" --replay "$dir/before.aiff" "$dir/after.aiff"
fi
