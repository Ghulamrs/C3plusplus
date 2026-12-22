#!/bin/sh
# How tests/subst.sh writes its six records, tested with no compiler: a script that prints planted counts stands in for it,
# over a scratch tree of one case and scratch records. Each record: equal is unchanged, lower is written, higher or a new
# row is refused with the file byte for byte as it was, a raise is written with its reason, a broken measure writes nothing.
#   tests/subst-record.sh              SUBST_SH=<file> tests another subst.sh (one before cx-mend2 fails)
cd "$(dirname "$0")/.." || exit 2
SUBST_SH=${SUBST_SH:-tests/subst.sh}
TOP=$(pwd)/tests/out-subst-record
rm -rf "${TOP:?}"; mkdir -p "$TOP"
REASON='two new cases bring them'
unset SUBST_RECORD SUBST_RAISE CXX1_TEMPLATE_SUBST

# plant: what the stand-in prints, from the counts in the variables - each step of subst.sh greps its own lines of it.
plant() {
    { echo "-check=templates: bodies=9 held=1 same=1"
      echo "-check=templates unread class-members ($unread): a first reason"
      [ -z "$reason2" ] || echo "-check=templates unread class-members ($reason2): a second reason"
      echo "-check=templates declarations class-members: bodies=9 read=$read unread=$unread same=0 text=0 shape=$shape unreplayed=0"
      [ -z "$door2" ] || echo "-check=templates declarations aliases: bodies=1 read=1 unread=0 same=0 text=0 shape=0 unreplayed=0"
      echo "-check=templates declaration shape: tests/cases/a.cpp:3:1"
      [ -z "$place2" ] || echo "-check=templates declaration shape: tests/cases/a.cpp:4:1"
      echo "template-census: function=0 by-substitution=1"
      echo "-check=templates replay ($outside): replayed: its made body is outside the lowering"
      echo "-check=templates falling back=0 functions=$outside"
      [ "$whole" = 0 ] || echo "-check=templates unit: replayed whole"
    } > plant/host
    for a in x86_64-linux x86_64-windows tms6747; do
        case $a in x86_64-linux) n=$linux c=$apart ;; x86_64-windows) n=4 c=$apartwin ;; *) n=4 c=0 ;; esac
        { echo "-check=templates: bodies=9 held=1 same=1"
          [ "$c" -lt 1 ] || echo "-check=templates frame (1): differ: one"
          [ "$c" -lt 2 ] || echo "-check=templates frame (1): differ: two"
          [ "$c" -lt 3 ] || echo "-check=templates made (1): differ: three"
          echo "-check=templates falling back=$n functions=0"
          echo "-check=templates falling back (1): one"
          [ "$reasons" -lt 2 ] || echo "-check=templates falling back (1): two"
          [ "$reasons" -lt 3 ] || echo "-check=templates falling back (1): three"
        } > plant/$a
    done
    cp plant/host tests/cases/a.templates
}
base() { unread=2 reason2= read=7 shape=1 door2= place2= outside=2 whole=0 linux=4 apart=2 apartwin=0 reasons=2; }

# go <env...>: the step under test run on the plant, its output in out.log and its status in rc.
go() { env CXX1=./cxx3 JOBS=1 "$@" sh tests/subst.sh "$step" > out.log 2>&1; rc=$?; }
no() { echo "FAIL subst-record $name: $*"; failed=$((failed + 1)); }
kept() { cmp -s "$rec" keep || no "$1: the record is not as it was"; }
reset() { cp keep "$rec"; base; }

# refused <what> [env...]: the step fails, names the count as old -> new, and leaves the record alone.
refused() {
    what=$1; shift; plant; go SUBST_RECORD=1 "$@"
    [ "$rc" -ne 0 ] || no "$what: accepted, status 0"
    grep -q "^FAIL .*: .* -> " out.log || no "$what: no FAIL names it, old -> new"
    kept "$what"; checks=$((checks + 1)); cp keep "$rec"
}
# written <what> <line of the record>: the step passes and the record holds the line and is no longer what it was.
written() {
    plant; go SUBST_RECORD=1
    [ "$rc" -eq 0 ] || no "$1: status $rc"
    grep -qxF -- "$2" "$rec" || no "$1: the record does not say '$2'"
    ! cmp -s "$rec" keep || no "$1: not written"
    checks=$((checks + 1)); reset
}
# raised <what> <line> <old -> new>: refused without a reason or with a short one, written with one and counted from then on.
raised() {
    what=$1; plant
    for r in '' 'two words'; do
        go SUBST_RECORD=1 SUBST_RAISE="$r"; [ "$rc" -ne 0 ] || no "$what: a raise for '$r' accepted"; kept "$what, reason '$r'"; cp keep "$rec"; done
    go SUBST_RAISE="$REASON"; [ "$rc" -ne 0 ] || no "$what: SUBST_RAISE without SUBST_RECORD accepted"; kept "$what, no SUBST_RECORD"
    go SUBST_RECORD=1 SUBST_RAISE="$REASON"
    [ "$rc" -eq 0 ] || no "$what: a raise with a reason, status $rc"
    grep -qxF -- "$2" "$rec" || no "$what: the raised record does not say '$2'"
    grep -q "^# raised [0-9-]*: .*$3 | $REASON\$" "$rec" || no "$what: no raise line with $3 and its reason"
    cp "$rec" raised; go X=1
    [ "$rc" -eq 0 ] || no "$what: the raised record does not hold its own run, status $rc"
    grep -q "[1-9][0-9]* raises in " out.log || no "$what: a later run does not say how many raises the record holds"
    cmp -s "$rec" raised || no "$what: a run without SUBST_RECORD wrote the record"
    checks=$((checks + 1)); reset
}

test_record() {
    name=$1; step=$1; failed=0; checks=0; T=$TOP/$1
    mkdir -p "$T/tests/cases" "$T/tools" "$T/src" "$T/plant" || exit 2
    cp "$SUBST_SH" "$T/subst.full"; cp tools/census "$T/tools/census"
    cd "$T" || exit 2
    # The probes of the census name real cases and their counts: the net's lines stand before them.
    sed "/^    # The probes, on M8.2's census (/,/^    done < tests\/subst-made.list/d" subst.full > tests/subst.sh
    printf '#!/bin/sh\na=host\nwhile [ $# -gt 0 ]; do [ "$1" != -arch ] || a=$2; shift; done\ncat plant/$a\n' > cxx3; chmod +x cxx3
    echo 'int a;' > tests/cases/a.cpp; echo 'int a;' > src/a.cpp
    rec=tests/subst-$1.ceiling
    case $1 in
    bodies|self) [ "$1" = self ] || rec=tests/subst-cases.ceiling
        printf '%s\n' '2 class-members | a first reason' 'door class-members bodies=9 read=7 unread=2 shape=1' 'shape a.cpp:3:1' > "$rec" ;;
    census) rec=tests/subst-net.ceiling; printf '%s\n' 'outside 2' 'whole 0' > "$rec" ;;
    fallbacks) printf '%s\n' 'x86_64-windows 4' 'x86_64-linux 4' > "$rec" ;;
    suite) printf '%s\n' '# the header stays' 'x86_64-windows 4 2' 'x86_64-linux 4 2' 'tms6747 4 2' > "$rec" ;;
    check) rec=tests/subst-check.known; printf '%s\n' '# the header stays' 'a x86_64-linux 2 | the frame alone' > "$rec" ;;
    esac
    cp "$rec" keep; base; plant
    go SUBST_RECORD=1; [ "$rc" -eq 0 ] || no "equal: status $rc"; kept equal; checks=$((checks + 1)); cp keep "$rec"
    go X=1; [ "$rc" -eq 0 ] || no "held: status $rc"; kept held; checks=$((checks + 1))
    case $1 in
    bodies|self)
        unread=1 read=8; written lower '1 class-members | a first reason'
        unread=3 read=6; refused higher; base; reason2=1; refused 'a new reason'; base; door2=1; refused 'a new door'
        base; shape=2; refused 'more shapes'; base; place2=1; refused 'a new shape'; base; read=6; refused 'fewer read'
        base; reason2=1; raised raise '1 class-members | a second reason' 'none -> 1' ;;
    census)
        outside=1; written lower 'outside 1'
        outside=3; refused higher; base; whole=1; refused 'a unit whole'
        base; grep -v whole keep > "$rec"; cp "$rec" keep2; mv keep keep1; mv keep2 keep; refused 'a row the record lacks'; mv keep1 keep; reset
        outside=3; raised raise 'outside 3' '2 -> 3' ;;
    fallbacks)
        linux=3; written lower 'x86_64-linux 3'
        linux=5; refused higher
        base; grep -v linux keep > "$rec"; cp "$rec" keep2; mv keep keep1; mv keep2 keep; refused 'a target the record lacks'; mv keep1 keep; reset
        linux=5; raised raise 'x86_64-linux 5' '4 -> 5' ;;
    suite)
        linux=3; written lower 'x86_64-linux 3 2'; reasons=1; written 'fewer reasons' 'tms6747 4 1'
        linux=5; refused higher; base; reasons=3; refused 'more reasons'; reasons=1 linux=5; refused 'one lower, one higher'
        base; grep -v tms keep > "$rec"; cp "$rec" keep2; mv keep keep1; mv keep2 keep; refused 'a target the record lacks'; mv keep1 keep; reset
        linux=5; raised raise 'x86_64-linux 5 2' '4 -> 5' ;;
    check)
        apart=1; written lower 'a x86_64-linux 1 | the frame alone'; apart=0; written 'a row gone' '# the header stays'
        apart=3; refused higher; base; apartwin=1; refused 'a new row'
        base; apart=3; raised raise 'a x86_64-linux 3 | the frame alone' '2 -> 3'
        apartwin=1; raised 'a new row raised' "a x86_64-windows 1 | $REASON" 'none -> 1'
        echo 'a x86_64-linux 2' > "$rec"; plant; go X=1; [ "$rc" -ne 0 ] || no 'a row without a reason passes'; checks=$((checks + 1)); reset ;;
    esac
    : > plant/host; for a in x86_64-linux x86_64-windows tms6747; do : > plant/$a; done
    go SUBST_RECORD=1; [ "$rc" -ne 0 ] || no 'a compiler that says nothing: accepted'; kept 'a compiler that says nothing'; checks=$((checks + 1))
    echo "subst-record.sh $name: $checks checks, $failed failed"
    [ "$failed" -eq 0 ]
}

for r in bodies self census fallbacks suite check; do (test_record $r) > "$TOP/$r.log" 2>&1 & done
wait
bad=0
for r in bodies self census fallbacks suite check; do
    cat "$TOP/$r.log"; grep -q '^subst-record.sh .* 0 failed$' "$TOP/$r.log" || bad=$((bad + 1)); done
echo "subst-record.sh: 6 records, $bad failed"
[ "$bad" -eq 0 ]
