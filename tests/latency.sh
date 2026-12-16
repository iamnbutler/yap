#!/bin/bash
set -eu
tmp=$(mktemp -d)
trap 'find "$tmp" -type f -delete; rmdir "$tmp"' EXIT
open -n -g -W --stdout "$tmp/result" "$1" --args --latency
cat "$tmp/result"
grep -q '^Delivery passed$' "$tmp/result"
grep -q '^stop_to_receiver n=18 ' "$tmp/result"
