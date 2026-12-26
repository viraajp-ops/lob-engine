#!/usr/bin/env bash
# Runs several benchmark binaries in turn, so slow spells hit all of them equally.
# Usage: bench/compare.sh <binary> [<binary> ...]
set -euo pipefail
rounds=7
results=$(mktemp)
trap 'rm -f "$results"' EXIT
for ((i = 1; i <= rounds; i++)); do
    for bin in "$@"; do
        "$bin" | awk -v name="$bin" '
            /throughput:/ { gsub(/\(/, "", $5); ns = $5 }
            $1 == "p50"   { print name, ns, $2, $5, $8 }' | tee -a "$results"
    done
done
echo
echo "median of $rounds runs: ns/op p50 p99 p99.9 (lowest and highest ns/op)"
middle=$(((rounds + 1) / 2))
for bin in "$@"; do
    printf '%s:' "$bin"
    for column in 2 3 4 5; do
        printf ' %s' "$(awk -v n="$bin" '$1 == n' "$results" | cut -d' ' -f$column | sort -n | sed -n "${middle}p")"
    done
    sorted=$(awk -v n="$bin" '$1 == n' "$results" | cut -d' ' -f2 | sort -n)
    printf ' (%s to %s)\n' "$(sed -n 1p <<<"$sorted")" "$(sed -n '$p' <<<"$sorted")"
done
