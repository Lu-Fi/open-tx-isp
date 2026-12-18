#!/bin/sh
# check_delift_1518_1519.sh [driver]   (Lu-Fi/openimp#1518, #1519)
#  - #1518 T40: private_schedule_hrtimeout forwards (expires, mode) like the vendor tail call (ko 0xad8), and
#    isp_main_pre_frame_dequeue builds the ktime as ms / 1000, (ms % 1000) * 1000000 into an 8-byte local
#    and sleeps on it with mode 1 (vendor 0x75fdc); the old wrapper called schedule_hrtimeout(NULL, 0);
#  - #1519 T23: mbus_to_bayer_write is the vendor switch (jump table at .rodata 0x1924): 20 codes from 12289,
#    system_reg_write(8, pattern), no call through a word of the format string.
# Without an argument it also checks itself: every mutation of a copy of the sources must be reported.
d=${1:-$(dirname "$0")/../driver}
[ -f "$d/t40/tx_isp_t40_recovered.c" ] || { echo "usage: $0 [driver]" >&2; exit 2; }
fbody() { awk -v F="$2" '$0 ~ "^[a-z].*[ *]" F "\\(.*\\)$" {p=1} p {print} p && /^}/ {exit}' "$1"; }
run() {
	D=$1; n=0
	W=$(fbody "$D/t40/tx_isp_t40_recovered.c" private_schedule_hrtimeout)
	echo "$W" | grep -q 'private_schedule_hrtimeout(ktime_t \*expires, int mode)' &&
		echo "$W" | grep -q 'schedule_hrtimeout(expires, (const enum hrtimer_mode)mode)' ||
		{ echo "check_delift_1518: wrapper does not forward expires and mode"; n=$((n + 1)); }
	B=$(fbody "$D/t40/tx_isp_t40_recovered.c" isp_main_pre_frame_dequeue)
	for s in 'private_ktime_set(timeout, ms / 1000, (ms % 1000) * 1000000)' 'int32_t timeout[2]' \
		'private_schedule_hrtimeout((ktime_t *)timeout, 1)'; do
		echo "$B" | grep -qF "$s" || { echo "check_delift_1518: isp_main_pre_frame_dequeue lacks: $s"; n=$((n + 1)); }
	done
	M=$(fbody "$D/t23/tx_isp_t23_core.c" mbus_to_bayer_write)
	echo "$M" | grep -qF '1, 2, 1, 1, 1, 1, 1, 1, 2, 2,' && echo "$M" | grep -qF '1, 3, 0, 3, 0, 3, 2, 0, 3, 0,' &&
		echo "$M" | grep -qF 'system_reg_write(8, pattern[ctx - 12289]);' && echo "$M" | grep -qF 'ctx - 12289 >= 20' ||
		{ echo "check_delift_1519: mbus_to_bayer_write is not the vendor switch"; n=$((n + 1)); }
	echo "$M" | grep -q 'jump_table' && { echo "check_delift_1519: jump_table lift is back"; n=$((n + 1)); }
	return $n
}
run "$d"; r=$?
[ $r -eq 0 ] && echo "check_delift_1518_1519: OK" || { echo "check_delift_1518_1519: $r finding(s)"; exit 1; }
[ -n "$1" ] && exit 0
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT; bad=0
mut() {		# mut <file> <sed expr> <name>
	rm -rf "$T/driver"; mkdir -p "$T/driver/t40" "$T/driver/t23"
	cp "$d/t40/tx_isp_t40_recovered.c" "$T/driver/t40/"; cp "$d/t23/tx_isp_t23_core.c" "$T/driver/t23/"
	sed -i "$2" "$T/driver/$1"
	cmp -s "$T/driver/$1" "$d/$1" && { echo "mutant $3: sed changed nothing"; bad=1; return; }
	"$0" "$T/driver" >/dev/null 2>&1 && { echo "mutant $3 NOT detected"; bad=1; }
}
mut t40/tx_isp_t40_recovered.c 's|return schedule_hrtimeout(expires, (const enum hrtimer_mode)mode);|return schedule_hrtimeout(NULL, 0);|' wrapper-drops
mut t40/tx_isp_t40_recovered.c 's|int32_t private_schedule_hrtimeout(ktime_t \*expires, int mode)$|int32_t private_schedule_hrtimeout(void)|' wrapper-void
mut t40/tx_isp_t40_recovered.c 's|ms / 1000, (ms % 1000) \* 1000000)|ms, 1000 * 1000000)|' ktime-split
mut t40/tx_isp_t40_recovered.c 's|private_schedule_hrtimeout((ktime_t \*)timeout, 1)|private_schedule_hrtimeout((ktime_t *)0, 1)|' sleep-null
mut t40/tx_isp_t40_recovered.c 's|int32_t timeout\[2\]|int32_t timeout[1]|' ktime-4byte
mut t23/tx_isp_t23_core.c 's|system_reg_write(8, pattern\[ctx - 12289\]);|system_reg_write(8, 0);|' t23-const
mut t23/tx_isp_t23_core.c 's|1, 3, 0, 3, 0, 3, 2, 0, 3, 0,|1, 3, 0, 3, 0, 3, 2, 0, 3, 3,|' t23-table
mut t23/tx_isp_t23_core.c 's|ctx - 12289 >= 20|ctx - 12289 > 20|' t23-range
[ $bad -eq 0 ] && echo "check_delift_1518_1519: mutants OK" || exit 1
