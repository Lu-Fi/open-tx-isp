#!/bin/sh
# check_t33_review_1512.sh [driver]   (Lu-Fi/openimp#1512 ..., T32 / T33 review 2026-12-18)
# Source guard for the T33 review fixes of 2026-12-18:
#  - #1512: t32_hw_stream_off (T33) ends the defog / LCE / AF works after the interrupt enables are 0, like the
#    AE / AWB detach (vendor lib_tisp_deinit 0x262b4: defog, af, lce deinit before tisp_top_deinit), so no work
#    of the last frame reads an ISP register after the last close gated the clock;
#  - #1513: the MSCA address-FIFO drain in the hard interrupt (t32_fs_done_irq) is bounded by T32_FS_POP_MAX
#    = T32_FS_MAX_BUFS + 1 pops in both the IVDC and the buffer branch (vendor ispcore_channel_framedone_process
#    reads one entry per done); a cut drain is counted;
# Without an argument it also checks itself: every mutation of a copy of the sources must be reported.
d=${1:-$(dirname "$0")/../driver}
[ -f "$d/t32/tx_isp_t32_hw.c" ] || { echo "usage: $0 [driver]" >&2; exit 2; }
fbody() { awk -v F="$2" '$0 ~ "^[a-z].*[ *]" F "\\(.*\\)$" {p=1} p {print} p && /^}/ {exit}' "$1"; }
# line of the first match of $2 (fixed string) in stdin, 0 if none
first() { grep -nF -m1 "$1" | cut -d: -f1 | grep . || echo 0; }
run() {		# run <driver dir>: prints the findings, returns their number
	D=$1; n=0
	# #1512: works stopped in t32_hw_stream_off, after the last interrupt enable write
	B=$(fbody "$D/t32/tx_isp_t32_hw.c" t32_hw_stream_off)
	en=$(echo "$B" | first 'isp_wr(T32_INT4_EN, 0);')
	[ "$en" -gt 0 ] || { echo "check_t33_review_1512: t32_hw_stream_off without the INT4 enable write"; n=$((n + 1)); }
	for s in 't33_dpf_stop();' 't33_lcepf_stop();' 'cancel_work_sync(&t33_af_w);'; do
		l=$(echo "$B" | first "$s")
		{ [ "$l" -gt 0 ] && [ "$l" -gt "$en" ]; } ||
			{ echo "check_t33_review_1512: #1512 $s not in t32_hw_stream_off after the interrupt enables"; n=$((n + 1)); }
	done
	l=$(echo "$B" | first 't33_lcepf_stop();'); a=$(echo "$B" | first 'cancel_work_sync(&t33_af_w);')
	[ "$l" -gt 0 ] && [ "$a" -gt "$l" ] ||
		{ echo "check_t33_review_1512: #1512 AF work cancelled before the interrupt is synchronised"; n=$((n + 1)); }
	fbody "$D/t32/tx_isp_t32_hw.c" t33_lcepf_stop | grep -q 'synchronize_irq(isp_irq);' ||
		{ echo "check_t33_review_1512: #1512 t33_lcepf_stop without synchronize_irq"; n=$((n + 1)); }
	# #1513: bounded drain
	B=$(fbody "$D/t32/tx_isp_t32_fs.c" t32_fs_done_irq)
	echo "$B" | grep -q 'while (!t32_hw_msca_pop_done' &&
		{ echo "check_t33_review_1512: #1513 unbounded MSCA drain in t32_fs_done_irq"; n=$((n + 1)); }
	[ "$(echo "$B" | grep -cF 'for (n = 0; n < T32_FS_POP_MAX && !t32_hw_msca_pop_done(c, &y, &uv); n++)')" = 2 ] ||
		{ echo "check_t33_review_1512: #1513 drain not bounded in both branches"; n=$((n + 1)); }
	[ "$(echo "$B" | grep -cF 'if (n == T32_FS_POP_MAX)')" = 2 ] ||
		{ echo "check_t33_review_1512: #1513 cut drain not counted"; n=$((n + 1)); }
	grep -q '^#define T32_FS_POP_MAX	(T32_FS_MAX_BUFS + 1)$' "$D/t32/tx_isp_t32_fs.c" ||
		{ echo "check_t33_review_1512: #1513 T32_FS_POP_MAX not MAX_BUFS + 1"; n=$((n + 1)); }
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
		cmp -s "$d/$f" "$T/d/$f" && { echo "check_t33_review_1512: mutation $m did not apply: $e"; miss=$((miss + 1)); continue; }
		run "$T/d" > /dev/null && { echo "check_t33_review_1512: mutation $m NOT detected: $e"; miss=$((miss + 1)); }
	done <<'MUT'
t32/tx_isp_t32_hw.c|/openimp #1512: the defog/,/^	cancel_work_sync(&t33_af_w);$/{/^	t33_dpf_stop();$/d}
t32/tx_isp_t32_hw.c|/openimp #1512: the defog/,/^	cancel_work_sync(&t33_af_w);$/{/^	t33_lcepf_stop();/d}
t32/tx_isp_t32_hw.c|/openimp #1512: the defog/,/^	cancel_work_sync(&t33_af_w);$/{/^	cancel_work_sync(&t33_af_w);$/d}
t32/tx_isp_t32_hw.c|/^	t32_vic_wr(0, T32_VIC_CTRL, 4);		\/\* stop + reset \*\/$/i\	cancel_work_sync(\&t33_af_w);
t32/tx_isp_t32_hw.c|/^static void t33_lcepf_stop(void)$/,/^}$/{/synchronize_irq(isp_irq);/d}
t32/tx_isp_t32_fs.c|0,/for (n = 0; n < T32_FS_POP_MAX \&\& !t32_hw_msca_pop_done(c, \&y, \&uv); n++)$/s//while (!t32_hw_msca_pop_done(c, \&y, \&uv))/
t32/tx_isp_t32_fs.c|s/for (n = 0; n < T32_FS_POP_MAX \&\& !t32_hw_msca_pop_done(c, \&y, \&uv); n++) {/while (!t32_hw_msca_pop_done(c, \&y, \&uv)) {/
t32/tx_isp_t32_fs.c|s/^#define T32_FS_POP_MAX	(T32_FS_MAX_BUFS + 1)$/#define T32_FS_POP_MAX	0x7fffffff/
t32/tx_isp_t32_fs.c|0,/^			if (n == T32_FS_POP_MAX)$/{/^			if (n == T32_FS_POP_MAX)$/,+1d}
MUT
	echo "check_t33_review_1512: $((m - miss))/$m mutations detected"
	[ $miss = 0 ] || fail=1
fi
[ $fail = 0 ] && echo "check_t33_review_1512: OK"
exit $fail
