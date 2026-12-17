#!/bin/sh
# **The VM reference test** (M8.7): every runnable host case of tests/cases run by `cxx3 -run` at -O0, its stdout
# against the .expected and its exit status against the host-built program's (tests/out-run/<case>, where run.sh left
# one). A case the VM cannot run is counted by the reason it names ("not run: ..."), never as an answer.
# THE MEASURE: cases equal under -run / runnable host cases.
cd "$(dirname "$0")/.."
CXX1="${CXX1:-./cxx3.exe}"
OUT=tests/out-vm
case "$(uname -s)-$(uname -m)" in
    Darwin-arm64) HOST=arm64-darwin ;;
    MINGW*|MSYS*|CYGWIN*) HOST=x86_64-windows ;;
    *) HOST=x86_64-linux ;;
esac

one() {
  base=$1; src=tests/cases/$base.cpp
  case "$base" in *.part) return ;; esac
  [ -f "tests/cases/$base.error" ] && return
  [ -f "tests/cases/$base.expected" ] || return
  if [ -f "tests/cases/$base.notarget" ] && grep -q "^$HOST\b" "tests/cases/$base.notarget"; then return; fi
  # A second unit, <case>.part.cpp, is linked into the image as run.sh links it into the program (open question 2).
  part=""; [ -f "tests/cases/$base.part.cpp" ] && part="tests/cases/$base.part.cpp"
  flags=""; [ -f "tests/cases/$base.flags" ] && flags=$(cat "tests/cases/$base.flags")
  # The program's stderr joins its stdout, as run.sh reads a program; the compiler's own lines are taken out.
  ( ulimit -t 20 2>/dev/null; $CXX1 -nologo $flags -O0 -run "$src" $part > "$OUT/$base.all" 2>&1 < /dev/null )
  st=$?
  # grep would end an unfinished last line: the program's bytes are kept as they are where the compiler said nothing.
  if grep -a -q -- "^$CXX1: " "$OUT/$base.all"; then grep -a -v -- "^$CXX1: " "$OUT/$base.all" > "$OUT/$base.out"; else cp "$OUT/$base.all" "$OUT/$base.out"; fi
  if grep -a -q -- '-run: not run: ' "$OUT/$base.all"; then
    echo "refused $(grep -a -- '-run: not run: ' "$OUT/$base.all" | head -1 | sed 's/.*-run: not run: //')" > "$OUT/$base.verdict"
    return
  fi
  if grep -a -q -- '-run: trapped: ' "$OUT/$base.all"; then
    echo "differ trapped: $(grep -a -- '-run: trapped: ' "$OUT/$base.all" | head -1 | sed 's/.*-run: trapped: //')" > "$OUT/$base.verdict"; return
  fi
  [ $st = 125 ] && { echo "nocompile" > "$OUT/$base.verdict"; return; }
  tr -d '\r' < "tests/cases/$base.expected" > "$OUT/$base.want"
  # Windows' text-mode stdout writes CRLF, as the host-built program's does; the .expected is read without its CRs.
  if [ "$HOST" = x86_64-windows ]; then tr -d '\r' < "$OUT/$base.out" > "$OUT/$base.lf" && mv "$OUT/$base.lf" "$OUT/$base.out"; fi
  if ! diff -q "$OUT/$base.want" "$OUT/$base.out" > /dev/null; then echo "differ stdout" > "$OUT/$base.verdict"; return; fi
  if [ -x "tests/out-run/$base" ]; then
    { "tests/out-run/$base" > /dev/null 2>&1 < /dev/null; } 2>/dev/null; nst=$?
    [ "$nst" != "$st" ] && { echo "differ status $st, the host program's $nst" > "$OUT/$base.verdict"; return; }
  fi
  echo equal > "$OUT/$base.verdict"
}

if [ "${1:-}" = --one ]; then one "$2"; exit 0; fi
rm -rf "$OUT"; mkdir -p "$OUT"
JOBS=${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)}
for s in tests/cases/*.cpp; do basename "$s" .cpp; done | xargs -P "$JOBS" -n 1 sh "$0" --one
runnable=0; equal=0
for v in "$OUT"/*.verdict; do
  [ -f "$v" ] || continue
  runnable=$((runnable + 1))
  b=$(basename "$v" .verdict)
  case "$(cat "$v")" in
    equal) equal=$((equal + 1)) ;;
    differ*|nocompile) echo "  $b: $(cat "$v")" ;;
  esac
done
echo "refusals by reason:"
cat "$OUT"/*.verdict 2>/dev/null | grep '^refused' | sed 's/^refused //' | sort | uniq -c | sort -rn | sed 's/^/  /'
differ=$(cat "$OUT"/*.verdict 2>/dev/null | grep -c '^differ'); nocomp=$(cat "$OUT"/*.verdict 2>/dev/null | grep -c '^nocompile')
echo "differ: $differ, did not compile: $nocomp"
echo "vm: $equal equal under -run / $runnable runnable host cases"
# tests/vm.ceiling: the equal count per host, which may only rise (VM_RECORD=1 writes it); a differ fails at once.
CEIL=tests/vm.ceiling
if [ "${VM_RECORD:-}" = 1 ]; then
  { grep -v "^$HOST " "$CEIL" 2>/dev/null; echo "$HOST $equal"; } | sort > "$CEIL.new" && mv "$CEIL.new" "$CEIL"
  echo "vm: recorded $HOST $equal in $CEIL"
fi
[ "$differ" = 0 ] && [ "$nocomp" = 0 ] || { echo "vm: FAILED - a case differs or did not compile"; exit 1; }
want=$(grep "^$HOST " "$CEIL" 2>/dev/null | cut -d' ' -f2)
if [ -n "$want" ] && [ "$equal" -lt "$want" ]; then echo "vm: FAILED - $equal equal is below the ceiling $want"; exit 1; fi
exit 0
