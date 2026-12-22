#!/bin/sh
# check_t23_oracle_1398.sh [--mutate] [driver/t23]   (openimp #1397, #1398)
#
# Stock tx-isp-t23.ko copies the gamma (0x1ba8c, linear AND WDR curve), sharpen (0x42514), DMSC (0x54d94) and
# CLM (0x3b1dc) tuning from the active bank (GIB 0x1d438 too: ours read bank + 0x5b9c instead of + 0x2a9c) in tparams; ours read them through regtrace_t23_read_tuning_data
# into a vmalloc buffer (the file when no bank is loaded) and the WDR gamma was a copy of the linear one.
# tiziano_bcsh_init (0x270d8) starts from the D matrix and returns 0; tiziano_bcsh_Tccm_Comp2Orig (0x2471c)
# has no pointer fallbacks; tiziano_ccm_lut_parameter (0x22ae0) does not mask the low half;
# tisp_lsc_lut_mirror_exchange (0x22204) has no argument checks; tiziano_ccm_dn_params_refresh (0x2356c) sets
# ccm_real (the lift wrote a byte into tisp_BCSH_as32CCMMatrix_t); tisp_set_sharpness (0x657b0) passes a1 on.
# Guard: those shapes in the source.  Oracle (T23_OEM_KO + T23_CORE_O): tests/t23_oracle_1398/*.spec (also
# tiziano_gib_deir_ir_interpolation, tisp_channel_start, tisp_channel_main_stop: vendor-equal, #539 tr-t23c).
# --mutate: each listed regression must fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd)
d=${1:-$H/../driver/t23}
f=$d/tx_isp_t23_core.c
nm=check_t23_oracle_1398
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t23]" >&2; exit 2; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
body() {  # $1 = file, $2 = exact definition line
	awk -v h="$2" '$0 == h {p=1; next} p && /^}/ {exit} p' "$1"
}
bank() {  # $1 = file, $2 = definition line, $3 = REGTRACE offset macro
	b=$(body "$1" "$2")
	[ -n "$b" ] || { echo "$nm: '$2' not found"; return 1; }
	echo "$b" | grep -qE 'regtrace_t23_read_tuning_data|private_vmalloc|private_vfree' &&
		{ echo "$nm: '$2' reads the tuning file / allocates"; return 1; }
	echo "$b" | tr -d '\n' | grep -qE "params = tparams \+ T23_TPARAMS_ACTIVE_OFFSET \+ +\($3 - T23_IQ_HEADER_SIZE\);" ||
		{ echo "$nm: '$2' does not copy from the active bank"; return 1; }
	return 0
}
run() {  # $1 = source file
	bank "$1" 'int32_t tiziano_gamma_params_refresh(void)' REGTRACE_T23_GAMMA_TUNING_OFFSET || return 1
	bank "$1" 'int32_t tiziano_sharpen_params_refresh(void)' REGTRACE_T23_SHARPEN_TUNING_OFFSET || return 1
	bank "$1" 'int32_t tiziano_dmsc_params_refresh(void)' REGTRACE_T23_DMSC_TUNING_OFFSET || return 1
	bank "$1" 'static __always_inline int regtrace_t23_source_clm_load_tuning(void)' REGTRACE_T23_CLM_TUNING_OFFSET || return 1
	bank "$1" 'int32_t tiziano_gib_params_refresh(void) {' REGTRACE_T23_GIB_TUNING_OFFSET || return 1
	body "$1" 'int32_t tiziano_ccm_dn_params_refresh(void)' |
		grep -qF '((struct t23_ccm_ev_state *)ccm_real)->force_update = 1;' ||
		{ echo "$nm: tiziano_ccm_dn_params_refresh does not set ccm_real"; return 1; }
	body "$1" 'int32_t tiziano_gamma_params_refresh(void)' | tr -d '\n' |
		grep -qE 'memcpy\(tiziano_gamma_lut_wdr, params \+ REGTRACE_T23_GAMMA_TUNING_SIZE,' ||
		{ echo "$nm: WDR gamma not taken from the bank"; return 1; }
	b=$(body "$1" 'int32_t tiziano_bcsh_init(void)')
	echo "$b" | grep -qF 'memcpy(tisp_BCSH_as32CCMMatrix, tisp_BCSH_as32CCMMatrix_d, 36);' &&
		! echo "$b" | grep -qE 'tuning_status|Comp2Orig' && echo "$b" | grep -qF '    return 0;' ||
		{ echo "$nm: tiziano_bcsh_init is not the stock tail"; return 1; }
	body "$1" 'int32_t tiziano_bcsh_Tccm_Comp2Orig(void)' | grep -qF 'valid_ptr' &&
		{ echo "$nm: tiziano_bcsh_Tccm_Comp2Orig has pointer fallbacks"; return 1; }
	b=$(body "$1" 'int32_t tiziano_ccm_lut_parameter(void *ctx)')
	echo "$b" | grep -qE '0xffffU|-EINVAL' && { echo "$nm: tiziano_ccm_lut_parameter masks / checks"; return 1; }
	echo "$b" | grep -qF 'value = (matrix[i + 1] << 16) | value;' || { echo "$nm: tiziano_ccm_lut_parameter pair"; return 1; }
	b=$(awk '/^int32_t tisp_lsc_lut_mirror_exchange\(void \*lut_mem, int32_t idx_a, int32_t idx_b,$/ {n++} n == 2 && /^\{/ {p=1; next} p && /^}/ {exit} p' "$1")
	[ -n "$b" ] || { echo "$nm: tisp_lsc_lut_mirror_exchange not found"; return 1; }
	echo "$b" | grep -qF -- '-EINVAL' && { echo "$nm: tisp_lsc_lut_mirror_exchange checks its arguments"; return 1; }
	echo "$b" | grep -qF 'uint32_t keep_a = ((1U - (uint32_t)lane_a) * 12U) & 31U;' ||
		{ echo "$nm: tisp_lsc_lut_mirror_exchange keep mask"; return 1; }
	body "$1" 'int32_t tisp_set_sharpness(uint32_t unused, uint32_t value)' |
		grep -qF 'return tisp_dmsc_sharpness_set(value & 0xffU, value);' ||
		{ echo "$nm: tisp_set_sharpness a1"; return 1; }
	return 0
}
run "$f" || exit 1
if [ $mut = 1 ]; then
	m=0; n=0
	mutant() {  # $1 = name, $2 = sed script
		n=$((n + 1)); sed "$2" "$f" > "$W/m.c"
		if run "$W/m.c" > /dev/null; then echo "$nm: mutant '$1' survived"; m=1; fi
	}
	mutant gamma-wdr 's/memcpy(tiziano_gamma_lut_wdr, params + REGTRACE_T23_GAMMA_TUNING_SIZE,/memcpy(tiziano_gamma_lut_wdr, params,/'
	mutant sharpen-file '/^    REGTRACE_T23_SHARPEN_TUNING_FIELDS(REGTRACE_T23_SHARPEN_COPY_FIELD)$/i\
    regtrace_t23_read_tuning_data(0, (void *)params, 4);'
	mutant dmsc-base 's/^        (REGTRACE_T23_DMSC_TUNING_OFFSET - T23_IQ_HEADER_SIZE);$/        REGTRACE_T23_DMSC_TUNING_OFFSET;/'
	mutant clm-alloc '/^    memcpy(tiziano_clm_h_a_lut, params + 0x0000U, 0x41aU);$/i\
    private_vmalloc(4);'
	mutant bcsh-d 's/^    memcpy(tisp_BCSH_as32CCMMatrix, tisp_BCSH_as32CCMMatrix_d, 36);$/    tiziano_bcsh_Tccm_Comp2Orig();/'
	mutant ccm-mask 's/value = (matrix\[i + 1\] << 16) | value;/value = (matrix[i + 1] << 16) | (value \& 0xffffU);/'
	mutant mirror-check 's/^    uint32_t \*word_a = (uint32_t \*)lut_mem + idx_a;$/    uint32_t *word_a = (uint32_t *)lut_mem + idx_a; if (!lut_mem) return -EINVAL;/'
	mutant gib-base 's/^        (REGTRACE_T23_GIB_TUNING_OFFSET - T23_IQ_HEADER_SIZE);$/        0x5b9cU;/'
	mutant ccm-real 's/^    ((struct t23_ccm_ev_state \*)ccm_real)->force_update = 1;$/    *(uint8_t *)\&tisp_BCSH_as32CCMMatrix_t = 1;/'
	mutant sharp-a1 's/return tisp_dmsc_sharpness_set(value & 0xffU, value);/return tisp_dmsc_sharpness_set(value \& 0xffU, 0);/'
	[ $m = 0 ] || exit 1
	echo "$nm: ok ($n/$n mutants killed)"
fi
if [ -z "${T23_CORE_O:-}" ] && [ -r "${T23_KBUILD_CMD:-}" ] && [ -r "${T23_OEM_KO:-}" ]; then
	sh "$H/t23_core_o.sh" "$W/core.o" "$f" > /dev/null 2>&1 && T23_CORE_O=$W/core.o
fi
if [ ! -r "${T23_OEM_KO:-}" ] || [ ! -r "${T23_CORE_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$nm: oracle SKIP (T23_OEM_KO / T23_CORE_O = tx_isp_t23_core.o / python3 unicorn+pyelftools missing)"
	exit 0
fi
rc=0
for s in "$H"/t23_oracle_1398/*.spec; do
	out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T23_OEM_KO" "$T23_CORE_O" "$s" --n "${N:-300}" 2>&1 | tail -1)
	echo "$out" | grep -q ' 0 mismatches$' || { echo "$nm: oracle FAIL $(basename "$s"): $out"; rc=1; }
done
[ $rc = 0 ] && echo "$nm: oracle ok (vendor == ours, $(ls "$H"/t23_oracle_1398/*.spec | wc -l) specs)"
exit $rc
