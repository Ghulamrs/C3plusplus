#!/bin/sh
# The register of open defects: programs this compiler answers differently from
# clang, kept as programs rather than as prose.
#
#   tests/open.sh          run them all and print the split
#   tests/open.sh <name>   run one, and show what it said
#
# **This gates nothing and always exits 0**, the way tests/corpus.sh does, and
# for a reason of its own: every program here is a *known wrong answer*, so a
# suite that failed on them would be red by construction and would stay red
# until the last one was mended. Put one in tests/cases and the three boxes go
# red on a defect nobody introduced today; leave it in nobody's file and it is
# invisible, which is how the tail of docs/audit-2026-09-06.html came to sit
# unworked while four suites were green. This is the third place: visible,
# counted, and not a gate.
#
# Each program carries a <name>.clang beside it holding the oracle's answer -
# `REFUSE` on its own line, or `ACCEPT` and then the exact stdout. A case is
# *closed* when cxx1 agrees with that file, and a closed case does not belong
# here any more: move it to tests/cases with its .expected or .error, where the
# suites will hold it, and delete it from this directory. The summary names the
# closed ones for exactly that reason.
#
# What a program here is not allowed to be: a shape nobody writes, or one whose
# answer depends on elision. Where a defect is a leak or a double destroy,
# count objects with ../cases/lifetime.h and print the ledger rather than a
# constructor trace - C++11 permits elision, so a trace differs legitimately
# and only the balance says anything.
set -e
cd "$(dirname "$0")/.."
CXX1="${CXX1:-./cxx3.exe}"

# The same CPU limit every other suite compiles under: a parser that loops on
# bad input is a real failure mode here, and these are programs that already
# meet the parser in an unusual place.
cxx1() { ( ulimit -t 10; $CXX1 "$@" < /dev/null ); }
OUT=tests/out-open
rm -rf "$OUT"; mkdir -p "$OUT"

only="$1"
open_count=0; closed=0; elsewhere=0
# A `.c` program is the C90 dialect's (M7): compiled with -std=c90, its oracle
# recorded from `clang -std=c89 -pedantic-errors -w` the way a .cpp's is from clang++.
# OPEN_DIR: another register's directory (tests/open-check.sh's two programs and its stand-in compiler).
DIR="${OPEN_DIR:-tests/open}"
for src in "$DIR"/*.cpp "$DIR"/*.c; do
    [ -f "$src" ] || continue
    case "$src" in
        *.cpp) base=$(basename "$src" .cpp); std="" ;;
        *)     base=$(basename "$src" .c); std="-std=c90" ;;
    esac
    [ -n "$only" ] && [ "$only" != "$base" ] && continue
    want="$DIR/$base.clang"
    if [ ! -f "$want" ]; then
        echo "  $base: no .clang beside it - the oracle's answer is what makes it a case"
        continue
    fi
    verdict=$(head -1 "$want")
    # A `.target` names the one target whose code generator still answers so - the C6000's walker since M5.3 took
    # arm64's away: counted as open there, not run on this host, whose own answer the case in tests/cases holds.
    if [ -f "$DIR/$base.target" ]; then
        open_count=$((open_count + 1)); elsewhere=$((elsewhere + 1))
        printf '  %-34s %s\n' "$base" "OPEN   on $(head -1 "$DIR/$base.target") only - not run here"
        continue
    fi
    # A `.flags` is the mode a program is wrong in (`-templates=subst`), its first line: compiled so, and closed only when that agrees.
    flags=""; under=""
    if [ -f "$DIR/$base.flags" ]; then
        flags=$(head -1 "$DIR/$base.flags" | tr -d '\r')
        under="   (under $flags)"
    fi

    if cxx1 $std $flags "$src" -o "$OUT/$base.exe" > "$OUT/$base.err" 2>&1; then
        ( ulimit -t 10; "$OUT/$base.exe" ) > "$OUT/$base.out" 2>/dev/null || true
        if [ "$verdict" = "REFUSE" ]; then
            state="OPEN   over-accepts what clang refuses"
        else
            tail -n +2 "$want" > "$OUT/$base.want"
            if diff -q "$OUT/$base.want" "$OUT/$base.out" > /dev/null 2>&1; then
                state="closed"
            else
                state="OPEN   compiles, and prints something else"
            fi
        fi
    elif cxx1 $std $flags -S "$src" -o "$OUT/$base.s" > "$OUT/$base.serr" 2>&1; then
        # Compiled, and the link failed: no refusal - an accepted program whose link lacks a function is open either way.
        if [ "$verdict" = "REFUSE" ]; then
            state="OPEN   over-accepts what clang refuses, and its link fails"
        else
            state="OPEN   compiles, and its link fails"
        fi
    else
        rc=$?     # the second compile's: past 128, a signal's end is no refusal
        if [ $rc -gt 128 ]; then
            state="OPEN   ends on a signal, no refusal"
        elif [ "$verdict" = "REFUSE" ]; then
            state="closed"
        else
            state="OPEN   refuses what clang compiles"
        fi
    fi

    if [ "$state" = "closed" ]; then
        closed=$((closed + 1))
        echo "  closed $base - move it to tests/cases and delete it from here$under"
    else
        open_count=$((open_count + 1))
        printf '  %-34s %s\n' "$base" "$state$under"
        if [ -n "$only" ]; then
            echo "    clang:"; sed 's/^/      /' "$want"
            echo "    cxx1:"; head -3 "$OUT/$base.err" "$OUT/$base.out" 2>/dev/null | sed 's/^/      /'
        fi
    fi
done

echo "open.sh: $open_count still differ from clang, $closed now agree ($elsewhere of the first on another target only)"
exit 0
