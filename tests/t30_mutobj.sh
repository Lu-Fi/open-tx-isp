#!/bin/sh
# t30_mutobj.sh MUTANT.c OUT.o   (openimp #2050 ff.) compile a mutated copy of driver/t30/tx_isp_t30_recovered.c into
# OUT.o with the Kbuild command of the tree's own build (driver/t30/.tx_isp_t30_recovered.o.cmd, made by build_local.sh /
# tools/oracle_env.sh), so a binary oracle can run the mutant.  rc 0 = built, 2 = no command file / compiler, 3 = build error.
H=$(cd "$(dirname "$0")" && pwd)
D30=$(cd "$H/../driver/t30" && pwd)
CMDF=$D30/.tx_isp_t30_recovered.o.cmd
[ $# = 2 ] || { echo "usage: $0 MUTANT.c OUT.o" >&2; exit 2; }
[ -r "$CMDF" ] || { echo "t30_mutobj: no Kbuild command file $CMDF (build the tree first)"; exit 2; }
# the command file may come from another host (p52_exec syncs build outputs): tree root and compiler include dir are
# taken from here, the kernel tree from the command (it must exist here)
R0=$(head -1 "$CMDF" | sed 's/^cmd_\(.*\)\/driver\/t30\/tx_isp_t30_recovered\.o := .*/\1/')
R1=$(cd "$H/.." && pwd)
cmd=$(head -1 "$CMDF" | sed 's/^cmd_[^ ]* := //')
KDIR=$(echo "$cmd" | grep -o -- '-I[^ ]*/build/linux-[^ /]*/arch/mips/include ' | head -1 | sed 's/^-I//; s#/arch/mips/include $##')
ROOT=${KDIR%/build/*}
if [ -x "$ROOT/host/bin/mipsel-linux-gcc" ]; then XP=$ROOT/host/bin; else XP=$(dirname "$(command -v mipsel-linux-gcc 2>/dev/null || echo /nonexistent/x)"); fi
[ -d "$KDIR/include/generated" ] && [ -x "$XP/mipsel-linux-gcc" ] || { echo "t30_mutobj: kernel dir / compiler not found ($KDIR, $XP)"; exit 2; }
ISYS=$("$XP/mipsel-linux-gcc" -print-file-name=include)
m=$(cd "$(dirname "$1")" && pwd)/$(basename "$1"); o=$(cd "$(dirname "$2")" && pwd)/$(basename "$2")
c=$(echo "$cmd" | sed "s#-isystem [^ ]*#-isystem $ISYS#; s#$R0/driver/t30/\.tx_isp_t30_recovered\.o\.d#$o.d#g; s#$R0/driver/t30/tx_isp_t30_recovered\.o#$o#g;
	s#$R0/driver/t30/tx_isp_t30_recovered\.c#$m#g; s#$R0/#$R1/#g")
rm -f "$o"
(cd "$KDIR" && PATH=$XP:$PATH eval "$c -iquote $D30") > "$o.log" 2>&1 && [ -s "$o" ] ||
	{ echo "t30_mutobj: build error: $(tail -2 "$o.log" | tr '\n' ' ')"; exit 3; }
exit 0
