#!/bin/sh
# M8.2's switch held by a gate (R109): -templates=subst is off by default, so nothing else runs it.
#   1. run.sh and typed.sh with CXX1_TEMPLATE_SUBST=1, at -O0 and -O2 (this host's target);
#   2. the census over every case with the switch on: the function door, each body made with no replay or replayed by reason;
#   3. the probes, on M8.2's census: template-subst's shapes made with no replay, template-subst-call's calls bound at the
#      definition ([temp.nondep]), template-subst-depcall's dependent-name calls resolved at the instantiation, the rest by reason;
#   4. bodies (M8.1, kept past M8.2): -check=templates over every case - each template body a replay reads, held against
#      the first read of the same body, summed; a case with a .templates beside it prints that record.
#   5. self (M8.1): -check=templates over the compiler's own sources, as tools/self-host lists them.
#   6. fallbacks: tools/census over the compiler's own sources for the Windows and the Linux ABI, each back= under its
#      line of tests/subst-fallbacks.ceiling.
#   7. same: every case and every probe of tests/probes compiled in both modes, for both targets at -O0 and -O2 - refused
#      alike, or the same code up to the order of functions; tests/subst-same.known names each exception with its reason.
# **The ceiling** (M8.1 commit 5's first condition): a body a read declines is a refusal by name, and bodies and self
# hold each door's count by reason under tests/subst-cases.ceiling and tests/subst-self.ceiling - a reason not recorded
# or a count above its record fails; a count below asks for the record again (SUBST_RECORD=1 writes both).
# It fails on any failed case or a probe that does not count as recorded.
#   8. check: -check=templates under the switch over every case, both ABIs: each line that says a made body, frame or shell
#      differs from its replay, or that the check failed, is one tests/subst-check.known records, a count a case and target.
#   9. suite: the suite's bodies made by replay under the switch and their distinct reasons, for each target that
#      tests/subst-suite.ceiling names: a count there only goes down.
#   tests/subst.sh [run|typed|census|bodies|self|fallbacks|same|check|suite]...   (all nine by default)
cd "$(dirname "$0")/.."
CXX1="${CXX1:-./cxx3.exe}"
JOBS=${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)}
OUT=tests/out-subst
export CXX1 OUT
steps="${*:-run typed census bodies self fallbacks same check suite}"
bad=0
mkdir -p "$OUT"
# ceiling <corpus> <suffix>: from $OUT/*.<suffix>, the unread bodies ("count door | reason"), each door's sums ("door <name>
# bodies= read= unread= shape=") and each read whose tree differs in shape from its replay ("shape <file:line:col>"), against
# the record: a reason new or above its count, a door's read below or shape above its record, or a new shape fails (M8rev M3).
ceiling() {
    rec=tests/subst-$1.ceiling; now=$OUT/$1.unread
    { cat "$OUT"/*."$2" | tr -d '\r' | sed -n 's/^-check=templates unread\([^(]*\)(\([0-9]*\)): /\2 \1| /p' |
          awk '{n=$1; $1=""; s[$0]+=n} END {for (k in s) printf "%d%s\n", s[k], k}' | LC_ALL=C sort -t' ' -k2
      cat "$OUT"/*."$2" | tr -d '\r' | sed -n 's/^-check=templates declarations: functions=/door functions bodies=/p
          s/^-check=templates declarations \([^:]*\): bodies=/door \1 bodies=/p' |
          awk '{if (!($2 in b)) d[++k] = $2; for (i = 3; i <= NF; i++) { split($i, kv, "="); v[$2, kv[1]] += kv[2] } b[$2] = 1}
               END {for (i = 1; i <= k; i++) printf "door %s bodies=%d read=%d unread=%d shape=%d\n", d[i], v[d[i], "bodies"], v[d[i], "read"], v[d[i], "unread"], v[d[i], "shape"]}' | LC_ALL=C sort
      cat "$OUT"/*."$2" | tr -d '\r' | sed -n 's|^-check=templates declaration shape: \(.*[/\\]\)\{0,1\}\([^/\\ ]*:[0-9]*:[0-9]*\)$|shape \2|p' | LC_ALL=C sort -u
    } > "$now"
    [ -z "$SUBST_RECORD" ] || cp "$now" "$rec"
    [ -f "$rec" ] || { echo "FAIL $1: no $rec (SUBST_RECORD=1 writes it)"; bad=$((bad + 1)); return; }
    awk -v corpus="$1" -v rec="$rec" '
        function field(line, name,   i, kv, w) { split(line, w, " "); for (i in w) if (split(w[i], kv, "=") == 2 && kv[1] == name) return kv[2] + 0; return 0 }
        FILENAME == rec && $1 == "door" { door[$2] = $0; next }
        FILENAME == rec && $1 == "shape" { shape[$2] = 1; ns++; next }
        FILENAME == rec { n = $1; $1 = ""; c[$0] = n; ct += n; nr++; next }
        $1 == "door" { sd[$2] = 1
          if (!($2 in door)) { printf "FAIL %s: a door the ceiling does not record: %s\n", corpus, $0; f++; next }
          if (field($0, "read") < field(door[$2], "read")) { printf "FAIL %s: door %s read %d, below the floor of %d\n", corpus, $2, field($0, "read"), field(door[$2], "read"); f++ }
          else if (field($0, "read") > field(door[$2], "read")) low++
          if (field($0, "shape") > field(door[$2], "shape")) { printf "FAIL %s: door %s shape %d, above the record of %d\n", corpus, $2, field($0, "shape"), field(door[$2], "shape"); f++ }
          next }
        $1 == "shape" { if (!($2 in shape)) { printf "FAIL %s: a read differs in shape from its replay at %s, not recorded\n", corpus, $2; f++ } else nsn++; next }
        { n = $1; $1 = ""; seen[$0] = 1; t += n
          if (!($0 in c)) { printf "FAIL %s: a reason the ceiling does not record (%d):%s\n", corpus, n, $0; f++ }
          else if (n > c[$0]) { printf "FAIL %s: %d above the ceiling of %d:%s\n", corpus, n, c[$0], $0; f++ }
          else if (n < c[$0]) low++ }
        END { for (k in c) if (!(k in seen)) low++
              for (k in door) if (!(k in sd)) { if (field(door[k], "read") > 0) { printf "FAIL %s: door %s read nothing, below the floor of %d\n", corpus, k, field(door[k], "read"); f++ } }
              printf "subst.sh ceiling %s: %d unread under a ceiling of %d in %d reasons; %d shapes of %d recorded\n", corpus, t, ct, nr, nsn, ns
              if (low) printf "    %d counts are below the record (or read above it): record again (SUBST_RECORD=1 sh tests/subst.sh bodies self)\n", low
              exit f != 0 }' "$rec" "$now" || bad=$((bad + 1))
}
for step in $steps; do case "$step" in
run|typed)
    for level in -O0 -O2; do
        # typed.sh quotes $CXX1 as one word: the level goes in through a wrapper.
        log="$OUT/$step$level.log"; w="$(pwd)/$OUT/cxx$level"
        printf '#!/bin/sh\nexec %s %s "$@"\n' "$CXX1" "$level" > "$w"; chmod +x "$w"
        CXX1_TEMPLATE_SUBST=1 CXX1="$w" JOBS=$JOBS sh tests/$step.sh > "$log" 2>&1; rc=$?
        line=$(grep "^$step.sh: [0-9]* passed" "$log" | tail -1)
        echo "subst.sh $step $level: $line (rc $rc)"
        case "$line" in "$step.sh: 0 passed"*|"") rc=1 ;; esac
        [ "$rc" -eq 0 ] || { grep '^FAIL' "$log" | head -10; bad=$((bad + 1)); }
    done ;;
census)
    ls tests/cases/*.cpp | grep -v '\.part\.cpp$' | while read src; do [ -f "${src%.cpp}.error" ] || echo "$src"; done |
        xargs -P "$JOBS" -n 1 sh -c 'CXX1_TEMPLATE_SUBST=1 CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -S "$0" -o /dev/null > "$OUT/$(basename "$0" .cpp).census" 2>&1'
    cat "$OUT"/*.census | grep '^template-census:' | tr ' ' '\n' | grep = | tr '=' ' ' |
        awk -v units="$(cat "$OUT"/*.census | grep -c '^template-census:')" '{s[$1]+=$2} END {printf "subst.sh census: %d by substitution, %d through the function door of %d function bodies over %d units\n", s["by-substitution"], s["function"], s["function"] + s["by-substitution"], units}'
    # M8.2's own, of the bodies through the door: made with no replay, or replayed by reason.
    cat "$OUT"/*.census | tr -d '\r' | sed -n 's/^-check=templates replay (\([0-9]*\)): /\1 /p' |
        awk '{n=$1; $1=""; s[$0]+=n} END {for (k in s) printf "    %6d M8.2:%s\n", s[k], k}' | sort -rn
    # The trial's net (Driver::compile): bodies replayed because their made form was outside the lowering, and units compiled
    # whole in the default mode because their trial failed, each under tests/subst-net.ceiling; neither count rises.
    net="outside $(cat "$OUT"/*.census | tr -d '\r' | sed -n 's/^-check=templates replay (\([0-9]*\)): .*its made body is outside the lowering$/\1/p' | awk '{s += $1} END {print s + 0}')
whole $(cat "$OUT"/*.census | grep -c '^-check=templates unit: replayed whole')"
    [ -z "$SUBST_RECORD" ] || echo "$net" > tests/subst-net.ceiling
    echo "subst.sh net: $(echo $net)"
    echo "$net" | while read what n; do
        rec=$(sed -n "s/^$what //p" tests/subst-net.ceiling)
        [ "$n" -le "${rec:--1}" ] || echo "FAIL net: $what $n above the ceiling of ${rec:-none}"
        [ "$n" -ge "${rec:-0}" ] || echo "    $what $n is below the ceiling of $rec: record again (SUBST_RECORD=1 sh tests/subst.sh census)"
    done > "$OUT/net.verdict"
    cat "$OUT/net.verdict"; bad=$((bad + $(grep -c '^FAIL' "$OUT/net.verdict")))
    # Every function body the replay makes says why: in each unit the function door's reasons sum to its functions=.
    for f in "$OUT"/*.census; do
        tr -d '\r' < "$f" | awk -v u="$(basename "$f" .census)" '
            /^-check=templates replay \([0-9]*\): replayed: / { n = $3; gsub(/[^0-9]/, "", n); r += n }
            /^-check=templates falling back=/ { for (i = 1; i <= NF; i++) if ($i ~ /^functions=/) { split($i, kv, "="); fn = kv[2] } }
            END { if (r + 0 != fn + 0) printf "FAIL census: %s: %d function bodies replayed, %d with a reason\n", u, fn, r }'
    done > "$OUT/reasons.verdict"
    head -10 "$OUT/reasons.verdict"; bad=$((bad + $(grep -c '^FAIL' "$OUT/reasons.verdict")))
    echo "subst.sh census: $(grep -c '^FAIL' "$OUT/reasons.verdict") units replay a function body with no reason"
    # The probes, on M8.2's census (2026-11-19, decision ii): what substitutes with no replay, and beside one under the check;
    # each refused shape replayed with its reason.
    for p in template-subst template-subst-refused template-subst-call template-subst-depcall template-subst-deduce template-subst-order template-subst-ref template-subst-arg template-subst-class template-subst-adl template-subst-nest template-subst-classarg template-subst-value template-subst-nontype template-subst-bound template-subst-fwd template-subst-fwdclass template-subst-cast template-subst-castptr template-subst-spec template-subst-member template-subst-plain template-subst-mcall template-subst-assign value-init-member-defaults-template; do for how in plain check g; do
        case $how in plain) f= ;; check) f=-check=templates ;; g) f=-g ;; esac
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo $f -templates=subst -S tests/cases/$p.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/$p.$how"
    done; done
    probe() { grep -qxF -- "$3" "$OUT/$1.$2" || { echo "FAIL $1 ($2): no \"$3\""; bad=$((bad + 1)); }; }      # <case> <how> <line>
    # template-subst and template-subst-refused, decision ii's two: every body M8.2's, none by reason, the stand-in taking none.
    for p in template-subst template-subst-refused; do for how in plain check g; do
        grep -q '^template-census: .* by-substitution=0$' "$OUT/$p.$how" || { echo "FAIL $p ($how): the stand-in substituted"; bad=$((bad + 1)); }
        ! grep -q '^-check=templates replay ([0-9]*): replayed: ' "$OUT/$p.$how" || { echo "FAIL $p ($how): a body replayed by reason"; bad=$((bad + 1)); }
    done; done
    for how in plain g; do
        probe template-subst $how "-check=templates replay (42): substituted with no replay"
        probe template-subst-refused $how "-check=templates replay (12): substituted with no replay"
        probe template-subst-call $how "-check=templates replay (10): substituted with no replay"
        probe template-subst-depcall $how "-check=templates replay (10): substituted with no replay"
        probe template-subst-deduce $how "-check=templates replay (16): substituted with no replay"
        probe template-subst-order $how "-check=templates replay (14): substituted with no replay"
        probe template-subst-ref $how "-check=templates replay (16): substituted with no replay"
        probe template-subst-arg $how "-check=templates replay (20): substituted with no replay"
        probe template-subst-class $how "-check=templates replay (4): substituted with no replay"
        probe template-subst-adl $how "-check=templates replay (11): substituted with no replay"
        probe template-subst-nest $how "-check=templates replay (9): substituted with no replay"
        probe template-subst-classarg $how "-check=templates replay (20): substituted with no replay"
        probe template-subst-nontype $how "-check=templates replay (6): substituted with no replay"
        probe template-subst-bound $how "-check=templates replay (7): substituted with no replay"
        probe template-subst-fwd $how "-check=templates replay (15): substituted with no replay"
        probe template-subst-fwdclass $how "-check=templates replay (10): substituted with no replay"
        probe template-subst-cast $how "-check=templates replay (7): substituted with no replay"
        probe template-subst-castptr $how "-check=templates replay (8): substituted with no replay"
        probe template-subst-spec $how "-check=templates replay (8): substituted with no replay"
        probe template-subst-member $how "-check=templates replay (4): substituted with no replay"
        probe template-subst-plain $how "-check=templates replay (6): substituted with no replay"
        probe template-subst-mcall $how "-check=templates replay (5): substituted with no replay"
        probe template-subst-assign $how "-check=templates replay (3): substituted with no replay"
        probe value-init-member-defaults-template $how "-check=templates replay (3): substituted with no replay"
    done
    probe template-subst check "-check=templates replay (42): beside a replay, under -check=templates"
    probe template-subst check "-check=templates made (42): equal"
    probe template-subst-refused check "-check=templates replay (12): beside a replay, under -check=templates"
    probe template-subst-refused check "-check=templates made (12): equal"
    probe template-subst-call check "-check=templates made (10): equal"
    probe template-subst-depcall check "-check=templates made (10): equal"
    probe template-subst-deduce check "-check=templates made (16): equal"
    probe template-subst-order check "-check=templates made (14): equal"
    probe template-subst-ref check "-check=templates made (16): equal"
    probe template-subst-arg check "-check=templates made (20): equal"
    probe template-subst-class check "-check=templates made (4): equal"
    probe template-subst-adl check "-check=templates made (11): equal"
    probe template-subst-nest check "-check=templates made (9): equal"
    probe template-subst-classarg check "-check=templates made (20): equal"
    probe template-subst-classarg check "-check=templates frame (20): equal"
    probe template-subst-nontype check "-check=templates made (6): equal"
    probe template-subst-bound check "-check=templates made (7): equal"
    probe template-subst-fwd check "-check=templates made (15): equal"
    probe template-subst-fwdclass check "-check=templates made (10): equal"
    probe template-subst-cast check "-check=templates made (7): equal"
    probe value-init-member-defaults-template check "-check=templates made (3): equal"
    probe value-init-member-defaults-template check "-check=templates frame (3): equal"
    probe template-subst-cast check "-check=templates subst (1): replayed: a cast to its operand's own type, which the replay records as its operand; C-style to a scalar"
    probe template-subst-cast check "-check=templates subst (2): replayed: a cast to its operand's own type, which the replay records as its operand; functional to a scalar"
    probe template-subst-cast check "-check=templates subst (2): replayed: a cast to its operand's own type, which the replay records as its operand; static_cast to a scalar"
    probe template-subst-castptr check "-check=templates made (8): equal"
    probe template-subst-castptr check "-check=templates frame (8): equal"
    probe template-subst-spec check "-check=templates made (8): equal"
    probe template-subst-member check "-check=templates made (4): equal"
    probe template-subst-plain check "-check=templates made (6): equal"
    probe template-subst-assign check "-check=templates made (3): equal"
    probe template-subst-mcall check "-check=templates made (5): equal"
    probe template-subst-mcall check "-check=templates frame (5): equal"
    probe template-subst-mcall check "-check=templates subst (1): replayed: a member call on a bound class of a function a base at a nonzero offset declares, whose conversion the replay lays a slot for; its callee a member of a bound class through . or ->"
    probe template-subst-member check "-check=templates subst (1): replayed: a reference or pointer to a bound class's base at a nonzero offset, whose conversion the replay lays a slot for"
    probe template-subst-mcall check "-check=templates subst (1): replayed: a bound class's virtual member function, which the replay calls through its slot; its callee a member of a bound class through . or ->"
    probe template-subst-value check "-check=templates subst (2): replayed: a static local, its object the read's under the pattern's name, which the replay defines under its own"
    probe template-subst-value check "-check=templates subst (1): replayed: a value-dependent name the binding does not fold, bound by name"
    probe template-subst-value check "-check=templates subst (2): replayed: a 'case' in the body, its value over a parameter or a form left to the replay"
    # A by-value class parameter with a destructor on the Microsoft ABI, whose callee destroys it: made from the read.
    for pn in template-subst-byvaldtor:3 template-subst-byvaltag:2; do
        p=${pn%:*} n=${pn#*:}
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch x86_64-windows -check=templates -templates=subst -S tests/cases/$p.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/$p.win"
        probe $p win "-check=templates frame ($n): equal"
        probe $p win "-check=templates made ($n): equal"
    done
    # A noexcept member whose deduced call may throw: the Microsoft ABI wraps none, and its body is made from the read.
    CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch x86_64-windows -check=templates -templates=subst -S tests/cases/template-subst-noexcept-throws.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-noexcept-throws.win"
    probe template-subst-noexcept-throws win "-check=templates made (6): member: equal"
    # A mem-initialiser from `std::move(v)`, an xvalue of the member's class, made from the read; a const xvalue's copy replays.
    CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -templates=subst -S tests/cases/template-subst-movemember.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-movemember.plain"
    probe template-subst-movemember plain "-check=templates replay (3): member: substituted with no replay"
    probe template-subst-movemember plain "-check=templates replay (1): member: replayed: a class member's mem-initialiser: a call a function template may answer over a call returning an rvalue reference or nothing"
    # A member template with a default, of a class bound with a pack: its trial substituted and declared as formed.
    for how in plain check; do
        case $how in plain) f= ;; check) f=-check=templates ;; esac
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo $f -templates=subst -S tests/cases/template-subst-packmember.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-packmember.$how"
        probe template-subst-packmember $how "-check=templates sfinae trial (2): substituted: formed, declared from the substituted signature"
    done
    probe template-subst-packmember check "-check=templates sfinae trial (2): held: a member template formed as the replay read it"
    # An `auto` local of a class with a destructor: made equal to its replay, frame and landing pads, on both ABIs.
    for arch in x86_64-linux x86_64-windows; do
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -check=templates -templates=subst -S tests/cases/template-subst-autodtor.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-autodtor.$arch"
        probe template-subst-autodtor $arch "-check=templates frame (2): equal"
        probe template-subst-autodtor $arch "-check=templates made (2): equal"
    done
    # `: second()` of a class whose default constructor takes defaults: replayed by reason, so no frame held apart.
    for arch in x86_64-linux x86_64-windows; do
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -check=templates -templates=subst -S tests/cases/template-subst-meminit-defaultargs.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-meminit-defaultargs.$arch"
        ! grep -q '^-check=templates frame (.*differ' "$OUT/template-subst-meminit-defaultargs.$arch" || { echo "FAIL template-subst-meminit-defaultargs ($arch): a frame differs"; bad=$((bad + 1)); }
    done
    # A converting constructor template of a class template, made from the read under both layers, on both ABIs.
    for arch in x86_64-linux x86_64-windows; do
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-convertingmember.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-convertingmember.$arch"
        probe template-subst-convertingmember $arch "-check=templates replay (1): member template: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-directmember.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-directmember.$arch"
        probe template-subst-directmember $arch "-check=templates replay (3): member template: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-functionaddress.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-functionaddress.$arch"
        probe template-subst-functionaddress $arch "-check=templates replay (2): member template: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-trivialnew.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-trivialnew.$arch"
        probe template-subst-trivialnew $arch "-check=templates replay (2): member template: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-trivialcopy.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-trivialcopy.$arch"
        probe template-subst-trivialcopy $arch "-check=templates replay (3): member: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-temporaryloser.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-temporaryloser.$arch"
        probe template-subst-temporaryloser $arch "-check=templates replay (6): member: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-keptvalue.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-keptvalue.$arch"
        probe template-subst-keptvalue $arch "-check=templates replay (31): member: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-refargument.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-refargument.$arch"
        probe template-subst-refargument $arch "-check=templates replay (4): substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-defaultedmember.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-defaultedmember.$arch"
        probe template-subst-defaultedmember $arch "-check=templates replay (3): member: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-hashcall.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-hashcall.$arch"
        probe template-subst-hashcall $arch "-check=templates replay (28): member: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-convertingowner.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-convertingowner.$arch"
        probe template-subst-convertingowner $arch "-check=templates replay (1): member template: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-rvalueoverload.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-rvalueoverload.$arch"
        probe template-subst-rvalueoverload $arch "-check=templates replay (2): member: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-heldtemporary.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-heldtemporary.$arch"
        probe template-subst-heldtemporary $arch "-check=templates replay (5): member: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-nestedtemporary.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-nestedtemporary.$arch"
        probe template-subst-nestedtemporary $arch "-check=templates replay (5): member: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-classmember.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-classmember.$arch"
        probe template-subst-classmember $arch "-check=templates replay (2): member: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-mapclassvalue.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-mapclassvalue.$arch"
        probe template-subst-mapclassvalue $arch "-check=templates replay (48): member: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-mapdtorvalue.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-mapdtorvalue.$arch"
        probe template-subst-mapdtorvalue $arch "-check=templates replay (48): member: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-meminit-value.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-meminit-value.$arch"
        probe template-subst-meminit-value $arch "-check=templates replay (2): member: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-arrowmember.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-arrowmember.$arch"
        probe template-subst-arrowmember $arch "-check=templates replay (57): member: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-mapmembervalue.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-mapmembervalue.$arch"
        probe template-subst-mapmembervalue $arch "-check=templates replay (65): member: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-packcall.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-packcall.$arch"
        probe template-subst-packcall $arch "-check=templates replay (6): substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-makeowned.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-makeowned.$arch"
        probe template-subst-makeowned $arch "-check=templates replay (4): substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-rangeinsert.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-rangeinsert.$arch"
        probe template-subst-rangeinsert $arch "-check=templates replay (4): member template: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-enableifdefault.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-enableifdefault.$arch"
        probe template-subst-enableifdefault $arch "-check=templates default (3): made: a type, deduced"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-elementarg.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-elementarg.$arch"
        probe template-subst-elementarg $arch "-check=templates replay (2): member: substituted with no replay"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-aheadcount.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-aheadcount.$arch"
        probe template-subst-aheadcount $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        $CXX1 -nologo -arch $arch -check=templates -templates=subst -S tests/cases/template-subst-memberargs.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-memberargs.$arch"
        probe template-subst-memberargs $arch "-check=templates declarations class-members: bodies=1 read=1 unread=0 same=0 text=1 shape=0 unreplayed=0"
        probe template-subst-memberargs $arch "-check=templates declarations member-templates: bodies=1 read=1 unread=0 same=0 text=1 shape=0 unreplayed=0"
        $CXX1 -nologo -arch $arch -check=templates -templates=subst -S tests/cases/template-subst-range-for-member.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-range-for-member.$arch"
        probe template-subst-range-for-member $arch "-check=templates declarations: functions=47 read=47 unread=0 same=0 text=2 shape=0 unreplayed=45"
        probe template-subst-range-for-member $arch "-check=templates declarations member-templates: bodies=8 read=8 unread=0 same=0 text=1 shape=0 unreplayed=7"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-member-template-dependent-call.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-member-template-dependent-call.$arch"
        probe template-subst-member-template-dependent-call $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-member-template-declared-first.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-member-template-declared-first.$arch"
        probe template-subst-member-template-declared-first $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-pair-of-pairs-less.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-pair-of-pairs-less.$arch"
        probe template-subst-pair-of-pairs-less $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-meminit-moved-aggregate.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-meminit-moved-aggregate.$arch"
        probe template-subst-meminit-moved-aggregate $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-meminit-member-copy.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-meminit-member-copy.$arch"
        probe template-subst-meminit-member-copy $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-bound-member-element.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-bound-member-element.$arch"
        probe template-subst-bound-member-element $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-local-typedef.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-local-typedef.$arch"
        probe template-subst-local-typedef $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-minmax-class.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-minmax-class.$arch"
        probe template-subst-minmax-class $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-unique-pointer.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-unique-pointer.$arch"
        probe template-subst-unique-pointer $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-element-operator.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-element-operator.$arch"
        probe template-subst-element-operator $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-deref-deduced.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-deref-deduced.$arch"
        probe template-subst-deref-deduced $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-return-local.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-return-local.$arch"
        probe template-subst-return-local $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-return-param.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-return-param.$arch"
        probe template-subst-return-param $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-element-arrow.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-element-arrow.$arch"
        probe template-subst-element-arrow $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-array-bound.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-array-bound.$arch"
        probe template-subst-array-bound $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-forward-array.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-forward-array.$arch"
        probe template-subst-forward-array $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-find-literal.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-find-literal.$arch"
        probe template-subst-find-literal $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-member-moved.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-member-moved.$arch"
        probe template-subst-member-moved $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-held-new.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-held-new.$arch"
        probe template-subst-held-new $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-arrow-after-new.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-arrow-after-new.$arch"
        probe template-subst-arrow-after-new $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-plain-new.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-plain-new.$arch"
        probe template-subst-plain-new $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-arrow-member-call.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-arrow-member-call.$arch"
        probe template-subst-arrow-member-call $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-member-prvalue-arg.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-member-prvalue-arg.$arch"
        probe template-subst-member-prvalue-arg $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-member-defaulted.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-member-defaulted.$arch"
        probe template-subst-member-defaulted $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-braced-assign.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-braced-assign.$arch"
        probe template-subst-braced-assign $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-returned-prvalue.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-returned-prvalue.$arch"
        probe template-subst-returned-prvalue $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-member-typedef-cast.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-member-typedef-cast.$arch"
        probe template-subst-member-typedef-cast $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-erase-iterator.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-erase-iterator.$arch"
        probe template-subst-erase-iterator $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-erase-range.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-erase-range.$arch"
        probe template-subst-erase-range $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-deque-scalar-element.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-deque-scalar-element.$arch"
        probe template-subst-deque-scalar-element $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-deque-scalar-pop.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-deque-scalar-pop.$arch"
        probe template-subst-deque-scalar-pop $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-empty-comparator.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-empty-comparator.$arch"
        probe template-subst-empty-comparator $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-pair-member-copy.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-pair-member-copy.$arch"
        probe template-subst-pair-member-copy $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-function-assign.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-function-assign.$arch"
        probe template-subst-function-assign $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-duration-convert.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-duration-convert.$arch"
        probe template-subst-duration-convert $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-shared-count-new.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-shared-count-new.$arch"
        probe template-subst-shared-count-new $arch "-check=templates falling back=2 classes=0 functions=0 members=0 member-templates=1 sfinae-trials=1 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-make-shared-explicit.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-make-shared-explicit.$arch"
        probe template-subst-make-shared-explicit $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-make-shared-moved.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-make-shared-moved.$arch"
        probe template-subst-make-shared-moved $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-static-cast-fixed.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-static-cast-fixed.$arch"
        probe template-subst-static-cast-fixed $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-duration-cast-return.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-duration-cast-return.$arch"
        probe template-subst-duration-cast-return $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-member-result-compare.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-member-result-compare.$arch"
        probe template-subst-member-result-compare $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-push-back-unchosen-call.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-push-back-unchosen-call.$arch"
        probe template-subst-push-back-unchosen-call $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-returned-deduced-operator.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-returned-deduced-operator.$arch"
        probe template-subst-returned-deduced-operator $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-nested-pair-key.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-nested-pair-key.$arch"
        probe template-subst-nested-pair-key $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-placement-new-pack.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-placement-new-pack.$arch"
        probe template-subst-placement-new-pack $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-placement-new-at.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-placement-new-at.$arch"
        probe template-subst-placement-new-at $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-member-own-pack.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-member-own-pack.$arch"
        probe template-subst-member-own-pack $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-range-converted.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-range-converted.$arch"
        probe template-subst-range-converted $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-new-defaults-given.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-new-defaults-given.$arch"
        probe template-subst-new-defaults-given $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-new-converted-argument.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-new-converted-argument.$arch"
        probe template-subst-new-converted-argument $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-range-bound-member.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-range-bound-member.$arch"
        probe template-subst-range-bound-member $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-nondep-template-call.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-nondep-template-call.$arch"
        probe template-subst-nondep-template-call $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-nested-member-argument.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-nested-member-argument.$arch"
        probe template-subst-nested-member-argument $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-member-vector-element-member.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-member-vector-element-member.$arch"
        probe template-subst-member-vector-element-member $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-member-vector-element-assign.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-member-vector-element-assign.$arch"
        probe template-subst-member-vector-element-assign $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-assign-fixed-prvalue.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-assign-fixed-prvalue.$arch"
        probe template-subst-assign-fixed-prvalue $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-delete-fixed-class.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-delete-fixed-class.$arch"
        probe template-subst-delete-fixed-class $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-plain-class-constructor-template.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-plain-class-constructor-template.$arch"
        probe template-subst-plain-class-constructor-template $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-plain-member-own-pack.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-plain-member-own-pack.$arch"
        probe template-subst-plain-member-own-pack $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-sizeof-pack-length.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-sizeof-pack-length.$arch"
        probe template-subst-sizeof-pack-length $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-new-copied-cast.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-new-copied-cast.$arch"
        probe template-subst-new-copied-cast $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-emplace-constructor-template.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-emplace-constructor-template.$arch"
        probe template-subst-emplace-constructor-template $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-local-elided-call.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-local-elided-call.$arch"
        probe template-subst-local-elided-call $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-read-nested-frame.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-read-nested-frame.$arch"
        probe template-subst-read-nested-frame $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-local-bound-prvalue.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-local-bound-prvalue.$arch"
        probe template-subst-local-bound-prvalue $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-lambda-member.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-lambda-member.$arch"
        probe template-subst-lambda-member $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
        CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $arch -templates=subst -S tests/cases/template-subst-lambda-class-read-again.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/template-subst-lambda-class-read-again.$arch"
        probe template-subst-lambda-class-read-again $arch "-check=templates falling back=0 classes=0 functions=0 members=0 member-templates=0 sfinae-trials=0 constexpr-ahead=0 aliases=0 defaults=0"
    done
    # Each case in subst-made.list: the bodies its commit made from the read still made, at least as many on each ABI.
    rm -f "${OUT:?}"/*.made.*
    while read -r c a n w; do
        case "$c" in '#'*) continue ;; esac
        [ -f "$OUT/$c.made.$a" ] || CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $a $(sed 's/-templates=subst//' tests/cases/$c.flags 2>/dev/null) -templates=subst -S tests/cases/$c.cpp -o /dev/null 2>&1 | tr -d '\r' > "$OUT/$c.made.$a"
        got=$(sed -n "s/^-check=templates replay (\([0-9]*\)): $w\$/\1/p" "$OUT/$c.made.$a")
        [ "${got:-0}" -ge "$n" ] || { echo "FAIL $c ($a): ${got:-0} of $n made: $w"; bad=$((bad + 1)); }
    done < tests/subst-made.list
    ;;
bodies)
    ls tests/cases/*.cpp | grep -v '\.part\.cpp$' | while read src; do [ -f "${src%.cpp}.error" ] || echo "$src"; done |
        xargs -P "$JOBS" -n 1 sh -c '( ulimit -t 20; $CXX1 -nologo -check=templates -S "$0" -o /dev/null > "$OUT/$(basename "$0" .cpp).bodies" 2> /dev/null )'
    # Every unit reaches the count but one this host's target cannot compile (its .notarget names the target).
    case "$(uname -s)" in Linux) host=x86_64-linux ;; Darwin) host=arm64-darwin ;; *) host=x86_64-windows ;; esac
    ls tests/cases/*.cpp | grep -v '\.part\.cpp$' | while read src; do b=${src%.cpp}; [ -f "$b.error" ] && continue
        [ -f "$b.notarget" ] && grep -q "^$host\b" "$b.notarget" && continue; echo "$(basename "$b")"; done > "$OUT/units"
    for b in $(cat "$OUT/units"); do grep -qs '^-check=templates: bodies=' "$OUT/$b.bodies" || echo "    no count: $b"; done > "$OUT/uncounted"
    echo "subst.sh bodies: $(($(wc -l < "$OUT/units") - $(wc -l < "$OUT/uncounted"))) of $(wc -l < "$OUT/units" | tr -d ' ') cases this target compiles reached the count"
    [ -s "$OUT/uncounted" ] && { head -10 "$OUT/uncounted"; bad=$((bad + 1)); }
    cat "$OUT"/*.bodies | grep '^-check=templates: bodies=' | tr ' ' '\n' | grep = | tr '=' ' ' |
        awk -v units="$(cat "$OUT"/*.bodies | grep -c '^-check=templates: bodies=')" '{s[$1]+=$2} END {printf "subst.sh bodies: %d replayed over %d units: %d first reads, %d the same as the first, %d differ in text alone, %d differ in shape\n", s["bodies"], units, s["held"], s["same"], s["text"], s["shape"]}'
    echo "    $(cat "$OUT"/*.bodies | grep -c '^-check=templates shape: ') bodies whose replays differ in shape, in $(grep -l '^-check=templates shape: ' "$OUT"/*.bodies | wc -l | tr -d ' ') units"
    for rec in tests/cases/*.templates; do base=$(basename "$rec" .templates)
        # a Windows build writes its standard output with CRLF and a checkout may give the record CRLF: compare lines
        tr -d '\r' < "$OUT/$base.bodies" > "$OUT/$base.bodies.lf"; tr -d '\r' < "$rec" > "$OUT/$base.rec.lf"
        cmp -s "$OUT/$base.bodies.lf" "$OUT/$base.rec.lf" || { echo "FAIL $base: -check=templates is not the record"; diff "$OUT/$base.bodies.lf" "$OUT/$base.rec.lf" | head -10; bad=$((bad + 1)); }
    done
    ceiling cases bodies ;;
self)
    W=$(pwd); export W; rm -f "$OUT"/*.selfbodies
    srcs=$(ls src/*.cpp src/parser/*.cpp src/backend/*.cpp src/optimizer/*.cpp src/sema/*.cpp src/syntax/*.cpp src/ir/*.cpp src/ir/opt/*.cpp src/encoder/*.cpp)
    echo "$srcs" | xargs -P "$JOBS" -n 1 sh -c '$CXX1 -nologo -check=templates -S -I src -DCXX1_INCLUDE_DIR="\"$W/lib\"" -DCXX1_CXX_INCLUDE_DIR="\"$W/include\"" "$0" -o "$OUT/self.$$.s" > "$OUT/$(basename "$0" .cpp).selfbodies" 2> /dev/null; rm -f "$OUT/self.$$.s"'
    n=$(echo "$srcs" | wc -l | tr -d ' '); got=$(cat "$OUT"/*.selfbodies | grep -c '^-check=templates: bodies=')
    echo "subst.sh self: $got of $n sources reached the count"
    [ "$got" -eq "$n" ] || bad=$((bad + 1))
    ceiling self selfbodies ;;
same)
    # Every case and probe in the default mode and under the switch (tools/same-code): the same refusals and the same code up
    # to the order of functions, but for the names tests/subst-same.known records, each with its reason - exactly those.
    { ls tests/cases/*.cpp | grep -v '\.part\.cpp$'; ls tests/probes/*.cpp; } > "$OUT/same.list"
    xargs -P "$JOBS" -n 1 sh -c 'python3 tools/same-code "$CXX1" "$0" $(cat "${0%.cpp}.flags" 2>/dev/null)' < "$OUT/same.list" > "$OUT/same.lines" 2>&1
    cut -d' ' -f1 "$OUT/same.lines" | LC_ALL=C sort -u > "$OUT/same.now"
    sed -n 's/^\([^# |][^ |]*\) |.*/\1/p' tests/subst-same.known | LC_ALL=C sort -u > "$OUT/same.rec"
    for n in $(LC_ALL=C comm -23 "$OUT/same.now" "$OUT/same.rec"); do
        echo "FAIL same: $(grep -m1 "^$n " "$OUT/same.lines"), not recorded"; bad=$((bad + 1)); done
    for n in $(LC_ALL=C comm -13 "$OUT/same.now" "$OUT/same.rec"); do
        echo "FAIL same: $n is recorded and differs no longer: its line leaves tests/subst-same.known"; bad=$((bad + 1)); done
    echo "subst.sh same: $(wc -l < "$OUT/same.list" | tr -d ' ') sources, $(wc -l < "$OUT/same.now" | tr -d ' ') differ of $(wc -l < "$OUT/same.rec" | tr -d ' ') recorded" ;;
fallbacks)
    # The bodies the compiler's own sources make by replay (tools/census back=), for each ABI the ceiling file names, each
    # held under its own ceiling, which only goes down.
    rec=tests/subst-fallbacks.ceiling
    for arch in $(awk '{print $1}' "$rec"); do
        got=$(JOBS=$JOBS tools/census "$CXX1" "$OUT/census-$arch" "$arch" | tr -d '\r')
        echo "subst.sh fallbacks $arch: $got"
        now=$(echo "$got" | sed -n 's/.* back=\([0-9]*\).*/\1/p')
        [ -z "$SUBST_RECORD" ] || { awk -v a="$arch" -v n="$now" '$1 == a {$2 = n} {print}' "$rec" > "$rec.new" && mv "$rec.new" "$rec"; }
        held=$(awk -v a="$arch" '$1 == a {print $2}' "$rec")
        case "$got" in *" failed=0") ;; *) echo "FAIL fallbacks $arch: a source did not compile"; bad=$((bad + 1)) ;; esac
        ! grep -q '^-check=templates unit: replayed whole' "$OUT/census-$arch"/*.log || { echo "FAIL fallbacks $arch: a source compiled whole in the default mode, its trial failed"; bad=$((bad + 1)); }
        if [ "${now:-999999}" -gt "$held" ]; then echo "FAIL fallbacks $arch: $now above the ceiling of $held"; bad=$((bad + 1))
        elif [ "$now" -lt "$held" ]; then echo "    below the ceiling of $held: record again (SUBST_RECORD=1 sh tests/subst.sh fallbacks)"; fi
    done ;;
check)
    # -check=templates under the switch over every case, for both ABIs: the lines that say a frame, a shell or a body was made
    # apart from its replay, or that the check failed, counted a case and a target. tests/subst-check.known holds each count
    # exactly: one not recorded or above its record fails, and so does one below it, whose record then goes down.
    rec=tests/subst-check.known
    for arch in x86_64-linux x86_64-windows; do
        ls tests/cases/*.cpp | grep -v '\.part\.cpp$' | while read src; do [ -f "${src%.cpp}.error" ] || echo "$src"; done |
            ARCH=$arch xargs -P "$JOBS" -n 1 sh -c '( ulimit -t 60
                n=$($CXX1 -nologo -arch $ARCH -check=templates -templates=subst -S "$0" $(cat "${0%.cpp}.flags" 2>/dev/null) -o /dev/null 2>&1 | tr -d "\r" |
                    grep -cE "^-check=templates ((frame|shell|made) \(.*differ|failed: )")
                [ "$n" = 0 ] || echo "$(basename "$0" .cpp) $ARCH $n" )'
    done | LC_ALL=C sort > "$OUT/check.now"
    [ -z "$SUBST_RECORD" ] || { { grep '^#' "$rec"; cat "$OUT/check.now"; } > "$rec.new" && mv "$rec.new" "$rec"; }
    grep -v '^#' "$rec" | LC_ALL=C sort > "$OUT/check.rec"
    LC_ALL=C comm -23 "$OUT/check.now" "$OUT/check.rec" > "$OUT/check.new"
    LC_ALL=C comm -13 "$OUT/check.now" "$OUT/check.rec" > "$OUT/check.gone"
    while read -r c arch n; do echo "FAIL check: $c ($arch): $n lines made apart from the replay, not as recorded"; bad=$((bad + 1)); done < "$OUT/check.new"
    while read -r c arch n; do grep -q "^$c $arch " "$OUT/check.new" && continue
        echo "FAIL check: $c ($arch) is recorded with $n lines and has none now: its line leaves $rec"; bad=$((bad + 1)); done < "$OUT/check.gone"
    echo "subst.sh check: $(awk '{s += $3} END {print s + 0}' "$OUT/check.now") lines apart in $(cut -d' ' -f1 "$OUT/check.now" | sort -u | wc -l | tr -d ' ') cases, $(wc -l < "$OUT/check.rec" | tr -d ' ') records" ;;
suite)
    # The suite's bodies made by replay under the switch, for each target tests/subst-suite.ceiling names: falling back=
    # summed over every case, and the distinct reasons given for them. Each is held under its record, which only goes down.
    rec=tests/subst-suite.ceiling
    for arch in $(awk '!/^#/ {print $1}' "$rec"); do
        mkdir -p "$OUT/suite-$arch"; find "$OUT/suite-$arch" -name '*.census' -delete
        ls tests/cases/*.cpp | grep -v '\.part\.cpp$' | while read src; do [ -f "${src%.cpp}.error" ] || echo "$src"; done |
            ARCH=$arch xargs -P "$JOBS" -n 1 sh -c '( ulimit -t 60
                CXX1_TEMPLATE_CENSUS=1 $CXX1 -nologo -arch $ARCH -templates=subst -S "$0" $(cat "${0%.cpp}.flags" 2>/dev/null) -o /dev/null > "$OUT/suite-$ARCH/$(basename "$0" .cpp).census" 2>&1 )'
        back=$(cat "$OUT/suite-$arch"/*.census | tr -d '\r' | sed -n 's/^-check=templates falling back=\([0-9]*\) .*/\1/p' | awk '{s += $1} END {print s + 0}')
        reasons=$(cat "$OUT/suite-$arch"/*.census | tr -d '\r' |
                  sed -n 's/^-check=templates falling back ([0-9]*): //p; s/^-check=templates replay ([0-9]*): \(.*replayed: .*\)$/\1/p' | LC_ALL=C sort -u | wc -l | tr -d ' ')
        echo "subst.sh suite $arch: $back bodies made by replay, under $reasons reasons"
        [ -z "$SUBST_RECORD" ] || { awk -v a="$arch" -v n="$back" -v r="$reasons" '$1 == a {$2 = n; $3 = r} {print}' "$rec" > "$rec.new" && mv "$rec.new" "$rec"; }
        heldBack=$(awk -v a="$arch" '$1 == a {print $2}' "$rec"); heldReasons=$(awk -v a="$arch" '$1 == a {print $3}' "$rec")
        if [ "$back" -gt "$heldBack" ]; then echo "FAIL suite $arch: $back bodies above the ceiling of $heldBack"; bad=$((bad + 1)); fi
        if [ "$reasons" -gt "$heldReasons" ]; then echo "FAIL suite $arch: $reasons reasons above the ceiling of $heldReasons"; bad=$((bad + 1)); fi
        if [ "$back" -lt "$heldBack" ] || [ "$reasons" -lt "$heldReasons" ]; then echo "    below the ceiling of $heldBack and $heldReasons: record again (SUBST_RECORD=1 sh tests/subst.sh suite)"; fi
    done ;;
*) echo "subst.sh: no step '$step' (run, typed, census, bodies, self, fallbacks, same, check, suite)"; exit 2 ;;
esac; done
echo "subst.sh: $bad failed"
[ "$bad" -eq 0 ]
