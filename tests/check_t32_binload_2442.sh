#!/bin/sh
# check_t32_binload_2442.sh [driver dir]   (Lu-Fi/openimp #2442)
# T32 / T33: an IQ bin load (SET_TIZIANO_PAR) ends the sets that live in the vendor's tune blocks, which are the parsed
# bin (tx-isp-t32.ko 0x2e4f8 / 0x3cc30, tx-isp-t33.ko 0x33cd0 / 0x38f98); a stream restart does not replay them.
# The anti-flicker request is the exception, it stays (openimp #2596, check_t32_antiflick_keep_2596.sh).
# Real functions on the host; every mutant must fail.
D=${1:-$(dirname "$0")/../driver}/t32; N=t32_binload_2442
CC=${CC:-cc}; HOST=$(dirname "$0")/t32_binload_2442_host.c
[ -f "$D/tx_isp_t32_tunblk.c" ] || { echo "usage: $0 [driver dir]" >&2; exit 2; }
T=$(mktemp -d) || exit 1
trap 'rm -rf "$T"' EXIT
body() { awk -v s="$2" 'index($0, s) == 1 && !/;$/ {on = 1} on {print} on && /^}/ {exit}' "$1"; }
run() { # <dir> <tag>; rc 2 = does not build
	{ awk '/^enum tb_rop \{/ {on = 1} on {print} /^static struct task_struct \*tb_replayer/ {exit}' "$1/tx_isp_t32_tunblk.c"
	for f in 'static bool tb_rec_full(' 'static void tb_rec_drop(' 'static void tb_rec(' 'static bool tb_rec_in_bin(' 'void t32_tunblk_bin_loaded('; do
		body "$1/tx_isp_t32_tunblk.c" "$f"; done; body "$1/tx_isp_t32_tunctl.c" 'void t32_tunctl_bin_loaded('; } >"$T/bodies.h"
	$CC -O1 -w -I"$T" "$HOST" -o "$T/$2" 2>"$T/$2.err" || return 2
	timeout 10 "$T/$2" >"$T/$2.log" 2>&1 || return 1
	# the load drops them before the live switch
	body "$1/tx_isp_t32_core.c" 'static int t32_set_tiziano_par(' | awk '/t32_tunctl_bin_loaded\(par->vinum\);/ {l = NR} /_core_bin_switch\(par\);/ {if (!l) exit 1; n++} END {exit !(l && n == 2)}'
}
run "$D" ok || { echo "$N: FAIL"; head -6 "$T/ok.log" "$T/ok.err" 2>/dev/null; exit 1; }
n=0
mut() { # <name> <file> <sed>
	n=$((n + 1)); rm -rf "$T/d"; mkdir "$T/d"; cp "$D"/tx_isp_t32_core.c "$D"/tx_isp_t32_tunblk.c "$D"/tx_isp_t32_tunctl.c "$T/d/"
	sed -i "$3" "$T/d/tx_isp_t32_$2.c"
	cmp -s "$D/tx_isp_t32_$2.c" "$T/d/tx_isp_t32_$2.c" && { echo "$N: mutant $1 did not apply"; exit 1; }
	run "$T/d" "m$n"; r=$?
	[ $r = 1 ] || { echo "$N: mutant $1 survived or does not build (rc $r)"; exit 1; }
}
mut keep-weight tunblk 's/^	case TBR_AE_WEIGHT: case TBR_AE_SCENE:/	case TBR_AE_SCENE:/'
mut keep-awb tunblk 's/^	case TBR_AWB_WEIGHT: case TBR_AWB_CTTREND:/	case TBR_AWB_CTTREND:/'
mut drop-all tunblk 's/ && tb_rec_in_bin(tb_log\[i\].op)//'
mut any-input tunblk '/^void t32_tunblk_bin_loaded/,/^}/s/tb_log\[i\].ch == ch && //'
mut drop-flicker tunctl '/^void t32_tunctl_bin_loaded/,/^}/s/^	t32_tunblk_bin_loaded(ch);/	t32_tc_af_pend = false; t32_tunblk_bin_loaded(ch);/'
mut not-called core '/t32_tunctl_bin_loaded(par->vinum);/d'
echo "$N: PASS ($n mutants killed)"
