#!/bin/sh
# check_t41_msca_irsca_1214.sh [--mutate] [driver/t41]   (Lu-Fi/openimp#1214)
# T41 IR scaler: tisp_msca_init must call tisp_irsca_para_calc(ch) + tisp_irsca_write_reg(ch) after the
# workspace words and before 0xf0080 = 0 (vendor tx-isp-t41.ko 0x63514 / 0x63528).  The dead tisp_msca_params_update /
# tisp_msca_param_array_set were removed (openimp #539), so only msca_init is guarded.
# 1. source guard (--mutate: a dropped call must fail);
# 2. binary oracle vs the vendor module when T41_OEM_KO and the built tx_isp_t41_recovered.o exist
#    (tests/t41/oracle_specs_1214/*.spec, unicorn), else SKIP.
mut=0
[ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
body() { awk -v h="$2" '$0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	b=$(body "$1" 'int32_t tisp_msca_init(uint32_t a0, uint32_t a1, uint32_t a2)' )   # whole body: the lifted #else side is gone since #1293
	echo "$b" | tr '\n' ' ' | grep -q 'msca_info = workspace;.*tisp_irsca_para_calc(a0);.*tisp_irsca_write_reg(a0);.*system_reg_write(0x0f0080, 0);' || { echo "check_t41_msca_irsca_1214: msca_init does not program the IR scaler like the vendor"; return 1; }
	return 0
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	tmp=$(mktemp -d) || exit 2
	for m in 's/^    tisp_irsca_write_reg(a0);$//'; do
		sed "$m" "$f" > "$tmp/tx_isp_t41_recovered.c"
		if check "$tmp/tx_isp_t41_recovered.c" >/dev/null; then echo "check_t41_msca_irsca_1214: mutation not detected: $m"; rm -rf "$tmp"; exit 1; fi
	done
	rm -rf "$tmp"
fi
o=$d/tx_isp_t41_recovered.o
# openimp #1817: the merge gate has no in-tree .o; use the per-tree object of tools/oracle_env.sh then (no silent SKIP)
[ -f "$o" ] || o=${T41_RECOVERED_O:-${T41_OBJ:-$o}}
if [ -n "$T41_OEM_KO" ] && [ -f "$T41_OEM_KO" ] && [ -f "$o" ] && python3 -c 'import unicorn, elftools' 2>/dev/null; then
	for s in "$(dirname "$0")"/t41/oracle_specs_1214/*.spec; do
		python3 "$(dirname "$0")/../tools/ko_emu/t33_binoracle.py" "$T41_OEM_KO" "$o" "$s" --n 200 --faultequal --max-fault-pct 50 | tail -1 | grep -q ', 0 mismatches' || { echo "check_t41_msca_irsca_1214: oracle mismatch $(basename "$s")"; exit 1; }
	done
	echo "check_t41_msca_irsca_1214: ok (source + oracle)"
else
	echo "check_t41_msca_irsca_1214: ok (source; oracle SKIP: set T41_OEM_KO and build driver/t41)"
fi
