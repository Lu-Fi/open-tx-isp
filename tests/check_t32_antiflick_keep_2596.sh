#!/bin/sh
# check_t32_antiflick_keep_2596.sh [driver dir]   (Lu-Fi/openimp #2596)
# T32 / T33: the anti-flicker setting stays over the bank copy of a day / night switch and over a bin load between the
# set and the stream-on.  Beyond vendor: the words tune + 2920 / + 2922 / + 1660 are in the bin that the switch
# replaces.  Real functions on the host, both builds; every mutant must fail in one of them.
D=${1:-$(dirname "$0")/../driver}; N=t32_antiflick_keep_2596
CC=${CC:-cc}; HOST=$(dirname "$0")/t32_antiflick_keep_2596_host.c
[ -f "$D/t32/tx_isp_t32_tunctl.c" ] || { echo "usage: $0 [driver dir]" >&2; exit 2; }
T=$(mktemp -d) || exit 1
trap 'rm -rf "$T"' EXIT
body() { awk -v s="$2" 'index($0, s) == 1 && !/;$/ {on = 1} on {print} on && /^}/ {exit}' "$1"; }
run() { # <driver> <tag>; rc 2 = does not build
	for b in T32_BUILD TX_ISP_T33; do
		{ [ $b = T32_BUILD ] && body "$1/t32/tx_isp_t32_stats.h" 'static inline void t32_aea_set_antiflick('
		for f in 'int t32_tx_os_tisp_s_antiflick(' 'bool t32_tunctl_antiflick(' 'void t32_tunctl_bin_loaded(' 'void t32_tunctl_ae_attached('; do
			body "$1/t32/tx_isp_t32_tunctl.c" "$f"; done
		if [ $b = T32_BUILD ]; then body "$1/t32/tx_isp_t32_ae.c" 'int t32_aec_dn_refresh('
		else body "$1/t33/tx_isp_t33_aec.c" 'void t33_aec_switch_sec('; fi; } >"$T/cut.inc"
		$CC -O1 -w -D$b -I"$T" "$HOST" -o "$T/$2" 2>"$T/$2.err" || return 2
		timeout 10 "$T/$2" >"$T/$2.log" 2>&1 || return 1
	done
	# the T33 table and trigger follow the copy
	body "$1/t32/tx_isp_t32_hw.c" 'void t33_refresh_para(' | awk '/t33_aec_switch_sec\(/ {s = NR} /t33_ae_switch_para\(0\)/ {ok = s} END {exit !ok}'
}
run "$D" ok || { echo "$N: FAIL"; head -8 "$T/ok.log" "$T/ok.err" 2>/dev/null; exit 1; }
n=0
mut() { # <name> <file> <sed>
	n=$((n + 1)); rm -rf "$T/d"; mkdir -p "$T/d/t32" "$T/d/t33"
	cp "$D"/t32/tx_isp_t32_stats.h "$D"/t32/tx_isp_t32_tunctl.c "$D"/t32/tx_isp_t32_ae.c "$D"/t32/tx_isp_t32_hw.c "$T/d/t32/"
	cp "$D"/t33/tx_isp_t33_aec.c "$T/d/t33/"
	sed -i "$3" "$T/d/$2"
	cmp -s "$D/$2" "$T/d/$2" && { echo "$N: mutant $1 did not apply"; exit 1; }
	run "$T/d" "m$n"; r=$?
	[ $r = 1 ] || { echo "$N: mutant $1 survived or does not build (rc $r)"; exit 1; }
}
mut t32-lost t32/tx_isp_t32_ae.c '/^int t32_aec_dn_refresh/,/^}/s/if (t32_tunctl_antiflick(af))/if (0)/'
mut t33-lost t33/tx_isp_t33_aec.c '/^void t33_aec_switch_sec/,/^}/s/if (t32_tunctl_antiflick(af) \&\& /if (0 \&\& /'
mut t33-before-copy t33/tx_isp_t33_aec.c '/^void t33_aec_switch_sec/,/^}/{/memcpy(aec.b.T/d;s/^	mutex_unlock/	memcpy(aec.b.T, sec, T32_AEI_T_BYTES);\n&/}'
mut dropped-by-load t32/tx_isp_t32_tunctl.c '/^void t32_tunctl_bin_loaded/,/^}/s/^	t32_tunblk_bin_loaded(ch);/	t32_tc_af_pend = false;/'
mut always t32/tx_isp_t32_tunctl.c '/^bool t32_tunctl_antiflick/,/^}/s/if (!READ_ONCE(t32_tc_af_pend))/if (0)/'
mut other-input t32/tx_isp_t32_tunctl.c '/^bool t32_tunctl_antiflick/,/^}/s/t32_tc\[0\].antiflick, /t32_tc[1].antiflick, /'
mut any-input t32/tx_isp_t32_tunctl.c '/^int t32_tx_os_tisp_s_antiflick/,/^}/s/^	if (!ch)/	if (1)/'
echo "$N: PASS ($n mutants killed)"
