#!/bin/sh
# release-check-linux.sh - release-check.cmd's work on the Linux box's CCS 5.5 and 7.4, over the same files in the same
# directory: TI's assembler (8.2.2) and dis6x to out/<name>.<level>.{ti,asm6x}.dis, each -O2 ASM6x object linked by
# 7.4.4 and run by sim-run.sh to out/<name>.{result,stdout}. release-check-box.py calls it and judges both boxes' alike.
# MAXRUNS at once (JOBS, 2), never above 3; every job capped. A crash is written as crashed=<signal>, and not run again.
set -u
W=$(cd "$(dirname "$0")" && pwd); cd "$W" || exit 2
export CCS55="${CCS55:-$HOME/ti/ccs5.5/ccsv5}" CCS74="${CCS74:-$HOME/ti/ccs7.4/ccsv7}"
CGT74=${CGT74:-$CCS74/tools/compiler/ti-cgt-c6000_8.2.2}; CG55=$CCS55/tools/compiler/c6000_7.4.4
LIB=${C6747_EHLIB:-$HOME/c6747-lib}
case ${1:-} in
:enc) b=${2%.s}       # one .s: TI's object and ours, both through dis6x
    timeout 60 "$CGT74/bin/cl6x" -mv6740 --abi=eabi --no_compress -c "$2" --output_file="out/$b.ti.obj" > "out/$b.ti.log" 2>&1
    if [ -f "out/$b.ti.obj" ]; then timeout 60 "$CGT74/bin/dis6x" "out/$b.ti.obj" > "out/$b.ti.dis" 2>&1
    else { echo "TI-ASM-FAILED $b"; cat "out/$b.ti.log"; } > "out/$b.ti.dis"; fi
    if [ -f "$b.asm6x.obj" ]; then timeout 60 "$CGT74/bin/dis6x" "$b.asm6x.obj" > "out/$b.asm6x.dis" 2>&1
    else echo "NO-ASM6X-OBJ $b" > "out/$b.asm6x.dis"; fi
    exit 0 ;;
:run) n=${2%.O2.asm6x.obj}     # one -O2 object: the link, then the simulator
    timeout "${LINKCAP:-120}" "$CG55/bin/cl6x" -mv6740 --abi=eabi "$2" -z --heap_size=0x800 --stack_size=0x4000 -i"$LIB" \
        --rom_model "$W/C6747.cmd" -lrts6740_elf_eh.lib -m "$n.map" -o "$n.out" > "$n.link.log" 2>&1 && [ -f "$n.out" ] ||
        { echo "BOX $n link=FAILED" > "out/$n.result"; cat "$n.link.log"; exit 0; }
    r=$(sh "$W/sim-run.sh" "$n.out" "out/$n.stdout" "${RUNCAP:-180}")
    case $r in RESULT*) ;; *) echo "release-check-linux: $n: $r";; esac
    echo "BOX $n ${r#* }" > "out/$n.result"; exit 0 ;;
esac
for f in "$CGT74/bin/cl6x" "$CGT74/bin/dis6x" "$CG55/bin/cl6x" "$LIB/rts6740_elf_eh.lib"; do
    [ -f "$f" ] || { echo "RC-ERROR no $f"; exit 2; }; done
M=${MAXRUNS:-${JOBS:-2}}; [ "$M" -le 3 ] || M=3
rm -rf out; mkdir out
ls | grep '\.s$' | xargs -P "$M" -n 1 sh "$W/release-check-linux.sh" :enc
ls | grep '\.O2\.asm6x\.obj$' | xargs -P "$M" -n 1 sh "$W/release-check-linux.sh" :run
echo done > out/release-check.done
