#!/bin/bash
set -euo pipefail
unset SDKROOT
if [[ $# -ne 2 || ! -d "$1/Contents" || "$1" != *.app || "$2" != *.dmg ]]; then
    echo 'Usage: release/dmg/build.sh <signed.app> <output.dmg>' >&2
    exit 64
fi
dir="$(cd "$(dirname "$0")" && pwd -P)"
exec /usr/bin/python3 -IB "$dir/build.py" "$1" "$2"
