#!/usr/bin/env bash
# Writes one CSV per stock and development day. Held-out days are never read here.
# Usage: research/ofi/make_features.sh
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
small=${ITCH_DIR:-$HOME/itch/small}
out=${OFI_FEATURES:-$HOME/itch/features}
mkdir -p "$out"
for day in $(awk -F, '$3 == "development" { print $1 }' "$here/days.csv"); do
    for symbol in $(awk -F, 'NR > 1 { print $1 }' "$here/stocks.csv"); do
        "$here/../../build/release/ofi_extract" "$day" "$symbol" \
            "$small/${symbol}_$day.itch" > "$out/${day}_$symbol.partial"
        mv "$out/${day}_$symbol.partial" "$out/${day}_$symbol.csv"
    done
done
echo "features written to $out"
