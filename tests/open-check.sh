#!/bin/sh
# tests/open.sh tells a refusal from a failed link: held here with no compiler - a stand-in that refuses one
# program and compiles another whose link then fails, each beside a REFUSE and an ACCEPT answer.
cd "$(dirname "$0")/.."
T=tests/out-open-check
rm -rf "$T"; mkdir -p "$T/reg"
cat > "$T/cxx" <<'EOF'
#!/bin/sh
# refuses a source named refused-*; compiles the rest under -S, and fails their link
asm=0; src=
for a in "$@"; do case "$a" in -S) asm=1 ;; *.cpp) src=$a ;; esac; done
case "$src" in */refused-*) echo "error: refused" >&2; exit 1 ;; esac
[ "$asm" = 1 ] && exit 0
echo "undefined reference" >&2; exit 1
EOF
chmod +x "$T/cxx"
for n in refused-clang-refuses refused-clang-accepts nolink-clang-refuses nolink-clang-accepts; do
    echo "int main() { return 0; }" > "$T/reg/$n.cpp"
    case "$n" in *-refuses) echo REFUSE ;; *) echo ACCEPT ;; esac > "$T/reg/$n.clang"
done
CXX1="$T/cxx" OPEN_DIR="$T/reg" sh tests/open.sh > "$T/out" 2>&1
bad=0
want() { grep -q "$1" "$T/out" || { echo "FAIL open-check: no line '$1'"; bad=1; }; }
want "closed refused-clang-refuses "
want "refused-clang-accepts  *OPEN   refuses what clang compiles"
want "nolink-clang-refuses  *OPEN   over-accepts what clang refuses, and its link fails"
want "nolink-clang-accepts  *OPEN   compiles, and its link fails"
want "open.sh: 3 still differ from clang, 1 now agree"
[ "$bad" = 0 ] && echo "open-check: 5 of 5 lines as expected" || sed 's/^/    /' "$T/out"
exit $bad
