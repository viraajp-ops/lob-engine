#!/usr/bin/env bash
# The one-shot held-out test. It refuses to run unless everything is committed and
# pushed, so that GitHub shows the claims and the code came first.
# Usage: research/ofi/heldout.sh --rehearse    on development days, as often as you like
#        research/ofi/heldout.sh --open        on the held-out days, once
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "$here/../.."
python=${OFI_PYTHON:-$HOME/ofi-venv/bin/python}
small=${ITCH_DIR:-$HOME/itch/small}
features=${OFI_FEATURES:-$HOME/itch/features}
results=results/ofi

"$python" research/ofi/test_heldout_rules.py
if [ "${1:-}" = --rehearse ]; then exec "$python" research/ofi/heldout.py --rehearse; fi
[ "${1:-}" = --open ] || { echo "usage: heldout.sh --rehearse | --open" >&2; exit 1; }

[ ! -e $results/heldout_claims.csv ] || { echo "already run once: see $results" >&2; exit 1; }
# Files left by a run that crashed are allowed, and heldout_log.txt keeps every opening.
[ -z "$(git status --porcelain | grep -v "$results/heldout_")" ] || { echo "commit everything first" >&2; exit 1; }
git fetch -q
[ "$(git rev-parse HEAD)" = "$(git rev-parse '@{upstream}')" ] || { echo "push first" >&2; exit 1; }
cmake --build --preset release > /dev/null
ctest --preset release > /dev/null || { echo "C++ tests fail" >&2; exit 1; }

work=$(mktemp -d)
for day in $(awk -F, '$3 == "heldout" { print $1 }' research/ofi/days.csv); do
    for symbol in $(awk -F, 'NR > 1 { print $1 }' research/ofi/stocks.csv); do
        echo "$day $symbol"
    done
done > "$work/jobs"
mkdir -p "$features" "${features}_1s"
echo "reading the held-out days; this takes a few minutes"
xargs -P 4 -L 1 bash -c 'set -e
    file=$1/$4_$3.itch
    build/release/ofi_extract "$3" "$4" "$file" > "$0/a_$3_$4"
    build/release/ofi_extract "$3" "$4" "$file" 1 > "$0/b_$3_$4"
    build/release/signal_study "$3" "$4" "$file" > "$0/c_$3_$4"
    mv "$0/a_$3_$4" "$2/$3_$4.csv"
    mv "$0/b_$3_$4" "$2_1s/$3_$4.csv"' "$work" "$small" "$features" < "$work/jobs"
{
    echo "day,symbol,name,latency_us,shares,at_fill,s1,s10,after_costs,net"
    while read -r day symbol; do cat "$work/c_${day}_$symbol"; done < "$work/jobs"
} > $results/heldout_signal_study.csv

echo "opened $(date -u +%Y-%m-%dT%H:%M:%SZ) with code $(git rev-parse HEAD)" \
    | tee -a $results/heldout_log.txt
"$python" research/ofi/heldout.py
