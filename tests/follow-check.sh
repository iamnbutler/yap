set -eu
test -n "${OPENAI_API_KEY:-}" || { echo "Set OPENAI_API_KEY to run the synthetic network test" >&2;exit 2; }
dir=$(mktemp -d)
trap 'find "$dir" -type f -delete; rmdir "$dir"' EXIT
say -v Samantha -r 195 -o "$dir/before.aiff" 'In the Reforge project we need to open the terminal and take a look at the file named'
say -v Samantha -r 195 -o "$dir/after.aiff" 'and check the spelling before we ship it to everyone who has a copy of the app. Use my go for the settings panel and app kit for the menu bar.'
"$1" "$dir/before.aiff" "$dir/after.aiff"
