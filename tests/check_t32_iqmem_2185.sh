#!/bin/sh
# check_t32_iqmem_2185.sh [driver dir]   (Lu-Fi/openimp #2185)
# T32: the TMO init gets every buffer it asks for or does not run; each reader of awb_diag_ring has its own copy; the write
# lists of all blocks fit.  T33: the LSC CT tables are the block's own copy, the day / night observer leaves the weighted
# AWB sums in place, the AWB list waits for its running DMA.  Real functions on the host; every mutant must fail.
D=${1:-$(dirname "$0")/../driver}/t32; N=t32_iqmem_2185
CC=${CC:-cc}; HOST=$(dirname "$0")/t32_iqmem_2185_host.c; FILES="tmo.c tmo.h awb_plus.c dn_vis.h tisp.c ctup.c hw.c"
[ -f "$D/tx_isp_t32_tmo.c" ] || { echo "usage: $0 [driver dir]" >&2; exit 2; }
T=$(mktemp -d) || exit 1
trap 'rm -rf "$T"' EXIT
body() { awk -v s="$2" 'index($0, s) == 1 && !/;$/ {on = 1} on {print} on && /^}/ {exit}' "$1"; }
run() { # <dir> <tag>; rc 2 = does not build
	{ awk '/^static struct tmo_buf/ {on = 1} on && /^static void \*drv_vm/ {exit} on {print}' "$1/tx_isp_t32_tmo.c"
	echo 'static u8 *t33_lsc_own; static const u8 *t33_lsc_tab;'
	for f in 'static const u8 *t33_lsc_tab_own(' 'static void t33_lsc_tab_free('; do body "$1/tx_isp_t33_bst.h" "$f"; done
	body "$1/tx_isp_t32_dn_vis.h" 'static inline void t33_awb_dn_vis_fill('; body "$1/tx_isp_t32_dn_vis.h" 'static inline void t33_awb_dn_vis('; } >"$T/bodies.h"
	# the sizes the vendor init asks for
	awk '/^static inline void t32_tmo_malloc_cfg\(/ || /^static inline void t32_tmo_fbf_malloc_cfg\(/ || /^static inline void t32_tmo_init\(/ {on = 1}
		on && !/#define/ {while (match($0, /(VM\(|vmalloc\(cb, |kmalloc\((e->)?cb, )[0-9a-fx]+/)) {
			c = substr($0, RSTART, RLENGTH); $0 = substr($0, RSTART + RLENGTH); v = c !~ /^kmalloc/; sub(/.*[(, ]/, "", c); print "{ " c ", " v " },"}}
		/^}/ {on = 0}' "$1/tx_isp_t32_tmo.h" >"$T/sizes.h"
	$CC -O1 -w -I"$T" "$HOST" -o "$T/$2" 2>"$T/$2.err" || return 2
	sh -c 'timeout 10 "$0"' "$T/$2" >"$T/$2.log" 2>&1 || return 1
	# the callers
	body "$1/tx_isp_t32_tmo.c" 'void t32_tmo_attach(' | awk '/if \(!tmo_pre_alloc\(\)\) \{/ {a = NR} /return;/ && a && !r && NR > a {r = NR} /t32_tmob_init\(/ {i = NR}
		/tmo_pre_free\(\);/ {f = NR} END {exit !(a && r && a < r && r < i && i < f)}' || return 1
	body "$1/tx_isp_t32_awb_plus.c" 'static int t32_awb_diag_get(' | awk '/kmalloc\(sizeof\(t32_awb_diag_ring\)/ {a = 1} /static struct/ {b = 1} /kfree\(cp\);/ {f = 1} END {exit !(a && !b && f)}' || return 1
	body "$1/tx_isp_t33_bst.h" 'static void t33_lsc_attach(' | awk '/tab = t33_lsc_tab_own\(/ {a = NR} /t33_lsc_tab = tab;/ {b = NR} /local_irq_restore/ {c = NR} /vfree\(old\);/ {d = NR} END {exit !(a && a < b && b < c && c < d)}' || return 1
	awk '/tab = t33_lsc_tab_own\(tab, sec\[0x94\]/ {a = NR} a && !b && /t33_lsc_tab = tab;/ {b = NR} b && !c && /local_irq_restore/ {c = NR} c && !d && /vfree\(old\);/ {d = NR}
		/^	t33_lsc_tab_free\(\);/ {e = 1} END {exit !(a && b && c && d && d - a < 16 && e)}' "$1/tx_isp_t32_hw.c" || return 1
	grep -q '^		if (t33_awb_refresh && !tisp_rcfg_get_dma_state(T33_MOD_AWB)) {' "$1/tx_isp_t32_hw.c" || return 1
	for m in GAMMA_MAX DMSC_MAX DPC_MAX GIB_MAX YSP_MAX RDNS_MAX CDNS YDNS SDNS MDNS_MAX SHARP_MAX; do
		grep -q "T32_${m}_WRITES > T32_PF_MAX_WRITES" "$1/tx_isp_t32_tisp.c" || return 1
	done
	for m in CLM CCM BCSH; do grep -q "T32_${m}_MAX_WRITES > T32_CTUP_MAX_WRITES" "$1/tx_isp_t32_ctup.c" || return 1; done
}
run "$D" ok || { echo "$N: FAIL"; head -6 "$T/ok.log" "$T/ok.err" 2>/dev/null; exit 1; }
n=0
mut() { # <name> <file> <sed>
	n=$((n + 1)); rm -rf "$T/d"; mkdir "$T/d"
	for f in $FILES; do cp "$D/tx_isp_t32_$f" "$T/d/"; done
	cp "$D/tx_isp_t33_bst.h" "$T/d/"; sed -i "$3" "$T/d/$2"
	cmp -s "$D/$2" "$T/d/$2" && { echo "$N: mutant $1 did not apply"; exit 1; }
	run "$T/d" "m$n"; r=$?
	[ $r = 1 ] || { echo "$N: mutant $1 survived or does not build (rc $r)"; exit 1; }
}
mut tmo-size tx_isp_t32_tmo.c 's/{ 0x8530, true }/{ 0x8000, true }/'
mut tmo-leak tx_isp_t32_tmo.c '/^static bool tmo_pre_alloc/,/^}/s/^			tmo_pre_free();//'
mut tmo-unchecked tx_isp_t32_tmo.c '/^static bool tmo_pre_alloc/,/^}/s/^			return false;/			break;/'
mut tmo-twice tx_isp_t32_tmo.c '/^static void \*tmo_pre_take/,/^}/s/^			tmo_pre\[i\].p = NULL;//'
mut tmo-go-on tx_isp_t32_tmo.c '/^	if (!tmo_pre_alloc()) {/,/^	}/s/^		return;//'
mut diag-shared tx_isp_t32_awb_plus.c 's/^	struct t32_awb_diagrec \*cp = kmalloc.*/	static struct t32_awb_diagrec cp[T32_AWB_DIAG_N];/'
mut diag-leak tx_isp_t32_awb_plus.c '/^	kfree(cp);/d'
mut lsc-shared tx_isp_t33_bst.h '/^static const u8 \*t33_lsc_tab_own/,/^}/s/return p ? .*/return tab;/'
mut lsc-attach tx_isp_t33_bst.h 's/^		tab = t33_lsc_tab_own(.*/		;/'
mut lsc-switch tx_isp_t32_hw.c 's/^			tab = t33_lsc_tab_own(.*//'
mut lsc-exit tx_isp_t33_bst.h '/^static void t33_lsc_tab_free/,/^}/s/^	vfree(t33_lsc_own);//'
mut zones tx_isp_t32_dn_vis.h 's/^	if (sel == 2)	.*/	if (0)/'
mut zones-sel tx_isp_t32_dn_vis.h '/^static inline void t33_awb_dn_vis_fill/,/^}/s/if (sel == 2)/if (sel == 1)/'
mut awb-busy tx_isp_t32_hw.c 's/ && !tisp_rcfg_get_dma_state(T33_MOD_AWB)//'
mut list-size tx_isp_t32_tisp.c 's/T32_DPC_MAX_WRITES > T32_PF_MAX_WRITES/0/'
echo "$N: PASS ($n mutants killed)"
