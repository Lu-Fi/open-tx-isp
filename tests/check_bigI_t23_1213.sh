#!/bin/sh
# check_bigI_t23_1213.sh [--mutate]   (openimp #539 batch I, #1399, #1441; trimmed 2026-12-14, #539)
#
# T23 rewrite proven against tx-isp-t23.ko in Unicorn (tools/ko_emu/t33_binoracle.py, bigI_t23_ivdc_isr.spec):
#   ivdc_core_interrupt_service_routine 0xc1c4: readable status-bit counters
# The lifted CCM attr / mask block handlers (tisp_ccm_get_attr, tisp_g/s_mscaler_mask_block_attr, ...) were unreached on
# T23 (only the 7 image controls call the lifted s/g_ctrl) and are removed; their guards and specs went with them.
# Source guard: the vendor-equal form is present.  --mutate: a wrong DMA-done bit must fail.
# Oracle part with T23_OEM_KO + T23_CORE_O, else SKIP.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd)
F23=$H/../driver/t23/tx_isp_t23_core.c
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
need() {  # $1 = file, $2 = fixed string
	grep -qF -- "$2" "$1" || { echo "check_bigI_t23_1213: missing in $(basename "$1"): $2"; return 1; }
}
run23() {
	need "$1" 'if (st & 0x00400000U) {' &&
	need "$1" 'regs->int_clear = st;'
}
run23 "$F23" || exit 1
echo "check_bigI_t23_1213: source ok"
if [ $mut = 1 ]; then
	m=0; n=0
	mutant() {  # $1 = t21|t23, $2 = name, $3 = sed script
		n=$((n + 1))
		sed "$3" "$F23" > "$W/m.c"; run23 "$W/m.c" > /dev/null && { echo "check_bigI_t23_1213: mutant '$2' survived"; m=1; }
	}
	mutant t23 dmadone 's/if (st & 0x00400000U) {/if (st \& 0x04000000U) {/'
	[ $m = 0 ] || exit 1
	echo "check_bigI_t23_1213: ok ($n/$n mutants killed)"
fi
if ! python3 -c "import unicorn, elftools" 2>/dev/null; then echo "check_bigI_t23_1213: oracle SKIP (python3 unicorn+pyelftools missing)"; exit 0; fi
orc() {  # $1 = vendor ko, $2 = our object, $3.. = spec names
	k=$1; o=$2; shift 2
	for s in "$@"; do
		out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$k" "$o" "$H/bigI_$s.spec" --n "${N:-300}" --faultequal --max-fault-pct 50 2>&1 | tail -1)
		echo "$out" | grep -q ' 0 mismatches$' || { echo "check_bigI_t23_1213: oracle $s FAIL: $out"; return 1; }
	done
}
if [ -r "${T23_OEM_KO:-}" ] && [ -r "${T23_CORE_O:-}" ]; then
	orc "$T23_OEM_KO" "$T23_CORE_O" t23_ivdc_isr || exit 1
	echo "check_bigI_t23_1213: T23 oracle ok (vendor == ours)"
else echo "check_bigI_t23_1213: T23 oracle SKIP (T23_OEM_KO / T23_CORE_O missing)"; fi
