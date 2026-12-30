#!/usr/bin/env bash
# Runs signal_study on every stock and development day, four at a time.
# Usage: research/ofi/signal_study.sh
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$here/../..
small=${ITCH_DIR:-$HOME/itch/small}
work=$(mktemp -d)
mkdir -p "$root/results/ofi"
for day in $(awk -F, '$3 == "development" { print $1 }' "$here/days.csv"); do
    for symbol in $(awk -F, 'NR > 1 { print $1 }' "$here/stocks.csv"); do
        echo "$day $symbol"
    done
done > "$work/jobs"
xargs -P 4 -L 1 bash -c '"$0/build/release/signal_study" "$3" "$4" "$1/$4_$3.itch" \
    > "$2/$3_$4.csv" && echo "done $3 $4"' "$root" "$small" "$work" < "$work/jobs"
out=$root/results/ofi/signal_study.csv
{
    echo "day,symbol,name,latency_us,shares,at_fill,s1,s10,after_costs,net"
    while read -r day symbol; do cat "$work/${day}_$symbol.csv"; done < "$work/jobs"
} > "$out"
echo "wrote $out"
