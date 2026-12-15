#!/bin/sh
# `cxx3 --health` (M8.8) over cppparse's examples, each example's one report held against the one recorded.
#
#   tests/health.sh            compare
#   tests/health.sh --record   keep today's reports as tests/health/<example>.txt, .html, .pdf and .svg
#
# An example is read from tests/health/<example>/ (sample: cppparse's own, its sources brought in, LF endings), else
# from $HEALTH_EXAMPLES/<example> (sample-bad), else it is skipped and said so. All of an example's .cpp files are one
# --health run, so one report (M8-PLAN open question 5). cppparse's own report on sample, tests/health/sample.cppparse.txt,
# is the oracle; doc-cxx3/M8-PLAN-health.md keeps the row-by-row comparison.
cd "$(dirname "$0")/.."
record=0
if [ "${1:-}" = --record ]; then record=1; shift; fi
CXX1=${CXX1:-$PWD/cxx3.exe}
case "$CXX1" in /*) ;; *) CXX1=$PWD/$CXX1 ;; esac     # the runs are made from inside each example
mkdir -p tests/out-health
failed=0; checked=0; findings=0
for ex in sample sample-bad; do
    dir=tests/health/$ex
    [ -d "$dir" ] || dir=${HEALTH_EXAMPLES:-/nonexistent}/$ex
    [ -d "$dir" ] || { echo "health: $ex not found (HEALTH_EXAMPLES unset or without it) - skipped, not passed"; continue; }
    out=$PWD/tests/out-health/$ex.txt
    (cd "$dir" && "$CXX1" -I. -Iinclude --health $(find . -name '*.cpp' ! -name '._*' | sort)) > "$out" 2>&1
    (cd "$dir" && "$CXX1" -I. -Iinclude --health=html $(find . -name '*.cpp' ! -name '._*' | sort)) 2>/dev/null > "${out%.txt}.html"
    (cd "$dir" && "$CXX1" -I. -Iinclude --health=pdf $(find . -name '*.cpp' ! -name '._*' | sort)) 2>/dev/null > "${out%.txt}.pdf"
    (cd "$dir" && "$CXX1" -I. -Iinclude --health=svg $(find . -name '*.cpp' ! -name '._*' | sort)) 2>/dev/null > "${out%.txt}.svg"
    n=$(grep -c '^1>[^ ]' "$out")     # a row's detail line, "1>    ...", is not a finding
    findings=$((findings + n))
    checked=$((checked + 1))
    if [ -f "tests/health/$ex.cppparse.svg" ]; then     # the diagram's boxes against cppparse's, by title
        grep -A1 '^<g>$' "tests/health/$ex.cppparse.svg" | sed -n 's|^<title>\(.*\)</title>$|\1|p' | sort > tests/out-health/$ex.want
        grep -A1 '^<g>$' "${out%.txt}.svg" | sed -n 's|^<title>\(.*\)</title>$|\1|p' | sort > tests/out-health/$ex.got
        echo "health: $ex's diagram: $(comm -12 tests/out-health/$ex.want tests/out-health/$ex.got | wc -l) of $(wc -l < tests/out-health/$ex.want) of cppparse's classes, $(comm -13 tests/out-health/$ex.want tests/out-health/$ex.got | wc -l) it has not"
    fi
    if [ "$record" = 1 ]; then cp "$out" "tests/health/$ex.txt"; cp "${out%.txt}.html" "tests/health/$ex.html"; cp "${out%.txt}.pdf" "tests/health/$ex.pdf"; cp "${out%.txt}.svg" "tests/health/$ex.svg"; echo "health: $ex recorded, $n findings"; continue; fi
    if [ ! -f "tests/health/$ex.txt" ]; then echo "health: $ex has no recorded report"; failed=$((failed + 1)); continue; fi
    if ! diff -u "tests/health/$ex.txt" "$out"; then echo "health: $ex differs"; failed=$((failed + 1)); fi
    if ! diff -u "tests/health/$ex.html" "${out%.txt}.html"; then echo "health: $ex's HTML differs"; failed=$((failed + 1)); fi
    if ! cmp -s "tests/health/$ex.pdf" "${out%.txt}.pdf"; then echo "health: $ex's PDF differs"; failed=$((failed + 1)); fi
    if ! diff -u "tests/health/$ex.svg" "${out%.txt}.svg"; then echo "health: $ex's SVG differs"; failed=$((failed + 1)); fi
done
echo "health: $checked examples, $findings findings, $failed failed"
[ "$failed" = 0 ]
