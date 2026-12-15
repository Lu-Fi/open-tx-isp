#!/bin/sh
# check_t33_review_1474.sh [driver]   (Lu-Fi/openimp#1474 #1475 #1476 #1477, T32 / T33 review 2026-12-15)
# Source guard for the T33 review fixes:
#  - #1475: t32_hw_exit ends the AE / AWB / defog / LCE works before iounmap(isp_base) and kfree(tisp_w)
#    (vendor lib_tisp_deinit 0x262b4 deinits ae / awb / defog / lce before tisp_top_deinit);
#  - #1476: the T33 AWB event work allocates nothing per frame (vendor tisp_awb_process 0x3b0d4);
#  - #1474 (REVIEW item 12 guard): the per-frame LCE irq 8 / LCE work / AE work take no KSEG1 alias of their
#    curve / statistics buffers; the irq 8 curve copy is written back before list 16 runs (vendor 0x60280);
#    the default curve is written back after init; tisp_reg_write_t33 does not read the list length l[0];
#  - #1488: the T33 AWB run state is kmalloc memory like the vendor (tisp_awb_init 0x38ef0 private_kmalloc(0x1345c)),
#    vzalloc only as the fallback, freed by its kind;
#  - #1486: t33_gr_commit compares only the fetched words (0 .. the longer list length) with the interrupts off;
#  - #1477: the defog work (event 3) is queued on the ISP event queue, not on system_wq (vendor tisp_event_push 0x6d01c);
# Without an argument it also checks itself: every mutation of a copy of the sources must be reported.
d=${1:-$(dirname "$0")/../driver}
[ -f "$d/t32/tx_isp_t32_hw.c" ] || { echo "usage: $0 [driver]" >&2; exit 2; }
fbody() { awk -v F="$2" '$0 ~ "^[a-z].*[ *]" F "\\(.*\\)$" {p=1} p {print} p && /^}/ {exit}' "$1"; }
# line of the first match of $2 (fixed string) in stdin, 0 if none
first() { grep -nF -m1 "$1" | cut -d: -f1 | grep . || echo 0; }
run() {		# run <driver dir>: prints the findings, returns their number
	D=$1; n=0
	# #1475: teardown order in t32_hw_exit
	B=$(fbody "$D/t32/tx_isp_t32_hw.c" t32_hw_exit)
	um=$(echo "$B" | first 'iounmap(isp_base);'); kf=$(echo "$B" | first 'kfree(tisp_w);')
	[ "$um" -gt 0 ] && [ "$kf" -gt 0 ] || { echo "check_t33_review: t32_hw_exit without iounmap(isp_base) / kfree(tisp_w)"; n=$((n + 1)); }
	for s in 't33_awbc_detach();' 't33_aec_detach();' 't33_dpf_stop();' 't33_lcepf_stop();'; do
		l=$(echo "$B" | first "$s")
		{ [ "$l" -gt 0 ] && [ "$l" -lt "$um" ] && [ "$l" -lt "$kf" ]; } ||
			{ echo "check_t33_review: #1475 $s not before the unmap / kfree in t32_hw_exit"; n=$((n + 1)); }
	done
	# #1476: no allocation in the per-frame AWB work
	fbody "$D/t33/tx_isp_t33_awbc.c" awbc_work_fn | grep -qE 'k[mz]alloc|vz?alloc|kfree|GFP_' &&
		{ echo "check_t33_review: #1476 awbc_work_fn allocates per frame"; n=$((n + 1)); }
	fbody "$D/t33/tx_isp_t33_awbc.c" awbc_work_fn | grep -q 'mutex_lock(&awbc_lock);' ||
		{ echo "check_t33_review: #1476 awbc_work_fn not found / without awbc_lock"; n=$((n + 1)); }
	# #1474: no KSEG1 alias in the per-frame LCE / AE paths (the list pages are a separate item)
	for fx in t32/tx_isp_t32_hw.c:t33_lcepf_isr8 t32/tx_isp_t32_hw.c:t33_lcepf_work t33/tx_isp_t33_aec.c:aec_work_fn; do
		fbody "$D/${fx%%:*}" "${fx#*:}" | grep -q 'CKSEG1ADDR' && { echo "check_t33_review: #1474 ${fx#*:} uses a KSEG1 alias per frame"; n=$((n + 1)); }
	done
	fbody "$D/t32/tx_isp_t32_hw.c" t33_lcepf_isr8 | grep -q 't33_lcepf_wback((void \*)t33_lce_curve_pages, T33_LCE_CURVE_HALF);' ||
		{ echo "check_t33_review: #1474 irq 8 curve copy not written back"; n=$((n + 1)); }
	grep -A1 't33_lce_curve_default((u8 \*)t33_lce_curve_pages);' "$D/t32/tx_isp_t32_hw.c" | grep -q 't33_lcepf_wbinv(t33_lce_curve_pages, T33_LCE_CURVE_BYTES);' ||
		{ echo "check_t33_review: #1474 default curve not written back after init"; n=$((n + 1)); }
	grep -q 'CKSEG1ADDR.*t33_lce_curve_pages' "$D/t32/tx_isp_t32_hw.c" && { echo "check_t33_review: #1474 curve buffer through KSEG1 (aliases mixed)"; n=$((n + 1)); }
	fbody "$D/t32/tx_isp_t33_bst.h" tisp_reg_write_t33 | grep -q 'l\[0\]' && { echo "check_t33_review: #1474 tisp_reg_write_t33 reads l[0] uncached"; n=$((n + 1)); }
	fbody "$D/t33/tx_isp_t33_aec.c" aec_buf_cached | grep -q 'CKSEG0ADDR' || { echo "check_t33_review: #1474 aec_buf_cached not cached"; n=$((n + 1)); }
	# #1488: AWB run state kzalloc first, freed by kind
	fbody "$D/t33/tx_isp_t33_awbc.c" awbi_kmalloc | grep -q 'ai.a.st = kzalloc(n, GFP_KERNEL | __GFP_NOWARN);' ||
		{ echo "check_t33_review: #1488 AWB run state not kmalloc"; n=$((n + 1)); }
	fbody "$D/t33/tx_isp_t33_awbc.c" awbc_free | grep -q 'if (is_vmalloc_addr(ai.a.st))' ||
		{ echo "check_t33_review: #1488 AWB run state not freed by kind"; n=$((n + 1)); }
	# #1486: bounded irq-off compare in t33_gr_commit
	B=$(fbody "$D/t32/tx_isp_t32_hw.c" t33_gr_commit)
	echo "$B" | grep -q 'n = max_t(u32, buf\[0\], t33_gr_tmp\[0\]) + 1;' && echo "$B" | grep -q 'for (i = 0; i < n; i++)' &&
		! echo "$B" | grep -q 'for (i = 0; i < T33_SLOT_WORDS; i++)' ||
		{ echo "check_t33_review: #1486 t33_gr_commit compares the whole page with the interrupts off"; n=$((n + 1)); }
	# #1477: defog event work on the event queue
	fbody "$D/t32/tx_isp_t32_hw.c" t33_dpf_isr | grep -q 't33_evq_queue(&t33_dpf_work);' ||
		{ echo "check_t33_review: #1477 t33_dpf_work not on the event queue"; n=$((n + 1)); }
	grep -qE '(schedule_work|queue_work\(system_wq,) *\(?&t33_dpf_work' "$D/t32/tx_isp_t32_hw.c" &&
		{ echo "check_t33_review: #1477 t33_dpf_work on system_wq"; n=$((n + 1)); }
	return $n
}
run "$d"; fail=$?
if [ -z "$1" ]; then
	T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; m=0; miss=0
	while IFS='|' read -r f e; do
		[ -n "$f" ] || continue
		m=$((m + 1)); rm -rf "$T/d"; mkdir -p "$T/d"
		cp -r "$d/t32" "$d/t33" "$T/d/"
		sed -i "$e" "$T/d/$f"
		cmp -s "$d/$f" "$T/d/$f" && { echo "check_t33_review: mutation $m did not apply: $e"; miss=$((miss + 1)); continue; }
		run "$T/d" > /dev/null && { echo "check_t33_review: mutation $m NOT detected: $e"; miss=$((miss + 1)); }
	done <<'MUT'
t32/tx_isp_t32_hw.c|/#1475: AE/,/^	t33_lcepf_stop();$/d
t32/tx_isp_t32_hw.c|/#1475: AE/,/^	t33_lcepf_stop();$/{/^	t33_lcepf_stop();$/d}
t32/tx_isp_t32_hw.c|/#1475: AE/,/^	t33_lcepf_stop();$/{/^	t33_dpf_stop();$/d}
t32/tx_isp_t32_hw.c|/#1475: AE/,/^	t33_lcepf_stop();$/{/^	t33_awbc_detach();$/d}
t32/tx_isp_t32_hw.c|/#1475: AE/,/^	t33_lcepf_stop();$/{/^	t33_aec_detach();$/d}
t32/tx_isp_t32_hw.c|s/^	t33_vic_hold = 0;$/&\n	iounmap(isp_base);/
t33/tx_isp_t33_awbc.c|s/^	struct t33_awb_out \*o = &awbc_out;$/	struct t33_awb_out *o = kmalloc(sizeof(*o), GFP_KERNEL);/
t33/tx_isp_t33_awbc.c|s/^	struct t33_awb_out \*o = &awbc_out;$/&\n	void *x = vzalloc(16);/
t32/tx_isp_t32_hw.c|s/(u8 \*)t33_lce_curve_pages,$/(u8 *)CKSEG1ADDR(virt_to_phys((void *)t33_lce_curve_pages)),/
t32/tx_isp_t32_hw.c|/^		t33_lcepf_wback((void \*)t33_lce_curve_pages, T33_LCE_CURVE_HALF);/d
t32/tx_isp_t32_hw.c|s/(u32 \*)(t33_lce_curve_pages + T33_LCE_CURVE_HALF)))/(u32 *)CKSEG1ADDR(virt_to_phys((void *)t33_lce_curve_pages) + T33_LCE_CURVE_HALF)))/
t32/tx_isp_t32_hw.c|s/(u32 \*)(t33_lce_curve_pages + T33_LCE_CURVE_HALF),	\/\* cached, #1474 \*\//(u32 *)CKSEG1ADDR(virt_to_phys((void *)t33_lce_curve_pages) + T33_LCE_CURVE_HALF),/
t32/tx_isp_t32_hw.c|/^			t33_lcepf_wbinv(t33_lce_curve_pages, T33_LCE_CURVE_BYTES);$/d
t32/tx_isp_t33_bst.h|s/if (reg == 0x3fff || reg + 1 >= T33_SLOT_WORDS)/if (reg == 0x3fff || reg + 1 > l[0] || reg + 1 >= T33_SLOT_WORDS)/
t33/tx_isp_t33_aec.c|s/aec_buf_cached(hbufs + front.hidx \* T33_AE_HBUF_BYTES, T33_AE_HBUF_BYTES));/(const u8 *)CKSEG1ADDR(CPHYSADDR((unsigned long)(hbufs + front.hidx * T33_AE_HBUF_BYTES))));/
t32/tx_isp_t32_hw.c|s/t33_evq_queue(&t33_dpf_work);/schedule_work(\&t33_dpf_work);/
t33/tx_isp_t33_awbc.c|s/ai.a.st = kzalloc(n, GFP_KERNEL | __GFP_NOWARN);/ai.a.st = vzalloc(n);/
t33/tx_isp_t33_awbc.c|s/if (is_vmalloc_addr(ai.a.st))/if (1)/
t32/tx_isp_t32_hw.c|s/^	for (i = 0; i < n; i++)$/	for (i = 0; i < T33_SLOT_WORDS; i++)/
t32/tx_isp_t32_hw.c|s/n = max_t(u32, buf\[0\], t33_gr_tmp\[0\]) + 1;/n = T33_SLOT_WORDS;/
MUT
	echo "check_t33_review: $((m - miss))/$m mutations detected"
	[ $miss = 0 ] || fail=1
fi
[ $fail = 0 ] && echo "check_t33_review: OK"
exit $fail
