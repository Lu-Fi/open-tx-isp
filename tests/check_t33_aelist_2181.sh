#!/bin/sh
# check_t33_aelist_2181.sh [driver dir]   (Lu-Fi/openimp #2181)
# T33 AE against its own module: the minimum EV is not "limited" (tx-isp-t33.ko 0x2c1b8 -> 0x2c074, T32 ko 0x2c774 is) and
# SetAeExpList stores the list and restarts the AE for any flag (0x322d4..0x3235c, T32 only for 1).  Both builds on the
# host; every mutant must fail in one of them.
D=${1:-$(dirname "$0")/../driver}; N=t33_aelist_2181
CC=${CC:-cc}; HOST=$(dirname "$0")/t32_aet33_2181_host.c
[ -f "$D/t32/tx_isp_t32_aev.h" ] || { echo "usage: $0 [driver dir]" >&2; exit 2; }
T=$(mktemp -d) || exit 1
trap 'rm -rf "$T"' EXIT
run() { # <t32 dir> <tag>; rc 2 = does not build
	for b in -DBUILD_T32 -DTX_ISP_T33; do
		$CC -O1 -w $b -I"$1" "$HOST" -o "$T/$2" 2>"$T/$2.err" || return 2
		timeout 10 "$T/$2" >"$T/$2.log" 2>&1 || return 1
	done
	# the shortest exposure 0 (B5-03): 1 line on the T33
	for v in 0:0 1:1; do
		{ grep -B1 -A4 '^#define T32_AEI_IT_MIN(v)	((v)' "$1/tx_isp_t32_aeinit.h"; echo 'int main(void) { return !(T32_AEI_IT_MIN(0U) == WANT && T32_AEI_IT_MIN(7U) == 7); }'; } >"$T/it.c"
		$CC -w -DWANT=${v%:*} $([ $v = 1:1 ] && echo -DTX_ISP_T33) "$T/it.c" -o "$T/it" 2>/dev/null && "$T/it" || return 1
	done
	grep -q '^	t32_wr32(B, T32_AEB_SNS, T32_AEI_IT_MIN(t32_ld32(S, 68)));' "$1/tx_isp_t32_aeinit.h" || return 1
	awk '/^static bool tb_rec_full\(/ {on = 1} on && /^#ifndef TX_ISP_T33/ {g = 1} on && /TBR_AE_EXPLIST/ {exit !g}' "$1/tx_isp_t32_tunblk.c"
}
run "$D/t32" ok || { echo "$N: FAIL"; head -6 "$T/ok.log" "$T/ok.err" 2>/dev/null; exit 1; }
n=0
mut() { # <name> <file> <sed>
	n=$((n + 1)); rm -rf "$T/d"; mkdir "$T/d"; cp -r "$D/t32" "$D/common" "$D/include" "$T/d/"
	sed -i "$3" "$T/d/t32/$2"
	cmp -s "$D/t32/$2" "$T/d/t32/$2" && { echo "$N: mutant $1 did not apply"; exit 1; }
	run "$T/d/t32" "m$n"; r=$?
	[ $r = 1 ] || { echo "$N: mutant $1 survived or does not build (rc $r)"; exit 1; }
}
mut it-min-zero tx_isp_t32_aeinit.h 's/((v) ? (v) : 1U)/(v)/'
mut it-min-t32 tx_isp_t32_aeinit.h 's/^\(#define T32_AEI_IT_MIN(v)	\)(v)$/\1((v) ? (v) : 1U)/'
mut it-min-unused tx_isp_t32_aeinit.h 's/T32_AEI_IT_MIN(t32_ld32(S, 68))/t32_ld32(S, 68)/'
mut t33-limited tx_isp_t32_aev.h 's/^\(#define T32_AEV_MIN_LIMITED	\)0/\11/'
mut t32-not-limited tx_isp_t32_aev.h 's/^\(#define T32_AEV_MIN_LIMITED	\)1/\10/'
mut min-gain tx_isp_t32_aev.h '/^static inline u32 t32_aev_core/,/^}/s/^			gain_c = sC;/			gain_c = 2 * sC;/'
mut list-as-t32 tx_isp_t32_stats.h 's/^#ifndef TX_ISP_T33	\/\* T33 ko 0x322d4.*/#if 1/'
mut list-as-t33 tx_isp_t32_stats.h 's/^#ifndef TX_ISP_T33	\/\* T33 ko 0x322d4.*/#if 0/'
mut replay tx_isp_t32_tunblk.c '/^static bool tb_rec_full/,/^}/s/^#ifndef TX_ISP_T33/#if 1/'
echo "$N: PASS ($n mutants killed)"
