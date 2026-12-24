#!/bin/bash
# ho1224_kobj.sh SOC UNIT OUT.o [TREE] [extra cflags...]   (Lu-Fi/openimp#1820)
# Build driver/SOC/UNIT.c of TREE (default: this tree; a mutant copy holds driver/ only) with the kernel compile recipe
# of the binary oracles: HO_KCC, else <SOC>_KCC, else SOC.cc next to T31_KCC (tools/oracle_env.sh exports T31_KCC; the
# recipe file defines KDIR, HOSTBIN and CC with @WT@ / @BASE@, as tests/t31_awb_fpga_oracle.sh uses it).
# rc 2 = no recipe (the caller reports the missing input), rc 1 = compile error (log in OUT.o.log).
soc=${1:?soc}; unit=${2:?unit}; out=${3:?OUT.o}; shift 3
here=$(cd "$(dirname "$0")" && pwd); tree=${1:-$here/..}; [ $# -gt 0 ] && shift
v=$(echo "$soc" | tr a-z A-Z)_KCC; kcc=${HO_KCC:-${!v:-}}
[ -n "$kcc" ] || { [ -n "${T31_KCC:-}" ] && kcc=$(dirname "$T31_KCC")/$soc.cc; }
[ -r "$kcc" ] || { echo "ho1224_kobj: no compile recipe for $soc (HO_KCC / ${v} / T31_KCC)" >&2; exit 2; }
. "$kcc"
tree=$(cd "$tree" && pwd); cc=${CC//@WT@/$tree}; cc=${cc//@BASE@/$unit}
case "$out" in /*) ;; *) out=$(pwd)/$out ;; esac
( cd "$KDIR" && PATH=$HOSTBIN:$PATH eval "$cc $* -w -c -o '$out' '$tree/driver/$soc/$unit.c'" ) > "$out.log" 2>&1 || exit 1
