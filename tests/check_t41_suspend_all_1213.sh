#!/bin/sh
# check_t41_suspend_all_1213.sh [--mutate] [driver/t41]   (Lu-Fi/openimp#1213, T41 part)
# tisp_suspend_all must store its register save list in reg_list (vendor tx-isp-t41.ko 0x1f618
# `sw v0,5552(s5)` = .bss reg_list), not at address 28 + 5552 (the lift kept the loop counter as base:
# `sw v0,5580(zero)`), allocate (size + 123) * 8 bytes once, read each register at the address it stores,
# and return the callback sum.
# 1. source guard on driver/t41/tx_isp_t41_recovered.c (--mutate: a reverted store must fail);
# 2. binary oracle vs the vendor module when T41_OEM_KO and the built tx_isp_t41_recovered.o exist
#    (tests/t41/oracle_specs_1213/tisp_suspend_all.spec, unicorn), else SKIP.
mut=0
[ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
check() {
	body=$(awk '/^int64_t tisp_suspend_all\(uint32_t channel\)$/{p=1} p{print} p&&/^}/{exit}' "$1")
	[ -n "$body" ] || { echo "check_t41_suspend_all_1213: function not found"; return 1; }
	echo "$body" | grep -q 'reg_list = (uint32_t)(uintptr_t)cur;' || { echo "check_t41_suspend_all_1213: save list not stored in reg_list"; return 1; }
	echo "$body" | grep -q '5552' && { echo "check_t41_suspend_all_1213: NULL-based 5552 store back"; return 1; }
	echo "$body" | grep -q 'private_vmalloc(size << 3)' || { echo "check_t41_suspend_all_1213: vmalloc size not (size + 123) * 8"; return 1; }
	return 0
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	tmp=$(mktemp -d) || exit 2
	sed 's/reg_list = (uint32_t)(uintptr_t)cur;/*(uint32_t *)((char *)28 + 5552) = (uint32_t)(uintptr_t)cur;/' "$f" > "$tmp/tx_isp_t41_recovered.c"
	if check "$tmp/tx_isp_t41_recovered.c" >/dev/null; then echo "check_t41_suspend_all_1213: mutation not detected"; rm -rf "$tmp"; exit 1; fi
	rm -rf "$tmp"
fi
o=$d/tx_isp_t41_recovered.o
# openimp #1654/#1831: the merge gate has no in-tree .o; use the per-tree object of tools/oracle_env.sh then (no silent SKIP)
[ -f "$o" ] || o=${T41_RECOVERED_O:-${T41_OBJ:-$o}}
if [ -n "$T41_OEM_KO" ] && [ -f "$T41_OEM_KO" ] && [ -f "$o" ] && python3 -c 'import unicorn, elftools' 2>/dev/null; then
	python3 "$(dirname "$0")/../tools/ko_emu/t33_binoracle.py" "$T41_OEM_KO" "$o" "$(dirname "$0")/t41/oracle_specs_1213/tisp_suspend_all.spec" --n 200 --faultequal --max-fault-pct 50 | tail -1 | grep -q ', 0 mismatches' || { echo "check_t41_suspend_all_1213: oracle mismatch"; exit 1; }
	echo "check_t41_suspend_all_1213: ok (source + oracle)"
else
	echo "check_t41_suspend_all_1213: ok (source; oracle SKIP: set T41_OEM_KO and build driver/t41)"
fi
