#!/bin/sh
# check_t33_proc_listcheck_1322.sh [driver]   (Lu-Fi/openimp#1322)
# /proc/jz/isp/isp-m0 is polled by streamers (day / night).  The #1492 list compare reads every built list page
# through KSEG1 (one bus access per word): 40 ms of system time per read on the T33L, 2 CPU points at a 2 s poll.
# The vendor isp_info_show (tx-isp-t33.ko 0xfc8b4) reads no list memory.  The compare must stay behind the
# list_check debug parameter, which must be off by default.
# Without an argument it mutates copies of the sources: every mutation must be reported.
d=${1:-$(dirname "$0")/../driver}
f=$d/t32/tx_isp_t32_hw.c
[ -f "$f" ] || { echo "usage: $0 [driver]" >&2; exit 2; }
run() {
	F=$1/t32/tx_isp_t32_hw.c; n=0
	B=$(awk '/^void t33_stats_show\(struct seq_file \*m\)$/ {p=1} p {print} p && /^}/ {exit}' "$F")
	[ -n "$B" ] || { echo "check_t33_proc_listcheck: t33_stats_show not found"; return 1; }
	grep -q '^static bool t33_list_check;$' "$F" || { echo "check_t33_proc_listcheck: list_check is not off by default"; n=$((n + 1)); }
	grep -q '^module_param_named(list_check, t33_list_check, bool, 0644);$' "$F" || { echo "check_t33_proc_listcheck: no list_check parameter"; n=$((n + 1)); }
	# every uncached (KSEG1) access of the show function sits in the block opened by "if (t33_list_check) {"
	echo "$B" | awk '/^\tif \(t33_list_check\) \{$/ {g=1} /^\t\} else \{$/ || /^\t\}$/ {g=0} /CKSEG1ADDR|KSEG1ADDR/ && !g {bad=1} /CKSEG1ADDR/ && g {ok=1} END {exit !(ok && !bad)}' ||
		{ echo "check_t33_proc_listcheck: list compare runs without list_check"; n=$((n + 1)); }
	return $n
}
run "$d"; r=$?
[ "$r" -eq 0 ] && echo "check_t33_proc_listcheck: OK"
if [ -z "$1" ]; then
	M=$(mktemp -d); k=0; bad=0
	mut() { # mut <sed expr>
		D=$M/d$k; mkdir -p $D/t32; cp "$f" $D/t32/; sed -i "$1" $D/t32/tx_isp_t32_hw.c; k=$((k + 1))
		cmp -s "$f" $D/t32/tx_isp_t32_hw.c && { echo "mutation $k did not change the source"; bad=1; return; }
		(run $D) > $M/o 2>&1 && { echo "mutation $k NOT detected: $1"; bad=1; }
	}
	mut 's/^\tif (t33_list_check) {$/\tif (1) {/'
	mut 's/^\tif (t33_list_check) {$/\t{/'
	mut 's/^static bool t33_list_check;$/static bool t33_list_check = true;/'
	mut 's/^module_param_named(list_check, .*$//'
	mut '/^void t33_stats_show/,/^}/ s/^\tt33_awbc_show(m);$/\tt33_awbc_show(m); (void)memcmp((void *)t33_mod_page[0], (void *)CKSEG1ADDR(0), 4);/'
	i=0; while [ $i -lt $k ]; do rm -f $M/d$i/t32/tx_isp_t32_hw.c; rmdir $M/d$i/t32 $M/d$i; i=$((i + 1)); done; rm -f $M/o; rmdir $M
	[ $bad -eq 0 ] && echo "check_t33_proc_listcheck: $k mutations all detected" || r=1
fi
exit $r
