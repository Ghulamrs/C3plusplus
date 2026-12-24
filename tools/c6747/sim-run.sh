#!/bin/sh
# sim-run.sh <prog.out> <stdout file> [cap seconds, 180] [runca.js's arguments from the 6th on] - one program on CCS
# 5.5's C6747 cycle-accurate simulator, on Linux. One line, and its status:
#   RESULT event=... count=... (0) | CAPPED capped=<n>s (124) | CRASHED crashed=SIGSEGV log=... (3) | NO-RESULT log=... (1)
# **Each run has a /tmp and a ~/.TI of its own**: the simulator writes /tmp/tisim_c6747_ca_<n>_temp.cfg and ~/.TI, and
# of two that start together one removes them under the other, which crashes. A crash is said, never run again here.
# Java is called as dss.sh calls it, without its five seconds of setup. The whole output stays in <stdout file>.simlog.
set -u
W=$(cd "$(dirname "$0")" && pwd)
CCS=${CCS55:-$HOME/ti/ccs5.5/ccsv5}; J=$CCS/eclipse/jre/bin/java
[ $# -ge 2 ] && [ -f "$1" ] && [ -x "$J" ] || { echo "NO-RESULT log=none (usage, no program ${1:-}, or no CCS 5.5 at $CCS)"; exit 1; }
prog=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); out=$(cd "$(dirname "$2")" && pwd)/$(basename "$2"); cap=${3:-180}
shift 2; [ $# -gt 0 ] && shift
case "$W $prog $out" in /tmp/*|*" /tmp/"*) echo "NO-RESULT log=none (a path in /tmp, which the run's own /tmp hides)"; exit 1;; esac
D=$CCS/ccs_base/DebugServer/packages/ti/dss/java
export CLASSPATH="$CCS/ccs_base/dvt/scripting/dvt_scripting.jar:$D/dss.jar:$D/js.jar"
p=$(mktemp -d "$out.XXXXXX") || exit 1
trap 'rm -rf "$p"' EXIT; trap 'exit 143' TERM INT HUP
mkdir -p "$p/tmp" "$p/ti" "$HOME/.TI"; rm -f "$out" "$out.simlog"
sed "s|/home/ec2-user/ti/ccsv5/|$CCS/|" "$W/c6747ca-linux.ccxml" > "$p/box.ccxml"     # the GEL file's place in this CCS
ms=$(( (cap > 60 ? cap - 30 : cap) * 1000 )); t0=$(date +%s)
timeout -k 5 "$cap" unshare -rm sh -c 'p=$1; shift; mount --bind "$p/ti" "$HOME/.TI" && mount --bind "$p/tmp" /tmp && cd "$p" && exec "$@"' \
    sim-run "$p" "$J" org.mozilla.javascript.tools.shell.Main "$W/runca.js" "$p/box.ccxml" "$prog" "$out" 0 $ms "$@" \
    > "$out.simlog" 2>&1 < /dev/null
rc=$?
if [ $rc -eq 124 ] || { [ $rc -eq 137 ] && [ $(( $(date +%s) - t0 )) -ge "$cap" ]; }; then echo "CAPPED capped=${cap}s log=$out.simlog"; exit 124; fi
if [ $rc -ge 128 ] || grep -a -q 'A fatal error has been detected by the Java' "$out.simlog"; then
    sig=$(grep -a -o 'SIG[A-Z][A-Z]*' "$out.simlog" | head -1); echo "CRASHED crashed=${sig:-status-$rc} log=$out.simlog"; exit 3; fi
grep -a '^RESULT' "$out.simlog" || { echo "NO-RESULT log=$out.simlog"; exit 1; }
