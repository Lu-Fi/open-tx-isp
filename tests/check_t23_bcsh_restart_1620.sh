#!/bin/sh
# check_t23_bcsh_restart_1620.sh [--mutate] [driver/t23]   (openimp #1620)
#
# Stock tiziano_bcsh_init (tx-isp-t23.ko 0x270d8) only LOADS BCSH_ev / BCSH_ct (.data 400 << 10 / 6000, lw 0x271fc /
# 0x27220) to re-arm the EV / CT gates (BCSH_real +4 / +12); only tisp_bcsh_ev_update (sw 0x267d4) and
# tisp_bcsh_ct_update (sw 0x26870, CT in a0) write them.  Ours reset them to 1436 << 10 / 3187 at every init, so a
# streamer restart on an unchanged EV / CT (gates closed) kept tables of the wrong EV / CT.
# Guard: load values 400 << 10 / 6000, no write of regtrace_t23_bcsh_ev / _ct in tiziano_bcsh_init, the init re-arms
# t23_bcsh_prev_ev / _ct from them, the EV / CT updates compare against those gates, tisp_bcsh_ct_update takes the CT
# in its first argument and every caller passes it there.  Oracle (T23_OEM_KO + T23_CORE_O, optional T23_BINS = IQ
# bins): tools/ko_emu/oracle_t23_bcsh_restart_1620.py, init / EV / CT / re-init sequences vs the vendor.
# --mutate: a reset in the init, the old load values, a dropped re-arm or the old CT argument order must fail.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd)
d=${1:-$H/../driver/t23}
f=$d/tx_isp_t23_core.c
g=$d/tx_isp_t23_awb_runtime.inc
[ -f "$f" ] && [ -f "$g" ] || { echo "usage: $0 [--mutate] [driver/t23]" >&2; exit 2; }
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
body() {  # $1 = file, $2 = function definition line (exact)
	awk -v def="$2" '$0 == def {p=1; next} p && /^}/ {exit} p' "$1"
}
run() {  # $1 = core.c, $2 = awb_runtime.inc
	nm=check_t23_bcsh_restart_1620
	grep -qx 'static uint32_t regtrace_t23_bcsh_ev = 400U << 10;' "$1" &&
		grep -qx 'static uint32_t regtrace_t23_bcsh_ct = 6000U;' "$1" ||
		{ echo "$nm: BCSH EV / CT load values are not the OEM 400 << 10 / 6000"; return 1; }
	b=$(body "$1" 'int32_t tiziano_bcsh_init(void)')
	[ -n "$b" ] || { echo "$nm: tiziano_bcsh_init not found"; return 1; }
	echo "$b" | grep -qE 'regtrace_t23_bcsh_(ev|ct) *=' &&
		{ echo "$nm: tiziano_bcsh_init writes the BCSH EV / CT"; return 1; }
	echo "$b" | grep -qF 't23_bcsh_prev_ev = regtrace_t23_bcsh_ev >> 10;' &&
		echo "$b" | grep -qF 't23_bcsh_prev_ct = regtrace_t23_bcsh_ct;' ||
		{ echo "$nm: tiziano_bcsh_init does not re-arm the EV / CT gates"; return 1; }
	e=$(body "$1" 'int32_t tisp_bcsh_ev_update(uintptr_t ev, uintptr_t ignored)')
	echo "$e" | grep -qF 't23_bcsh_prev_ev = shifted;' && ! echo "$e" | grep -q 'static ' ||
		{ echo "$nm: tisp_bcsh_ev_update does not use the re-armed gate"; return 1; }
	c=$(body "$1" 'int32_t tisp_bcsh_ct_update(uint32_t ct, uintptr_t ignored)')
	[ -n "$c" ] || { echo "$nm: tisp_bcsh_ct_update(uint32_t ct, ...) not found (OEM: CT in a0)"; return 1; }
	echo "$c" | grep -qF 't23_bcsh_prev_ct = ct;' && ! echo "$c" | grep -q 'static ' ||
		{ echo "$nm: tisp_bcsh_ct_update does not use the re-armed gate"; return 1; }
	grep -h 'tisp_bcsh_ct_update(' "$1" "$2" | grep -qE 'tisp_bcsh_ct_update\((uintptr_t ignored|uintptr_t a0|0, )' &&
		{ echo "$nm: a tisp_bcsh_ct_update prototype / caller still has the CT in the second argument"; return 1; }
	return 0
}
run "$f" "$g" || exit 1
if [ $mut = 1 ]; then
	m=0; n=0
	mutant() {  # $1 = name, $2 = sed script, $3 = file (core|awb)
		n=$((n + 1)); cp "$f" "$W/c.c"; cp "$g" "$W/a.inc"
		if [ "${3:-core}" = awb ]; then sed "$2" "$g" > "$W/a.inc"; else sed "$2" "$f" > "$W/c.c"; fi
		if run "$W/c.c" "$W/a.inc" > /dev/null; then echo "check_t23_bcsh_restart_1620: mutant '$1' survived"; m=1; fi
	}
	mutant reset '/^    t23_bcsh_prev_ev = regtrace_t23_bcsh_ev >> 10;$/i\
    regtrace_t23_bcsh_ev = 1436U << 10;'
	mutant loadval 's/^static uint32_t regtrace_t23_bcsh_ct = 6000U;$/static uint32_t regtrace_t23_bcsh_ct = 3187U;/'
	mutant norearm '/^    t23_bcsh_prev_ct = regtrace_t23_bcsh_ct;$/d'
	mutant oldabi 's/^                tisp_bcsh_ct_update(result.ct, 0);$/                tisp_bcsh_ct_update(0, result.ct);/' awb
	[ $m = 0 ] || exit 1
	echo "check_t23_bcsh_restart_1620: ok ($n/$n mutants killed)"
fi
if [ ! -r "${T23_OEM_KO:-}" ] || [ ! -r "${T23_CORE_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t23_bcsh_restart_1620: oracle SKIP (T23_OEM_KO / T23_CORE_O = tx_isp_t23_core.o / python3 unicorn+pyelftools missing)"
	exit 0
fi
# shellcheck disable=SC2086
out=$(python3 "$H/../tools/ko_emu/oracle_t23_bcsh_restart_1620.py" "$T23_OEM_KO" "$T23_CORE_O" ${T23_BINS:-} --n "${N:-300}" 2>&1 | tail -1)
echo "$out" | grep -q ': 0 mismatches in ' || { echo "check_t23_bcsh_restart_1620: oracle FAIL: $out"; exit 1; }
echo "check_t23_bcsh_restart_1620: oracle ok ($out)"
