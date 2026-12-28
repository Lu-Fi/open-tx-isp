#!/bin/sh
# check_t40_unload_2127.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #2127, #2561)
# tisp_deinit is skipped in the open driver (skip_tisp_deinit), so what stock frees there (tx-isp-t40.ko 0x1cbc8) must be kept over
# sessions and freed at the module exit: flicker tables (10880 bytes per streamer start before), HLDC record, GIB tables,
# the 32 MiB frame window.  The ADR context goes only after a running statistics handler has ended.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
h=$(cd "$(dirname "$0")" && pwd); d=${1:-$h/../driver/t40}
[ -f "$d/tx_isp_t40_recovered.c" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
fn() { awk -v f="$2" '$0 == f { p = 1 } p { print } p && /^}/ { exit }' "$1"; }
run() { # driver directory
	r=$1/tx_isp_t40_recovered.c
	{
		fn "$r" 'int64_t tisp_ae_main_init(uint32_t width, uint32_t height)'
		fn "$r" 'void tisp_hldc_main_deinit(void)'
		fn "$r" 'int32_t tisp_hldc_main_init(void)'
		fn "$r" 'int tisp_gib_deinit(int s)'
		fn "$r" 'static void t40_exit_free_kept(void)'
		fn "$1/tx_isp_t40_adr.h" 'static void t40_adr_cleanup(void)'
	} > "$T/unload.inc"
	{
		fn "$1/tx_isp_t40_lce.h" 'static void t40_lce_cleanup(void)'
		fn "$1/tx_isp_t40_defog.h" 'static int t40_defog_cleanup_state(void)'
		fn "$1/tx_isp_t40_lce.h" 'static int32_t t40_lce_event(uint32_t ev0, uint32_t ev1, uint32_t ev2, uint32_t ev3, uint32_t ev4)'
		fn "$1/tx_isp_t40_defog.h" 'static int32_t t40_dfg_event(uint32_t ev0, uint32_t ev1, uint32_t ev2, uint32_t ev3, uint32_t ev4)'
	} > "$T/stat.inc"
	for e in lce dfg; do grep -q "^static int32_t t40_${e}_event" "$T/stat.inc" || echo "#define t40_${e}_event t40_lce_process" >> "$T/stat.inc"; done
	grep -q 'set_cb(0, 0x10, (int32_t)(uintptr_t)t40_lce_event)' "$1/tx_isp_t40_lce.h" && grep -q 'set_cb(0, 4, (int32_t)(uintptr_t)t40_dfg_event)' "$1/tx_isp_t40_defog.h" ||
		{ echo "FAIL: an LCE or defog event handler runs without the lock the clean-up waits for"; return 1; }
	awk '/^static int32_t t40_adr_process\(/ { p = 1 } p && /mutex_lock\(/ { a = NR } p && /c != t40_adr/ { b = NR } p && /^}/ { exit !(a && b == a + 1) }' "$1/tx_isp_t40_adr.h" ||
		{ echo "FAIL: the ADR event handler uses a context that the clean-up took away"; return 1; }
	grep -q '^static void t40_exit_free_kept' "$T/unload.inc" || echo 'static void t40_exit_free_kept(void) { }' >> "$T/unload.inc"
	awk '/^void tx_isp_t40_core_exit\(void\)$/ { p = 1 } p && /regtrace_core_exit_steps\(/ { a = NR } p && /t40_exit_free_kept\(\);/ { b = NR } p && /^}/ { exit !(a && b > a) }' "$r" ||
		{ echo "FAIL: the module exit does not free the kept memory after the exit steps"; return 1; }
	awk '/^static int regtrace_isp_block_init_once\(/ { p = 1 } p && /tisp_hldc_main_deinit\(\);/ { a = NR } p && /tisp_hldc_main_init\(\)/ { b = NR } p && /^}/ { exit !(a && b > a) }' "$r" ||
		{ echo "FAIL: the block init does not free the HLDC record of the last session before tisp_hldc_main_init"; return 1; }
	${HOSTCC:-cc} -O1 -w -fno-strict-aliasing -I"$T" -o "$T/host" "$h/t40_unload_2127_host.c" 2> "$T/err" || { head -5 "$T/err"; return 3; }
	timeout 20 "$T/host"
}
run "$d" || { echo "check_t40_unload_2127: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "check_t40_unload_2127: ok"; exit 0; }
k=0
while IFS='@' read -r file m; do
	rm -rf "$T/m"; mkdir "$T/m"; cp "$d/tx_isp_t40_recovered.c" "$d/tx_isp_t40_adr.h" "$d/tx_isp_t40_lce.h" "$d/tx_isp_t40_defog.h" "$T/m/"
	sed "$m" "$d/$file" > "$T/m/$file"
	cmp -s "$d/$file" "$T/m/$file" && { echo "mutation does not apply: $m"; exit 1; }
	# 139: the store through NULL that the check prevents
	(run "$T/m") > "$T/out" 2>&1; rc=$?
	[ $rc = 1 ] || [ $rc = 139 ] || { echo "mutation rc $rc, not killed by a case: $m"; head -3 "$T/out"; exit 1; }
	k=$((k + 1))
done <<'EOF'
tx_isp_t40_recovered.c@/^    if (!fliker_info)$/{N;s/if (!fliker_info)\n        fliker/if (1)\n        fliker/}
tx_isp_t40_recovered.c@s/^    if (!fliker_para)$/    if (1)/
tx_isp_t40_recovered.c@/^    if (!fliker_info)$/{N;s/if (!fliker_info)\n        return/if (0)\n        return/}
tx_isp_t40_recovered.c@/^    if (!para)$/d
tx_isp_t40_recovered.c@s/^    if (!stMainAeInter || /    if (/
tx_isp_t40_recovered.c@/^static int regtrace_isp_block_init_once(/,/^}/s/^    tisp_hldc_main_deinit();    \/\* #2127.*//
tx_isp_t40_recovered.c@/^static void t40_exit_free_kept(/,/^}/s/^    tisp_gib_deinit(0);//
tx_isp_t40_recovered.c@/^static void t40_exit_free_kept(/,/^}/s/^        iounmap(.*/        ;/
tx_isp_t40_recovered.c@/^static void t40_exit_free_kept(/,/^}/s/^    fliker_info = 0;//
tx_isp_t40_recovered.c@/^static void t40_exit_free_kept(/,/^}/s/^    vfree(.*//
tx_isp_t40_recovered.c@/^void tx_isp_t40_core_exit(/,/^}/s/^    t40_exit_free_kept();//
tx_isp_t40_adr.h@/^static void t40_adr_cleanup(void)$/,/^}/s/^	T40_ADR_IRQ_SYNC();//
tx_isp_t40_adr.h@s/^	if (c != t40_adr) {.*/	if (0) {/
tx_isp_t40_lce.h@/^static void t40_lce_cleanup(void)$/,/^}/s/^	T40_STAT_IRQ_SYNC();//
tx_isp_t40_lce.h@/^static void t40_lce_cleanup(void)$/,/^}/s/^	T40_STAT_EVENT_LOCK();//
tx_isp_t40_lce.h@/^static int32_t t40_lce_event(/,/^}/s/^	T40_STAT_EVENT_LOCK();//
tx_isp_t40_lce.h@s/(uintptr_t)t40_lce_event)/(uintptr_t)t40_lce_process)/
tx_isp_t40_defog.h@/^static int t40_defog_cleanup_state(void)$/,/^}/s/^	T40_STAT_IRQ_SYNC();//
tx_isp_t40_defog.h@/^static int t40_defog_cleanup_state(void)$/,/^}/s/^	T40_STAT_EVENT_LOCK();//
tx_isp_t40_defog.h@/^static int32_t t40_dfg_event(/,/^}/s/^	T40_STAT_EVENT_UNLOCK();//
EOF
echo "check_t40_unload_2127: $k/$k mutations killed"
