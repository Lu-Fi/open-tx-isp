#!/bin/sh
# check_t33_stats_perframe.sh [driver/t32]   (Lu-Fi/openimp#1322)
# Source guard: the T33 statistics summary for the proc file (t33_stats_sample, #389) runs only on a proc read,
# never per frame.  The per-interrupt work read up to 32 x 32 AWB zones + AE zones + histogram byte by byte
# through KSEG1 on every AWB / AE / AE-histogram interrupt; the vendor tx-isp-t33.ko has no such pass.
d=${1:-$(dirname "$0")/../driver/t32}
f=$d/tx_isp_t32_hw.c
[ -f "$f" ] || { echo "usage: $0 [driver/t32]" >&2; exit 2; }
fail=0
if grep -n -E 't33_stats_w\b|t33_stats_work' "$f" | grep -v -E '^[0-9]+:\s*(/?\*|//)'; then
	echo "check_t33_stats_perframe: per-frame statistics work is back"; fail=1
fi
# every call of t33_stats_sample sits in t33_stats_show
bad=$(awk '/^[a-z].*\(/ {fn=$0} /t33_stats_sample\(\);/ && fn !~ /t33_stats_show\(/ {print NR": "$0}' "$f")
[ -n "$bad" ] && { echo "check_t33_stats_perframe: t33_stats_sample called outside t33_stats_show:"; echo "$bad"; fail=1; }
grep -q 'static void t33_stats_sample(void)' "$f" || { echo "check_t33_stats_perframe: t33_stats_sample missing"; fail=1; }
[ $fail = 0 ] && echo "check_t33_stats_perframe: OK"
exit $fail
