#!/usr/bin/env bash
# Downloads one day from days.csv if needed, extracts every stock in stocks.csv, checks them.
# Usage: research/ofi/get_day.sh YYYYMMDD
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
bin=$here/../../build/release
full=${ITCH_FULL_DIR:-$HOME/itch}
small=${ITCH_DIR:-$HOME/itch/small}
url=https://emi.nasdaq.com/ITCH/Nasdaq%20ITCH
day=${1:?usage: get_day.sh YYYYMMDD}

file=$(awk -F, -v d="$day" '$1 == d { print $2 }' "$here/days.csv")
[ -n "$file" ] || { echo "error: $day is not in days.csv" >&2; exit 1; }
mapfile -t symbols < <(awk -F, 'NR > 1 { print $1 }' "$here/stocks.csv")
mkdir -p "$full" "$small"

missing=()
for s in "${symbols[@]}"; do
    [ -f "$small/${s}_$day.itch" ] || missing+=("$s")
done

if [ ${#missing[@]} -gt 0 ]; then
    if [ ! -f "$full/$file" ] || [ -f "$full/$file.aria2" ]; then
        aria2c -c -x 8 -s 8 -d "$full" -o "$file" "$url/$file"
    fi
    args=()
    for s in "${missing[@]}"; do args+=("$s" "$small/${s}_$day.partial"); done
    echo "extracting ${missing[*]} from $file"
    gunzip -c "$full/$file" | "$bin/itch_extract" "${args[@]}"
    for s in "${missing[@]}"; do mv "$small/${s}_$day.partial" "$small/${s}_$day.itch"; done
fi

bad=0
for s in "${symbols[@]}"; do
    "$bin/itch_check" "$s" "$small/${s}_$day.itch" || bad=1
done
[ $bad -eq 0 ] || { echo "$day: PROBLEM, keep the full file" >&2; exit 1; }
echo "$day: all ${#symbols[@]} stocks passed"
