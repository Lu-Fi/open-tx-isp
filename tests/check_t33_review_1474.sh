#!/bin/sh
# check_t33_review_1474.sh [driver]   (Lu-Fi/openimp#1474 #1475 #1476 #1477, T32 / T33 review 2026-12-15)
# Source guard for the T33 review fixes:
#  - #1475: t32_hw_exit ends the AE / AWB / defog / LCE works before iounmap(isp_base) and kfree(tisp_w)
#    (vendor lib_tisp_deinit 0x262b4 deinits ae / awb / defog / lce before tisp_top_deinit);
#  - #1476: the T33 AWB event work allocates nothing per frame (vendor tisp_awb_process 0x3b0d4);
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
MUT
	echo "check_t33_review: $((m - miss))/$m mutations detected"
	[ $miss = 0 ] || fail=1
fi
[ $fail = 0 ] && echo "check_t33_review: OK"
exit $fail
