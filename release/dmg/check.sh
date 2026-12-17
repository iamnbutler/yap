#!/bin/bash
set -euo pipefail
[[ $# -eq 2 ]] || { echo 'Usage: release/dmg/check.sh <signed.app> <new-directory>' >&2; exit 64; }
dir="$(cd "$(dirname "$0")" && pwd -P)"
app="$(cd "$1" && pwd -P)"
codesign --verify --deep --strict "$app"
target="$(/usr/bin/python3 -IB -c 'import os,sys; print(os.path.realpath(sys.argv[1]))' "$2")"
[[ "$target" != "$app"/* ]] || exit 64
mkdir "$target"
testdir="$(mktemp -d "$target/negative.XXXXXXXX")"
trap 'rm -rf "$testdir"' EXIT
ditto "$app" "$testdir/Yap.app"
printf 'corrupt' >> "$testdir/Yap.app/Contents/Info.plist"
if "$dir/build.sh" "$testdir/Yap.app" "$testdir/bad.dmg" >"$testdir/log" 2>&1; then
    echo 'Accepted an app with a broken signature' >&2
    exit 1
fi
grep -q 'codesign failed' "$testdir/log"
test ! -e "$testdir/bad.dmg"
echo 'Rejected tampered app'
YAP_DMG_PREVIEW=1 "$dir/build.sh" "$app" "$target/Yap.dmg"
test -s "$target/Yap.png"
if codesign -d "$target/Yap.dmg" 2>/dev/null; then exit 1; fi
/usr/bin/python3 -IB "$dir/format.py" "$target/Yap.dmg"
codesign --verify --deep --strict "$app"
echo "Preview at $target/Yap.png"
