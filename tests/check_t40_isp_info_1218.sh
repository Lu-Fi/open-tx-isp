#!/bin/sh
# check_t40_isp_info_1218.sh [--mutate] [driver/t40]   (Lu-Fi/openimp#1218)
# The T40 /proc/jz/isp/isp-m0 page (t40_isp_status_show) keeps the lines timps' day/night parser reads and
# prints the vendor antiflicker rows in the vendor format (tx-isp-t40.ko 1.3.1 isp_info_show 0x77260..0x7764c:
# "Antiflicker : %s freq: %d\n", "Antiflicker nodes: %d: step : ", "%d. ", "\n"; disable/auto/normal).
mut=0
[ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t40}
f=$d/tx_isp_t40_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
body() { awk -v h="$2" '$0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	b=$(body "$1" 'static int t40_isp_status_show(struct seq_file *m, void *unused)')
	[ -n "$b" ] || { echo "check_t40_isp_info_1218: t40_isp_status_show not found"; return 1; }
	for l in 'ISP Runing Mode : %s' 'AeIntegrationTime : %u' 'AeMaxIntegrationTime : %u' 'TotalGainDb : %u'; do
		echo "$b" | grep -qF "\"$l\\n\"" || { echo "check_t40_isp_info_1218: timps line '$l' missing"; return 1; }
	done
	echo "$b" | grep -q 't40_isp_info_antiflicker_show(m, 0);' || { echo "check_t40_isp_info_1218: antiflicker rows not printed"; return 1; }
	a=$(body "$1" 'static void t40_isp_info_antiflicker_show(struct seq_file *m, uint32_t ch)')
	for l in '"Antiflicker : %s freq: %d\n"' '"Antiflicker nodes: %d: step : "' '"%d. "' '"disable"' '"auto"' '"normal"' 'tisp_get_antiflicker_step(ch, ' 'tisp_g_antiflick((int32_t)ch, af);'; do
		echo "$a" | grep -qF "$l" || { echo "check_t40_isp_info_1218: vendor row piece $l missing"; return 1; }
	done
	grep -q 'return single_open(file, t40_isp_status_show, PDE_DATA(inode));' "$1" || { echo "check_t40_isp_info_1218: isp-m0 not on t40_isp_status_show"; return 1; }
	return 0
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	tmp=$(mktemp -d) || exit 2
	for m in 's/^    t40_isp_info_antiflicker_show(m, 0);$//' 's/"Antiflicker : %s freq: %d\\n"/"Antiflicker: %s %d\\n"/' 's/"ISP Runing Mode : %s\\n"/"ISP Mode : %s\\n"/'; do
		sed "$m" "$f" > "$tmp/tx_isp_t40_recovered.c"
		if check "$tmp/tx_isp_t40_recovered.c" >/dev/null; then echo "check_t40_isp_info_1218: mutation not detected: $m"; rm -rf "$tmp"; exit 1; fi
	done
	rm -rf "$tmp"
fi
echo "check_t40_isp_info_1218: ok"
