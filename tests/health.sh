#!/bin/sh
# `cxx3 --health` (M8.8) over cppparse's examples, each source's report held against the one recorded.
#
#   tests/health.sh [examples-dir]            compare; the directory defaults to $HEALTH_EXAMPLES, else ../cpp/examples
#   tests/health.sh --record [examples-dir]   keep today's reports as tests/health/<example>.txt
#
# The recorded reports are R1.2's measure (M8-PLAN open question 4: the first number is the baseline). cppparse's own
# report on the same example is the oracle; doc-cxx3/M8-PLAN-health.md keeps the row-by-row comparison.
# Where no examples directory exists the suite says so and passes nothing.
cd "$(dirname "$0")/.."
record=0
if [ "${1:-}" = --record ]; then record=1; shift; fi
dir=${1:-${HEALTH_EXAMPLES:-../cpp/examples}}
CXX1=${CXX1:-$PWD/cxx3.exe}
if [ ! -d "$dir" ]; then echo "health: no examples at $dir - skipped, not passed"; exit 0; fi
mkdir -p tests/health tests/out-health
failed=0; checked=0; findings=0
for ex in sample sample-bad; do
    [ -d "$dir/$ex" ] || { echo "health: $ex missing under $dir"; failed=$((failed + 1)); continue; }
    out=tests/out-health/$ex.txt
    : > "$out"
    for f in $(cd "$dir/$ex" && find . -name '*.cpp' ! -name '._*' | sort); do
        echo "### $f" >> "$out"
        (cd "$dir/$ex" && "$CXX1" -I. -Iinclude --health "$f") >> "$out" 2>&1
    done
    n=$(grep -c '^1>' "$out")
    findings=$((findings + n))
    checked=$((checked + 1))
    if [ "$record" = 1 ]; then cp "$out" "tests/health/$ex.txt"; echo "health: $ex recorded, $n findings"; continue; fi
    if [ ! -f "tests/health/$ex.txt" ]; then echo "health: $ex has no recorded report"; failed=$((failed + 1)); continue; fi
    if ! diff -u "tests/health/$ex.txt" "$out"; then echo "health: $ex differs"; failed=$((failed + 1)); fi
done
echo "health: $checked examples, $findings findings, $failed failed"
[ "$failed" = 0 ]
