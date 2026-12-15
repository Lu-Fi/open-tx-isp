#!/bin/sh
# check_t33_listcache_1492.sh [driver]   (Lu-Fi/openimp#1492, T32 / T33 register-list pages)
# The list pages are written through the cache (vendor tisp_reg_write_t33 0x1ae70: kmalloc memory, plain sw) and
# written back once per start (vendor tisp_rcfg_module_cfg_trig 0x1af8c / 0x1afb0: private_dma_cache_sync):
#  - no list page access through a KSEG1 alias (t33_mod_page);
#  - t33_rc_sync really writes back (the vendor-port cfg_trig syncs the list through it);
#  - every direct list start (frame end dirty mask, AWB, stream-on write all, DG, generic trig, bst cfg_trig)
#    writes back the list first.
# Without an argument it mutates copies of the sources: every mutation must be reported.
d=${1:-$(dirname "$0")/../driver}
f=$d/t32/tx_isp_t32_hw.c
[ -f "$f" ] || { echo "usage: $0 [driver]" >&2; exit 2; }
fbody() { awk -v F="$2" '$0 ~ "^[a-z].*[ *]" F "\\(.*\\)$" {p=1} p {print} p && /^}/ {exit}' "$1"; }
run() {
	D=$1; n=0; F=$D/t32/tx_isp_t32_hw.c
	grep -n 'CKSEG1ADDR.*t33_mod_page' "$D"/t32/*.c "$D"/t32/*.h | grep -v 'memcmp' | grep . && { echo "check_t33_listcache: a list page is accessed through KSEG1"; n=$((n + 1)); }
	fbody "$F" t33_rc_sync | grep -q 't33_lcepf_wback(p, n);' || { echo "check_t33_listcache: t33_rc_sync does not write back"; n=$((n + 1)); }
	fbody "$F" t33_list_wb | grep -q 'dma_cache_sync(NULL, (void \*)t33_mod_page\[id\], len, DMA_TO_DEVICE);' || { echo "check_t33_listcache: t33_list_wb does not write back"; n=$((n + 1)); }
	grep -q 't33_list_wb(t33_mod_dirty, 0);' "$F" || { echo "check_t33_listcache: frame-end dirty start without write-back"; n=$((n + 1)); }
	grep -q 't33_list_wb(1U << T33_MOD_AWB, 0);' "$F" || { echo "check_t33_listcache: AWB start without write-back"; n=$((n + 1)); }
	for fn in t33_rcfg_write_all t33_rcfg_trig_list t33_dg_list_set; do
		fbody "$F" $fn | grep -q 't33_list_wb(' || { echo "check_t33_listcache: $fn starts a list without write-back"; n=$((n + 1)); }
	done
	fbody "$D/t32/tx_isp_t33_bst.h" tisp_rcfg_module_cfg_trig | grep -q 't33_list_wb(' || { echo "check_t33_listcache: bst cfg_trig without write-back"; n=$((n + 1)); }
	return $n
}
run "$d"; r=$?
[ "$r" -eq 0 ] && echo "check_t33_listcache: OK"
if [ -z "$1" ]; then
	M=$(mktemp -d); k=0; bad=0
	mut() { # mut <file> <sed expr>
		rm -rf $M/d; cp -r "$d" $M/d; sed -i "$2" $M/d/$1; k=$((k + 1))
		cmp -s "$d/$1" $M/d/$1 && { echo "mutation $k did not change the source"; bad=1; return; }
		(run $M/d) > $M/o 2>&1 && { echo "mutation $k NOT detected: $2"; bad=1; }
	}
	mut t32/tx_isp_t32_hw.c 's|return (u32 \*)t33_mod_page\[id\];\t/\* cached|return (u32 *)CKSEG1ADDR(virt_to_phys((void *)t33_mod_page[id]));\t/* cached|'
	mut t32/tx_isp_t33_bst.h 's|l = (const u32 \*)t33_mod_page\[mod\];|l = (const u32 *)CKSEG1ADDR(virt_to_phys((void *)t33_mod_page[mod]));|'
	mut t32/tx_isp_t32_hw.c 's|t33_lcepf_wback(p, n);|(void)p;|'
	mut t32/tx_isp_t32_hw.c 's|dma_cache_sync(NULL, (void \*)t33_mod_page\[id\], len, DMA_TO_DEVICE);|(void)len;|'
	mut t32/tx_isp_t32_hw.c 's|t33_list_wb(t33_mod_dirty, 0);||'
	mut t32/tx_isp_t32_hw.c 's|t33_list_wb(1U << T33_MOD_AWB, 0);||'
	mut t32/tx_isp_t32_hw.c '/^static void t33_rcfg_write_all/,/^}/ s|t33_list_wb(lo, hi);||'
	mut t32/tx_isp_t32_hw.c '/^static void t33_rcfg_trig_list/,/^}/ s|t33_list_wb(|(void)(|'
	mut t32/tx_isp_t32_hw.c '/^void t33_dg_list_set/,/^}/ s|t33_list_wb(|(void)(|'
	mut t32/tx_isp_t33_bst.h '/^int tisp_rcfg_module_cfg_trig/,/^}/ s|t33_list_wb(|(void)(|'
	rm -rf $M
	[ $bad -eq 0 ] && echo "check_t33_listcache: $k mutations all detected" || r=1
fi
exit $r
