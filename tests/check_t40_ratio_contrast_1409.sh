#!/bin/sh
# check_t40_ratio_contrast_1409.sh [--mutate] [driver/t40]   (openimp #1409)
#
# SetModule_Ratio entry 3 (dpc) and SetFixedContraster apply like the vendor:
#  - tisp_s_module_ratio_attr calls tisp_s_dpc_ratio for entry 3 (vendor 0x750a4 dispatch);
#  - tisp_s_dpc_ratio reads the dpc entry (+856 enable, +860 ratio, 128 when off) and runs
#    t40_dpc_ratio (tx_isp_t40_dpc.h: tables 4/5/17/18 from the bank, then the DPC refresh);
#  - tisp_s_fixed_contrast_attr stores MJPEG mode / Y low / Y high and runs the BCSH ev + ct
#    update (vendor tisp_bcsh_set_mjpeg_contrast 0x6b248).
# The arithmetic is proven by tools/ko_emu/oracle_t40_dpc_ratio_1409.py (vendor tisp_s_dpc_ratio vs
# ours, runs here with T40_OEM_KO + T40_RECOVERED_O, else SKIP) and the MJPEG step of
# tests/t40/c_chains_host/bcsh.c (t40_bitexact_host).
# --mutate: a dropped dispatch, ratio source or MJPEG store must fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd)
d=${1:-$H/../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
body() {  # $1 file, $2 exact definition line
	awk -v h="$2" '$0 == h {p=1; next} p && /^}/ {exit} p' "$1"; }
run() {  # $1 = source file
	body "$1" 'int32_t tisp_s_module_ratio_attr(uint32_t ratio_bank, uintptr_t attr_addr)' |
		grep -qE '^ +int pret = tisp_s_dpc_ratio\(ratio_bank\);$' ||
		{ echo "check_t40_ratio_contrast_1409: module ratio entry 3 does not call tisp_s_dpc_ratio"; return 1; }
	body "$1" 'int32_t tisp_s_dpc_ratio(uint32_t sec)' |
		grep -qF 'return t40_dpc_ratio(*(uint32_t *)(t + 856) ? t[860] : 128);' ||
		{ echo "check_t40_ratio_contrast_1409: tisp_s_dpc_ratio does not apply the dpc ratio entry"; return 1; }
	b=$(body "$1" 'int32_t tisp_s_fixed_contrast_attr(uintptr_t bank, uintptr_t range_bytes)')
	for l in 't40_bcsh.mjpeg_mode[bank] = b[0];' 't40_bcsh.mjpeg_y_low[bank] = b[1];' \
		't40_bcsh.mjpeg_y_high[bank] = b[2];' 't40_bcsh_ev_update(0);' 't40_bcsh_ct_update(0);'; do
		echo "$b" | grep -qF "$l" || { echo "check_t40_ratio_contrast_1409: fixed contrast misses '$l'"; return 1; }
	done
	return 0
}
run "$f" || exit 1
if [ $mut = 1 ]; then
	m=0; n=0
	mutant() {  # $1 = name, $2 = sed script
		n=$((n + 1)); sed "$2" "$f" > "$W/m.c"
		if run "$W/m.c" > /dev/null; then echo "check_t40_ratio_contrast_1409: mutant '$1' survived"; m=1; fi
	}
	mutant nodispatch 's/int pret = tisp_s_dpc_ratio(ratio_bank);/int pret = 0;/'
	mutant source 's/? t\[860\] : 128);/? t[859] : 128);/'
	mutant store 's/t40_bcsh.mjpeg_y_high\[bank\] = b\[2\];/t40_bcsh.mjpeg_y_high[bank] = b[1];/'
	mutant noupdate 's/^        t40_bcsh_ev_update(0);$/        ;/'
	[ $m = 0 ] || exit 1
	echo "check_t40_ratio_contrast_1409: ok ($n/$n source mutants killed)"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_ratio_contrast_1409: oracle SKIP (T40_OEM_KO / T40_RECOVERED_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
python3 "$H/../tools/ko_emu/oracle_t40_dpc_ratio_1409.py" "$T40_OEM_KO" "$T40_RECOVERED_O" --n "${N:-300}" | tail -1 | grep -q ' 0 mismatches$' ||
	{ echo "check_t40_ratio_contrast_1409: oracle FAIL"; exit 1; }
echo "check_t40_ratio_contrast_1409: oracle ok (vendor tisp_s_dpc_ratio == ours)"
