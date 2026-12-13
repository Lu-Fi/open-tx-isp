#!/bin/sh
# check_t23_bcsh_refresh_1417.sh [--mutate] [driver/t23]   (openimp #1417)
#
# Stock tiziano_bcsh_params_refresh (tx-isp-t23.ko 0x26c74) copies the BCSH tuning from the active bank in
# tparams (tparams + 0x28258 = bank + 0x15158, the night bank after a day/night switch) and sorts the CT
# list (tisp_bcsh_sort_ct_list).  Ours read the block from the tuning FILE (day bank) through
# regtrace_t23_read_tuning_data.  Guard: the function takes params from tparams + T23_TPARAMS_ACTIVE_OFFSET
# + (0x15170 - header), reads no file, allocates nothing, and still sorts the CT list.  Oracle (T23_OEM_KO +
# T23_CORE_O): t23_bcsh_refresh_1417.spec, the whole BCSH block of tparams compared, sort trapped.
# --mutate: a file read, a wrong bank base or a dropped sort must fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd)
d=${1:-$H/../driver/t23}
f=$d/tx_isp_t23_core.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t23]" >&2; exit 2; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
run() {  # $1 = source file
	b=$(awk '/^void tiziano_bcsh_params_refresh\(void\)$/ {p=1; next} p && /^}/ {exit} p' "$1")
	[ -n "$b" ] || { echo "check_t23_bcsh_refresh_1417: tiziano_bcsh_params_refresh not found"; return 1; }
	echo "$b" | grep -qE 'regtrace_t23_read_tuning_data|private_vmalloc|private_vfree' &&
		{ echo "check_t23_bcsh_refresh_1417: tiziano_bcsh_params_refresh reads the tuning file / allocates"; return 1; }
	echo "$b" | tr -d '\n' | grep -qE 'params = tparams \+ T23_TPARAMS_ACTIVE_OFFSET \+ +\(REGTRACE_T23_BCSH_TUNING_OFFSET - T23_IQ_HEADER_SIZE\);' ||
		{ echo "check_t23_bcsh_refresh_1417: BCSH params are not taken from the active bank"; return 1; }
	echo "$b" | grep -qF 'tisp_bcsh_sort_ct_list((int32_t *)(void *)bcsh_ct_list);' ||
		{ echo "check_t23_bcsh_refresh_1417: CT list sort missing"; return 1; }
	return 0
}
run "$f" || exit 1
if [ $mut = 1 ]; then
	m=0; n=0
	mutant() {  # $1 = name, $2 = sed script
		n=$((n + 1)); sed "$2" "$f" > "$W/m.c"
		if run "$W/m.c" > /dev/null; then echo "check_t23_bcsh_refresh_1417: mutant '$1' survived"; m=1; fi
	}
	mutant file '/^    memcpy(&bcsh_ccm_en, params + BCSH_TPARAMS_CCM_EN_OFF, 4);$/i\
    regtrace_t23_read_tuning_data(REGTRACE_T23_BCSH_TUNING_OFFSET, (void *)params, 4);'
	mutant base 's/    const unsigned char \*params = tparams + T23_TPARAMS_ACTIVE_OFFSET +/    const unsigned char *params = tparams +/'
	mutant nosort 's/^    tisp_bcsh_sort_ct_list((int32_t \*)(void \*)bcsh_ct_list);$/    ;/'
	[ $m = 0 ] || exit 1
	echo "check_t23_bcsh_refresh_1417: ok ($n/$n mutants killed)"
fi
if [ ! -r "${T23_OEM_KO:-}" ] || [ ! -r "${T23_CORE_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t23_bcsh_refresh_1417: oracle SKIP (T23_OEM_KO / T23_CORE_O = tx_isp_t23_core.o / python3 unicorn+pyelftools missing)"
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T23_OEM_KO" "$T23_CORE_O" "$H/t23_bcsh_refresh_1417.spec" --n "${N:-300}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t23_bcsh_refresh_1417: oracle FAIL: $out"; exit 1; }
echo "check_t23_bcsh_refresh_1417: oracle ok (vendor == ours)"
