#!/bin/sh
# check_trace_2086.sh [--mutate]   (Lu-Fi/openimp #2086, source guard, no kernel needed)
# driver/tx_isp_trace.c: (1) the self-ending t31 probe thread keeps its task_struct (get_task_struct after kthread_run,
# put_task_struct after kthread_stop); (2) trace_write falls back to pr_info when there is no trace file.
# --mutate: each of the three pieces removed in a copy must fail the check.
cd "$(dirname "$0")" || exit 2
F=../driver/tx_isp_trace.c
chk() {
	f=$1; rc=0
	grep -q 'get_task_struct(t31_fast_reset_task)' "$f" || { echo "FAIL no get_task_struct after kthread_run"; rc=1; }
	awk '/kthread_stop\(t31_fast_reset_task\)/{s=1;next} s&&/put_task_struct\(t31_fast_reset_task\)/{ok=1} END{exit !ok}' "$f" || { echo "FAIL no put_task_struct after kthread_stop"; rc=1; }
	awk '/^static void trace_write\(const char \*fmt, \.\.\.\)$/{s=1} s&&/if \(!trace_file\)/{t=1} t&&/pr_info\(/{ok=1; exit} /^static int t31_fast_reset_probe/{exit} END{exit !ok}' "$f" || { echo "FAIL trace_write has no pr_info fallback"; rc=1; }
	return $rc
}
chk $F || { echo "check_trace_2086: FAIL"; exit 1; }
if [ "$1" = "--mutate" ]; then
	d=$(mktemp -d "${TMPDIR:-/tmp}/trace2086.XXXXXX"); n=0; k=0
	for s in 's/get_task_struct(t31_fast_reset_task)/(void)0/' 's/put_task_struct(t31_fast_reset_task)/(void)0/' '/no trace file: the promised pr_info/,/return;/{s/pr_info(/(void)(/}'; do
		n=$((n + 1)); sed "$s" $F > $d/m.c
		cmp -s $F $d/m.c && { echo "mutant $n did not apply"; rm -rf $d; exit 1; }
		chk $d/m.c >/dev/null && echo "mutant $n survived: $s" || k=$((k + 1))
	done
	rm -rf $d; echo "check_trace_2086: mutants $k/$n killed"; [ $k = $n ] || exit 1
fi
echo "check_trace_2086: PASS"
