#!/bin/bash
set -eu
tmp=$(mktemp -d)
trap 'find "$tmp" -type f -delete; rmdir "$tmp"' EXIT
say -v Samantha -r 158 -o "$tmp/probe.aiff" 'Please open the file.'
open -n -g -W --stdout "$tmp/result" "$1" --args --speech-latency "$tmp/probe.aiff" "${2:-apple}"
cat "$tmp/result"
grep -q '^Delivery passed$' "$tmp/result"
grep -q '^stop_to_receiver n=10 ' "$tmp/result"
