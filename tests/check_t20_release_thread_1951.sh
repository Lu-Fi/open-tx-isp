#!/bin/sh
# openimp #1951: T10/T20 release_tx_isp_core_device stops the firmware thread when the core is not in STOP
# (stock 0x125d0 has the same gap: beyond vendor, error path), and apical_sensor_early_init always takes the
# new core (no stale static after unbind/bind on 3.10).  Host test on the real text; --mutate must fail.
set -e
d=$(cd "$(dirname "$0")" && pwd)
SRC=$d/../driver/t20/sdk/source/apical-isp/tx-isp-core.c
SEN=$d/../driver/t20/sdk/source/apical-isp/sensor_drv.c
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
awk '/^void release_tx_isp_core_device\(/{f=1} f{print} f&&/^}/{exit}' "$SRC" > "$w/fn.c"
[ -s "$w/fn.c" ] || { echo "FAIL: release_tx_isp_core_device not found"; exit 1; }
body=$(awk '/^int apical_sensor_early_init\(/{f=1} f{print} f&&/^}/{exit}' "$SEN")
printf '%s\n' "$body" | grep -q '^	ispcore = core;$' || { echo "FAIL: apical_sensor_early_init does not take the new core unconditionally"; exit 1; }
if printf '%s\n' "$body" | grep -q 'if *(!ispcore)'; then echo "FAIL: apical_sensor_early_init keeps a stale ispcore (#1951 A-17)"; exit 1; fi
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
	mut always 's/if (atomic_read(&core->state) != TX_ISP_STATE_STOP) {/if (1) {/'
	echo "check_t20_release_thread_1951: $n mutants die"
fi
