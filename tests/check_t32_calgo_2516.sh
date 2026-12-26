#!/bin/sh
# check_t32_calgo_2516.sh [driver dir]   (Lu-Fi/openimp #2516)
# T32 custom AE / AWB libraries: the real t33_tb_calgo_* (tx_isp_t32_tunblk.c) and awbc_lum_apply / t32_awbc_calgo_lum
# (tx_isp_t32_awbc.c) on random AE / AWB blocks against the oracle-checked ports of the vendor functions
# (tisp_ae_algo_init 0x3597c, tisp_ae_algo_getinfo 0x35c44, tisp_awb_algo_init 0x3fe90, tisp_awb_algo_getinfo 0x3fd6c),
# and the wiring: ioctls and release in every build, both ticks, the Kbuild unit.  Every mutant must fail.
D=${1:-$(dirname "$0")/../driver}; N=t32_calgo_2516; CC=${CC:-cc}
t=$D/t32/tx_isp_t32_tunblk.c a=$D/t32/tx_isp_t32_awbc.c HOST=$(dirname "$0")/t32_calgo_2516_host.c
[ -f "$t" ] && [ -f "$a" ] || { echo "usage: $0 [driver dir]" >&2; exit 2; }
T=$(mktemp -d) || exit 1
trap 'rm -rf "$T"' EXIT
run() { # <tunblk.c> <awbc.c> <tag>; rc 2 = does not build
	{ awk '/^void t33_awbc_cur_gain\(/ {p = 1} p {print} p && /^}/ && ++n == 3 {exit}' "$2"
	  sed -n '/^#define TB_AE(c, none)/p;/^#define TB_AWB(c, none)/p' "$1"
	  awk '/^#define TB_CA_IT/ {p = 1} p {print}' "$1"; } >"$T/bodies.h"
	$CC -O1 -w -fno-pie -no-pie -I"$T" -I"$D/t32" "$HOST" -o "$T/$3" 2>"$T/$3.err" || return 2
	"$T/$3" >"$T/$3.log" 2>&1 || return 1
}
wire() { # <core.c> <ae.c> <awbc.c> <Kbuild>: outside of every #if
	unif() { awk '/^#if/ {d++; next} /^#endif/ {d--; next} !d {print}' "$1"; }
	unif "$1" | grep -q '^	ret = t33_calgo_ioctl(file, cmd, arg);$' && unif "$1" | grep -q '^	t33_calgo_release(file);' &&
		unif "$2" | grep -q '^	t33_calgo_ae_tick();' && unif "$3" | grep -q '^	t33_calgo_awb_tick();' && grep -q 'tx_isp_t32_calgo\.o' "$4"
}
c=$D/t32/tx_isp_t32_core.c e=$D/t32/tx_isp_t32_ae.c k=$D/t32/Kbuild
wire "$c" "$e" "$a" "$k" || { echo "$N: FAIL (the T32 build does not serve the library ioctls)"; exit 1; }
run "$t" "$a" ok || { echo "$N: FAIL"; head -6 "$T/ok.log" "$T/ok.err" 2>/dev/null; exit 1; }
n=0
mut() { # <name> <tun|awbc> <sed>
	n=$((n + 1)); ft=$t fa=$a
	if [ "$2" = tun ]; then sed "$3" "$t" >"$T/m.c"; cmp -s "$t" "$T/m.c" && ft=; [ -n "$ft" ] && ft=$T/m.c
	else sed "$3" "$a" >"$T/m.c"; cmp -s "$a" "$T/m.c" && ft=; fa=$T/m.c; fi
	[ -n "$ft" ] || { echo "$N: mutant $1 did not apply"; exit 1; }
	run "$ft" "$fa" "m$n"; r=$?
	[ $r = 1 ] || { echo "$N: mutant $1 survived or does not build (rc $r)"; head -3 "$T/m$n.err"; exit 1; }
}
mut short-info tun 's/t32_wr32(info, 1956 + 4 \* k, t32_ld32(c.st, TB_CA_IT + 16 + 4 \* k));/;/'
mut wdr tun 's/	t32_wr32(info, 1972, t32_core_wdr(ch));/	;/'
mut short-limits tun 's/t32_ld32(c.tune, 480 + 4 \* k)/t32_ld32(c.tune, 448 + 4 * k)/'
mut start tun 's/	t32_wr32(init, 112, 1);/	;/'
mut hist-bounds tun 's/memcpy(init + 124, c.hist + 1044, 4);/;/'
mut awb-start-swap tun 's/t32_wr32(init, 4, t32_st16(c.tune, 3188));/t32_wr32(init, 4, t32_st16(c.tune, 3184));/'
mut awb-node tun 's/init\[12\] = (u8)t32_st16(c.tune, 3190);/;/'
mut awb-gain tun 's/	memcpy(info, g, sizeof(g));/	g[1] = g[0]; memcpy(info, g, sizeof(g));/'
mut awb-window-out tun 's/	memcpy(info + 16, th, sizeof(th));/	;/'
mut zone-source tun 's/c.sec + T32_AWB_SO(T32_AWB_ALG_ZONE_SRC)/c.sec + T32_AWB_SEC_ZONE/'
mut gain-measured awbc '/^void t33_awbc_cur_gain/,/^}/s/a->st->mode >= 1/a->st->mode > 8/'
mut lum-never awbc 's/	if (th\[0\] != lumov.w\[1\] || th\[1\] != lumov.w\[3\]) {/	if (0) {/'
mut lum-swap awbc 's/		lumov.w\[3\] = th\[1\];/		lumov.w[2] = th[1];/'
mut lum-no-switch awbc '/^static void awbc_lum_apply/,/^}/s/	lumov.w\[0\] = awbc_calgo;/	lumov.w[0] = 0;/'
for w in core ae awbc; do
	n=$((n + 1)); wc=$c we=$e wa=$a
	case $w in core) sed '/^	t33_calgo_release(file);/d' "$c" >"$T/w.c"; wc=$T/w.c;; ae) sed '/t33_calgo_ae_tick/d' "$e" >"$T/w.c"; we=$T/w.c;; awbc) sed '/t33_calgo_awb_tick/d' "$a" >"$T/w.c"; wa=$T/w.c;; esac
	wire "$wc" "$we" "$wa" "$k" && { echo "$N: mutant wire-$w survived"; exit 1; }
done
echo "$N: PASS ($n mutants killed)"
