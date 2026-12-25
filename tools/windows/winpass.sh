#!/bin/sh
# winpass.sh <tree> <name> <flags>: a whole Windows pass - every case at <flags> in both spellings - as wincases.sh's
# jobs, WINPARTS (default 4) a spelling, built first by winbuild.sh unless NOBUILD=1. The gate of record: at 3628bd4a,
# -O2 and -O0 printed "winout: 775 same, 0 differ" and "winout\masm: 774 same, 0 differ".
# WINSPELL=masm (or gnu) makes and judges one spelling alone, the other judged under Wine on the Linux box.
T=$1; N=$2; F=$3; S=$(cd "$(dirname "$0")" && pwd); P=${WINPARTS:-4}; export WINPARTS=$P
[ -n "${NOBUILD:-}" ] || sh "$S/winbuild.sh" "$T" "$N" || exit 1
for SP in ${WINSPELL:-gnu masm}; do H=1; while [ $H -le $P ]; do echo "== [$F] $SP $H $(date +%H:%M)"; sh "$S/wincases.sh" "$N" "$F" $SP $H; H=$((H + 1)); done; done
echo "== [$F] done $(date +%H:%M)"
