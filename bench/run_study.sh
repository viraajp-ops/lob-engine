#!/usr/bin/env bash
# Runs the study on every DAY given and writes one CSV.
# Usage: bench/run_study.sh OUTPUT.csv DAY [DAY ...]     e.g. 20191230 20191030
set -euo pipefail
out=$1
shift
data=${ITCH_DIR:-$HOME/itch/small}
{
    echo "day,symbol,experiment,shares,at_fill,ms10,ms100,s1,s10,s60,trading,net"
    for day in "$@"; do
        for symbol in AAPL INTC MSFT; do
            ./build/release/study "$day" "$symbol" "$data/${symbol}_$day.itch"
        done
    done
} > "$out.partial"
mv "$out.partial" "$out"
awk -F, '{ printf "%-9s %-6s %-14s %9s %8s %8s %10s\n", $1, $2, $3, $4, $5, $8, $12 }' "$out"
