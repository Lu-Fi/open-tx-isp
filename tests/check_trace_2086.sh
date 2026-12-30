#!/bin/sh
# check_trace_2086.sh [--mutate]   (Lu-Fi/openimp #2086, source guard, no kernel needed)
# driver/tx_isp_trace.c: (1) the self-ending t31 probe thread keeps its task_struct (get_task_struct after kthread_run,
# put_task_struct after kthread_stop); (2) trace_write falls back to pr_info when there is no trace file; (3) the module behind
# every address parameter and the exported symbol are held from before the first read to after the last one.
# --mutate: each of the pieces removed in a copy must fail the check.
cd "$(dirname "$0")" || exit 2
F=../driver/tx_isp_trace.c
chk() {
	f=$1; rc=0
	grep -q 'get_task_struct(t31_fast_reset_task)' "$f" || { echo "FAIL no get_task_struct after kthread_run"; rc=1; }
	awk '/kthread_stop\(t31_fast_reset_task\)/{s=1;next} s&&/put_task_struct\(t31_fast_reset_task\)/{ok=1} END{exit !ok}' "$f" || { echo "FAIL no put_task_struct after kthread_stop"; rc=1; }
	awk '/^static void trace_write\(const char \*fmt, \.\.\.\)$/{s=1} s&&/if \(!trace_file\)/{t=1} t&&/pr_info\(/{ok=1; exit} /^static int t31_fast_reset_probe/{exit} END{exit !ok}' "$f" || { echo "FAIL trace_write has no pr_info fallback"; rc=1; }
	# every ulong parameter is in the table of held addresses
	awk '/^static unsigned long \*const trace_addr_params/{t=1} t{for(i=1;i<=NF;i++) if ($i ~ /^&/) {x=$i; gsub(/[&,]/,"",x); have[x]=1}} t&&/^};/{t=0}
	     /^module_param_named\(.*, ulong, /{split($0,a,/[(,] */); want[a[3]]=1} END{for (w in want) if (!(w in have)) {print "FAIL " w " is not held"; e=1} exit e}' "$f" || rc=1
	awk '/^static (void|bool) trace_hold_(owners|address)/{h=1} h&&/__symbol_put\(/{e=1} h&&/__module_address\(addr\)/{m=1} h&&m&&/try_module_get\(mod\)/{g=1} /trace_hold_address\(addr, &trace_owner\[i\]\)/&&h{u=1} /^}/{h=0}
	     END{exit !(g&&u&&!e)}' "$f" || { echo "FAIL the owner module is not taken"; rc=1; }
	awk '/^static int __init isp_trace_init/{i=1} i&&/trace_hold_owners\(\);/{h=1} i&&h&&/return -/{e=1} i&&/dump_full_snapshot\("INITIAL"\)/{if(!h)e=1; d=1} /^}/{i=0} END{exit !(h&&d&&!e)}' "$f" ||
		{ echo "FAIL the owners are not held before the first read"; rc=1; }
	awk '/^static void __exit isp_trace_exit/{x=1} x&&/cancel_delayed_work_sync/{c=1} x&&/dump_full_snapshot\("FINAL"\)/{d=c} x&&/trace_release_owners\(\);/{r=d} END{exit !r}' "$f" ||
		{ echo "FAIL the owners are not released after the last read"; rc=1; }
	return $rc
}
chk $F || { echo "check_trace_2086: FAIL"; exit 1; }
if [ "$1" = "--mutate" ]; then
	d=$(mktemp -d "${TMPDIR:-/tmp}/trace2086.XXXXXX"); n=0; k=0
	for s in 's/get_task_struct(t31_fast_reset_task)/(void)0/' 's/put_task_struct(t31_fast_reset_task)/(void)0/' '/no trace file: the promised pr_info/,/return;/{s/pr_info(/(void)(/}' \
		's/try_module_get(mod)/true/' 's/&lce_info_addr, //' '/^	trace_hold_owners();/d' '/^	trace_release_owners();/d' \
		's/^			trace_symbol_held = true;/			__symbol_put(memory_symbol);/'; do
		n=$((n + 1)); sed "$s" $F > $d/m.c
		cmp -s $F $d/m.c && { echo "mutant $n did not apply"; rm -rf $d; exit 1; }
		chk $d/m.c >/dev/null && echo "mutant $n survived: $s" || k=$((k + 1))
	done
	rm -rf $d; echo "check_trace_2086: mutants $k/$n killed"; [ $k = $n ] || exit 1
fi
echo "check_trace_2086: PASS"
