#!/bin/sh
# check_t23_deep_oracle_1491.sh [--mutate]   (Lu-Fi/openimp #1491 T23 deep-oracle harness)
# tools/ko_emu/oracle_t23_adr_deep.py compared 0 states on next (every state in a not-compared domain), so it passed
# with "0 mismatches" and proved nothing.  This check runs tiziano_defog_algorithm (stock tx-isp-t23.ko vs this tree's
# object, the real per-frame caller of tisp_defog_soft_process) and needs MIN_COMPARED compared states and 0 mismatches.
# Source guard: the flag-domain CTRL word, the redraw mix, the kmem_cache_alloc HLE and the MIN_COMPARED exit stay.
# Needs T23_OEM_KO + T23_CORE_O (or T23_KBUILD_CMD to build it) and python3 unicorn + pyelftools, else SKIP.
# --mutate: harness pieces reverted must fail the source guard; without the kmem_cache_alloc HLE the run must be blind.
cd "$(dirname "$0")" || exit 2
O=../tools/ko_emu/oracle_t23_adr_deep.py
mut=0; [ "$1" = "--mutate" ] && mut=1
src() {
	python3 - "$1" <<'EOF'
import sys
s = open(sys.argv[1]).read(); bad = 0
for k, m in (('("bss", 0x13e90, 2)', "adr_wdr_en drawn as a 0/1 flag"),
             ('REDRAW = [int(x) for x in str(a.redraw or REDRAWDEF.get(a.func, "2,64")).split(",")]', "per-state redraw list, default mix 2,64"),
             ('e.hle["kmem_cache_alloc"]', "kmem_cache_alloc HLE (stock defog scratch)"),
             ('"tiziano_defog_algorithm": ([]', "FUNCS entry for the defog caller"),
             ('MIN_COMPARED', "MIN_COMPARED blind-harness exit")):
    if k not in s: print("FAIL: %s missing" % m); bad = 1
sys.exit(bad)
EOF
}
src $O || exit 1
if [ $mut = 1 ]; then
	t=$(mktemp --suffix=.py ../tools/ko_emu/.m1491.XXXXXX); n=0
	for s in 's/("bss", 0x13e90, 2)/("bss", 0x13e90)/' 's/REDRAWDEF.get(a.func, "2,64")/REDRAWDEF.get(a.func, "2")/' \
		's/e.hle\["kmem_cache_alloc"\]/e.hle["kmem_cache_alloc_x"]/' 's/MIN_COMPARED/MIN_CMP_X/g'; do
		n=$((n + 1)); sed "$s" $O > $t
		cmp -s $O $t && { echo "mutant $n did not apply"; rm -f $t; exit 1; }
		src $t > /dev/null && { echo "mutant $n survived: $s"; rm -f $t; exit 1; }
	done
	echo "source mutants: $n/$n killed"
fi
. ./oracle_local_defaults.sh
python3 -c "import unicorn, elftools" 2>/dev/null || { echo "check_t23_deep_oracle_1491: SKIP (python3 unicorn/pyelftools)"; [ $mut = 1 ] && rm -f $t; exit 0; }
[ -r "${T23_OEM_KO:-}" ] || { echo "check_t23_deep_oracle_1491: SKIP (T23_OEM_KO)"; [ $mut = 1 ] && rm -f $t; exit 0; }
d=$(mktemp -d "${TMPDIR:-/tmp}/t23d.XXXXXX")
CO=${T23_CORE_O:-}
if [ -z "$CO" ]; then
	[ -r "${T23_KBUILD_CMD:-}" ] || { echo "check_t23_deep_oracle_1491: SKIP (T23_CORE_O / T23_KBUILD_CMD)"; rmdir $d; [ $mut = 1 ] && rm -f $t; exit 0; }
	sh ./t23_core_o.sh $d/core.o || { rm -rf $d; [ $mut = 1 ] && rm -f $t; exit 1; }; CO=$d/core.o
fi
rc=0
MIN_COMPARED=4 python3 $O "$T23_OEM_KO" "$CO" tiziano_defog_algorithm --n 8 --show 2 > $d/run.log 2>&1 || rc=1
tail -1 $d/run.log | cut -c1-200
if [ $mut = 1 ] && [ $rc = 0 ]; then
	sed 's/e.hle\["kmem_cache_alloc"\]/e.hle["kmem_cache_alloc_x"]/' $O > $t
	MIN_COMPARED=4 python3 $t "$T23_OEM_KO" "$CO" tiziano_defog_algorithm --n 8 --show 0 > $d/mut.log 2>&1 && { echo "run mutant (no kmem_cache_alloc HLE) survived"; rc=1; }
	[ $rc = 0 ] && echo "run mutant: killed ($(tail -1 $d/mut.log | cut -c1-80))"
fi
[ $mut = 1 ] && rm -f $t
rm -rf $d
[ $rc = 0 ] && echo "check_t23_deep_oracle_1491: ok"
exit $rc
