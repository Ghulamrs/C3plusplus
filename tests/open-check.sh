#!/bin/sh
# tests/open.sh tells a refusal from a failed link: held here with no compiler - a stand-in that refuses one
# program and compiles another whose link then fails, each beside a REFUSE and an ACCEPT answer.
# And a program wrong in one mode alone: the stand-in refuses `moded-*` under -templates=subst only, which a `.flags` says.
cd "$(dirname "$0")/.."
T=tests/out-open-check
rm -rf "$T"; mkdir -p "$T/reg"
cat > "$T/cxx" <<'EOF'
#!/bin/sh
# refuses a source named refused-*; compiles the rest under -S, and fails their link
asm=0; src=; subst=0
for a in "$@"; do case "$a" in -S) asm=1 ;; -templates=subst) subst=1 ;; *.cpp) src=$a ;; esac; done
case "$src" in */refused-*) echo "error: refused" >&2; exit 1 ;; esac
case "$src$subst" in */moded-*1) echo "error: refused under the switch" >&2; exit 1 ;; esac
[ "$asm" = 1 ] && exit 0
echo "undefined reference" >&2; exit 1
EOF
chmod +x "$T/cxx"
for n in refused-clang-refuses refused-clang-accepts nolink-clang-refuses nolink-clang-accepts \
         moded-flags-clang-accepts moded-flags-clang-refuses moded-plain-clang-refuses; do
    echo "int main() { return 0; }" > "$T/reg/$n.cpp"
    case "$n" in *-refuses) echo REFUSE ;; *) echo ACCEPT ;; esac > "$T/reg/$n.clang"
    case "$n" in moded-flags-*) echo "-templates=subst" > "$T/reg/$n.flags" ;; esac
done
CXX1="$T/cxx" OPEN_DIR="$T/reg" sh tests/open.sh > "$T/out" 2>&1
bad=0
want() { grep -q -e "$1" "$T/out" || { echo "FAIL open-check: no line '$1'"; bad=1; }; }
want "closed refused-clang-refuses .*from here$"
want "refused-clang-accepts  *OPEN   refuses what clang compiles$"
want "nolink-clang-refuses  *OPEN   over-accepts what clang refuses, and its link fails"
want "nolink-clang-accepts  *OPEN   compiles, and its link fails"
want "moded-flags-clang-accepts  *OPEN   refuses what clang compiles   (under -templates=subst)$"
want "closed moded-flags-clang-refuses .*(under -templates=subst)$"
want "moded-plain-clang-refuses  *OPEN   over-accepts what clang refuses, and its link fails$"
want "open.sh: 5 still differ from clang, 2 now agree"
[ "$bad" = 0 ] && echo "open-check: 8 of 8 lines as expected" || sed 's/^/    /' "$T/out"
exit $bad
