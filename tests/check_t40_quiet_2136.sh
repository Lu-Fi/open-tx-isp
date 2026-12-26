#!/bin/sh
# check_t40_quiet_2136.sh [--mutate] [driver/t40]   (openimp #2136, #2197, #2461)
# T40: no bring-up trace in the AWB gain writer, the AWB interrupt and the event dispatcher, the OSD message only for type > 1 like stock
# tisp_s_osd_attr, no address load without a reader in csi_core_ops_init, and t40_printk() drops KERN_INFO by default.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t40}/tx_isp_t40_recovered.c
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" 'index($0, n) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
bad() { echo "check_t40_quiet_2136: $*"; return 1; }
check() {
	fn "$1" 'int32_t tisp_awb_gain_reg(' > "$W/g"; [ -s "$W/g" ] || bad "tisp_awb_gain_reg not found" || return 1
	! grep -q 'printk\|static' "$W/g" || bad "tisp_awb_gain_reg traces" || return 1
	! grep -q '"tx_isp_t40_recovered: TRACE ' "$1" || bad "a bring-up TRACE line is back" || return 1
	fn "$1" 'int32_t tisp_s_osd_attr(' | grep -B1 'This mode is not supported!' | head -1 | grep -q '^ *if (type >= 2) ' || bad "OSD message for a disabled region" || return 1
	fn "$1" 'int64_t csi_core_ops_init(' > "$W/c"; [ -s "$W/c" ] && ! grep -q '__asm__' "$W/c" || bad "csi_core_ops_init has an empty asm statement" || return 1
	fn "$1" 'static noinline int t40_printk(' | grep -qF "if (t40_runtime_trace || fmt[0] != KERN_SOH_ASCII || fmt[1] != '6') {" || bad "t40_printk lets KERN_INFO through" || return 1
	grep -q '^static int t40_runtime_trace;' "$1" || bad "t40_runtime_trace is on by default" || return 1
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	k=0; n=0
	m() {
		n=$((n + 1)); sed "$1" "$f" > "$W/x.c"; cmp -s "$f" "$W/x.c" && { echo "check_t40_quiet_2136: mutant $n changes nothing"; return; }
		check "$W/x.c" > /dev/null 2>&1; [ $? = 1 ] && k=$((k + 1)) || echo "check_t40_quiet_2136: mutant $n survived: $1"
	}
	m 's/^    int32_t bgain_limited = 0x3fff;/&\n    printk(KERN_INFO "x");/'
	m 's/^                if (type >= 2)   .*/                if (en != 1)/'
	m "s/fmt\[1\] != '6') {/fmt[1] != '7') {/"
	m 's/^        isp_printf(2, t40_1146_13, t40_1146_47, 408);/        __asm__ volatile("" : : "r"(\&LC5));/'
	m 's/^static int t40_runtime_trace;/static int t40_runtime_trace = 1;/'
	[ $k = $n ] || exit 1
	echo "check_t40_quiet_2136: $k/$n mutants killed"
fi
echo "check_t40_quiet_2136: ok"
