#!/bin/sh
set -eu
work=$(mktemp -d)
trap 'find "$work" -type f -delete; rmdir "$work"' EXIT
open -n -g -W --stdout "$work/access" "$1" --args --access
cat "$work/access"
grep -q 'process: 1' "$work/access"
open -n -g -W --stdout "$work/result" "$1" --args --delivery
cat "$work/result"
grep -q '^Delivery passed$' "$work/result"
