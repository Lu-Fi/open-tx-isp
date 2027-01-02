#!/bin/sh
# openimp #1951, #2767, #2768: T10/T20 release_tx_isp_core_device stops the firmware thread when the core is not in STOP
# (stock 0x125d0 has the same gap: beyond vendor, error path), and apical_sensor_early_init always takes the
# new core (no stale static after unbind/bind on 3.10).  Host test on the real text; --mutate must fail.
set -e
d=$(cd "$(dirname "$0")" && pwd)
SRC=$("$d/t20_fw/corefile.sh")
SEN=$d/../driver/t20/tx_isp_t20_sensor_ctrl.c
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
awk '/^void (stop|release)_tx_isp_core_device\(/{f=1} f{print} f&&/^}/{f=0}' "$SRC" > "$w/fn.c"
[ -s "$w/fn.c" ] || { echo "FAIL: release_tx_isp_core_device not found"; exit 1; }
body=$(awk '/^int apical_sensor_early_init\(/{f=1} f{print} f&&/^}/{exit}' "$SEN")
printf '%s\n' "$body" | grep -q '^	ispcore = core;$' || { echo "FAIL: apical_sensor_early_init does not take the new core unconditionally"; exit 1; }
if printf '%s\n' "$body" | grep -q 'if *(!ispcore)'; then echo "FAIL: apical_sensor_early_init keeps a stale ispcore (#1951 A-17)"; exit 1; fi
# openimp #2768, #2767: remove stops the thread before irq_dev goes, and sysfs cannot unbind the driver under an open node
DEV=$d/../driver/t20/tx_isp_t20_module_dev.c
dev_ok() {
	awk '/^OSDEP_REMOVE\(tx_isp_remove\)/{f=1} f{print} f&&/^}/{exit}' "$1" | awk '/stop_tx_isp_core_device\(sd\);/{s=NR} /tx_isp_free_irq\(ispdev\);/{q=NR} END{exit !(s && q && s < q)}' ||
		{ echo "FAIL: tx_isp_remove gives irq_dev back before the firmware thread is stopped (#2768)"; return 1; }
	awk '/^static struct platform_driver tx_isp_driver/{f=1} f{print} f&&/^}/{exit}' "$1" | grep -q 'suppress_bind_attrs = OSDEP_NO_UNBIND,' ||
		{ echo "FAIL: the driver can be unbound under an open node (#2767)"; return 1; }
}
dev_ok "$DEV" || exit 1
OSD=$d/../driver/t20/tx_isp_t20_osdep.h
[ "$(grep -c '^#define OSDEP_NO_UNBIND		true' "$OSD")" = 1 ] && [ "$(grep -c 'suppress_bind_attrs = true,' "$d/../driver/t20/sdk/source/platform-7x.c")" = 1 ] ||
	{ echo "FAIL: on 7.x the ISP driver or its glue can be unbound (#2767)"; exit 1; }
run() { $CC -O1 -w -DFN_FILE="\"$1\"" -o "$w/t" "$d/t20_release_thread_1951_host.c" && "$w/t"; }
run "$w/fn.c"
if [ "$1" = "--mutate" ]; then
	n=0
	mut() {
		sed -e "$2" "$w/fn.c" > "$w/m.c"
		cmp -s "$w/fn.c" "$w/m.c" && { echo "FAIL: mutant $1 did not change the source"; exit 1; }
		if run "$w/m.c" > "$w/m.log" 2>&1; then echo "FAIL: mutant $1 passes"; exit 1; fi
		n=$((n + 1))
	}
	mut no_stop '/kthread_stop(core->process_thread);/d'
	mut only_start 's/if (atomic_read(&core->state) != TX_ISP_STATE_STOP) {/if (atomic_read(\&core->state) == TX_ISP_STATE_START) {/'
	for m in '/^			stop_tx_isp_core_device(sd);/d' '/suppress_bind_attrs = OSDEP_NO_UNBIND/d'; do
		sed -e "$m" "$DEV" > "$w/dev.c"
		if dev_ok "$w/dev.c" > /dev/null; then echo "FAIL: mutant $m passes"; exit 1; fi
		n=$((n + 1))
	done
	mut always 's/if (atomic_read(&core->state) != TX_ISP_STATE_STOP) {/if (1) {/'
	echo "check_t20_release_thread_1951: $n mutants die"
fi
