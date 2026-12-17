#!/bin/sh
set -eu
mkdir -p build/shots
uuid=$(uuidgen)
file="build/$uuid.aiff"
trap 'rm -f "$file"' EXIT
say -v Samantha -o "$file" 'Please open the file and check the spelling before we ship it.'
"$1" --recovery-test "$uuid" "$file" seed
"$1" --recovery-test "$uuid" "$file" read
