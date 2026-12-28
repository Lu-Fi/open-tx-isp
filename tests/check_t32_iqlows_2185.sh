#!/bin/sh
# check_t32_iqlows_2185.sh [driver dir]   (Lu-Fi/openimp #2185)
# T32 / T33 IQ blocks: defog and statistics set-up without memory, LSC grid fallback to 80 x 80 (vendor), at most three
# LSC tables, SetGamma mode 0 with the gamma strength law.  Real headers on the host; every mutant must fail.
D=${1:-$(dirname "$0")/../driver}; N=t32_iqlows_2185
CC=${CC:-cc}; HOST=$(dirname "$0")/t32_iqlows_2185_host.c
[ -f "$D/t32/tx_isp_t32_lsc.h" ] || { echo "usage: $0 [driver dir]" >&2; exit 2; }
T=$(mktemp -d) || exit 1
trap 'rm -rf "$T"' EXIT
body() { awk -v s="$2" 'index($0, s) == 1 && !/;$/ {on = 1} on {print} on && /^}/ {exit}' "$1"; }
run() { # <driver dir> <tag>; rc 2 = does not build
	$CC -O1 -w -I"$1" -I"$1/t32" "$HOST" -o "$T/$2" 2>"$T/$2.err" || return 2
	sh -c 'timeout 10 "$0"' "$T/$2" >"$T/$2.log" 2>&1 || return 1
	# the table count is cut in the copy before it goes live; a line longer than the exchange buffer is not exchanged
	body "$1/t32/tx_isp_t32_lscct.c" 'void t32_lsc_drv_attach(' | awk '/cp\[116\] = T32_LSC_NTABLES;/ && p ~ /cp\[116\] > T32_LSC_NTABLES/ {c = NR} {p = $0}
		/lc.sec = cp;/ {exit !(c && c < NR)}' || return 1
	body "$1/t32/tx_isp_t32_lscct.c" 'int t32_lsc_drv_hvflip(' | grep -q 'lc.s.cols <= T32_LSC_LINE_BYTES / 4' || return 1
	grep -q '^	if (t32_lsc_grid(p, s, width, height))$' "$1/t32/tx_isp_t32_lsc.h" && grep -q '^	t32_lsc_grid(p, &ctx->s,' "$1/t32/tx_isp_t32_lsc.h" || return 1
	# a failed AF init is freed at once, a T33 AE without statistics buffers is reported
	body "$1/t32/tx_isp_t32_afgsm.c" 'void t32_afgsm_attach_af(' | awk '/AF init: no memory/ {e = 1} e && /t32_af_deinit\(&g->af, 0\);/ {f = 1} e && /return;/ {exit !f}' || return 1
	body "$1/t32/tx_isp_t32_hw.c" 'static noinline_for_stack void t33_tisp_init_ae(' | tr -d '\n\t' | grep -q 'if (!t33_ae_stat_pages || !t33_ae_hist_pages ||    t33_aec_attach(.*isp_printf(1, "tx-isp-t33: per-frame AE not started.n");else' || return 1
	for f in "tx_isp_t32_tisp.c|int t32_pf_gamma_api_set(" "tx_isp_t32_hw.c|int t33_tisp_s_gamma("; do
		body "$1/t32/${f%|*}" "${f#*|}" | awk '/^\t+if \(/ {i = 1} /plus_fix\(/ {if (!i) exit 1; f = 1} f && /^\t+else$/ {e = 1} e && /plus_resume\(/ {ok = 1} END {exit !ok}' || return 1
	done
}
run "$D" ok || { echo "$N: FAIL"; head -6 "$T/ok.log" "$T/ok.err" 2>/dev/null; exit 1; }
n=0
mut() { # <name> <file> <sed>
	n=$((n + 1)); rm -rf "$T/d"; mkdir "$T/d"; cp -r "$D/t32" "$D/common" "$D/include" "$T/d/"
	sed -i "$3" "$T/d/$2"
	cmp -s "$D/$2" "$T/d/$2" && { echo "$N: mutant $1 did not apply"; exit 1; }
	run "$T/d" "m$n"; r=$?
	[ $r = 1 ] || { echo "$N: mutant $1 survived or does not build (rc $r)"; exit 1; }
}
mut stale-size t32/tx_isp_t32_defogcw.h '/vsize\[ch\] = 0;/d'
mut stat-null t32/tx_isp_t32_api_stat.h '/^	if (!scratch)$/{N;d}'
mut no-fallback t32/tx_isp_t32_lsc.h 's/\[67\] = 80;/[67] = p[67];/'
mut zero-cell t32/tx_isp_t32_lsc.h 's/^	if (p\[66\] && p\[67\])	/	if (1)	/'
mut always-80 t32/tx_isp_t32_lsc.h '/^static inline int t32_lsc_grid/,/^}/s/^	if (!t32_lsc_geometry.*/	if (0)/'
mut tables t32/tx_isp_t32_lscct.c '/cp\[116\] = T32_LSC_NTABLES;/d'
mut line t32/tx_isp_t32_lscct.c 's/ && lc.s.cols <= T32_LSC_LINE_BYTES \/ 4//'
mut no-resume common/tx_isp_gamma_plus.h '/plus_resume(/,/^}/s/fixed = 0/fixed = 1/'
mut gamma-t32 t32/tx_isp_t32_tisp.c '/plus_resume(/d'
mut gamma-t33 t32/tx_isp_t32_hw.c '/plus_resume(/d'
mut af-leak t32/tx_isp_t32_afgsm.c '/^void t32_afgsm_attach_af/,/^}/{/t32_af_deinit/d}'
mut ae-silent t32/tx_isp_t32_hw.c 's/^	if (!t33_ae_stat_pages || !t33_ae_hist_pages ||$/	if (t33_ae_stat_pages \&\& t33_ae_hist_pages \&\&/'
echo "$N: PASS ($n mutants killed)"
