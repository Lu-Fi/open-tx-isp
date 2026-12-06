#!/bin/sh
# check_t41_isp_info_1243.sh [--mutate] [driver/t41]   (Lu-Fi/openimp#1243)
# The T41 /proc/jz/isp/isp-m0 page (t41_isp_status_show) prints the stock Ae rows in the stock order
# (tx-isp-t41.ko isp_info_show: AeIntegrationTime, AeAGain, AeDGain "AeDGain : %d" .rodata 0x7ea14,
# AeIspDGain "AeIspDGain : %d" 0x7ea24) so tools that read the digital gains from the node get a value.
mut=0
[ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver/t41}
f=$d/tx_isp_t41_recovered.c
[ -f "$f" ] || { echo "usage: $0 [--mutate] [driver/t41]" >&2; exit 2; }
body() { awk -v h="$2" '$0 == h {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	b=$(body "$1" 'static int t41_isp_status_show(struct seq_file *m, void *unused)')
	[ -n "$b" ] || { echo "check_t41_isp_info_1243: t41_isp_status_show not found"; return 1; }
	o=$(echo "$b" | grep -oE '"Ae(IntegrationTime|AGain|DGain|IspDGain|MinIntegrationTime) : %d\\n"' | tr -d '"' | tr '\n' '|')
	[ "$o" = 'AeIntegrationTime : %d\n|AeAGain : %d\n|AeDGain : %d\n|AeIspDGain : %d\n|AeMinIntegrationTime : %d\n|' ] ||
		{ echo "check_t41_isp_info_1243: Ae rows not in stock order: $o"; return 1; }
	grep -q '^#define T41_ISP_INFO_UNITY_DGAIN 1024$' "$1" || { echo "check_t41_isp_info_1243: unity dgain not 1024"; return 1; }
	return 0
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	tmp=$(mktemp -d) || exit 2
	for m in '/"AeIspDGain : %d\\n"/d' '/"AeDGain : %d\\n"/d' 's/^#define T41_ISP_INFO_UNITY_DGAIN 1024$/#define T41_ISP_INFO_UNITY_DGAIN 0/' 's/"AeDGain : %d\\n"/"AeDgain : %d\\n"/'; do
		sed "$m" "$f" > "$tmp/tx_isp_t41_recovered.c"
		if check "$tmp/tx_isp_t41_recovered.c" >/dev/null; then echo "check_t41_isp_info_1243: mutation not detected: $m"; rm -rf "$tmp"; exit 1; fi
	done
	rm -rf "$tmp"
fi
echo "check_t41_isp_info_1243: ok"
