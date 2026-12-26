#!/bin/sh
# openimp #1959 (A-13, A-18), #1951 (A-14): T10/T20 core set-up and teardown order.  A frame channel node is
# registered only after core->chans, fifo and slock are ready; /proc/jz/isp/isp_gamma refuses a write while the
# firmware is not initialised; deselecting the sensor waits for the ISP IRQ thread before the caller frees it.
# Host test on the real function text; --mutate must fail.  Beyond vendor.
set -e
d=$(cd "$(dirname "$0")" && pwd)
S=$d/../driver/t20/sdk/source
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
fn() { awk -v n="$2" 'index($0, n "(") && /^[a-z]/ && !/;$/{f=1} f{print} f&&/^}/{exit}' "$1"; }
for f in isp_core_frame_channel_init isp_gamma_put; do
	fn "$S/apical-isp/tx-isp-core.c" $f > "$w/one.c"
	[ -s "$w/one.c" ] || { echo "FAIL: $f not found"; exit 1; }
	cat "$w/one.c" >> "$w/fn.c"
done
fn "$S/tx-isp-device.c" tx_isp_v4l2_dev_notify > "$w/one.c"
[ -s "$w/one.c" ] || { echo "FAIL: tx_isp_v4l2_dev_notify not found"; exit 1; }
cat "$w/one.c" >> "$w/fn.c"
run() { $CC -O1 -w -fpermissive -DFN_FILE="\"$1\"" -o "$w/t" "$d/t20_core_open_race_1959_host.c" && "$w/t"; }
run "$w/fn.c"
if [ "$1" = "--mutate" ]; then
	n=0
	mut() {
		sed -e "$2" "$w/fn.c" > "$w/m.c"
		cmp -s "$w/fn.c" "$w/m.c" && { echo "FAIL: mutant $1 did not change the source"; exit 1; }
		if run "$w/m.c" > "$w/m.log" 2>&1; then echo "FAIL: mutant $1 passes"; exit 1; fi
		n=$((n + 1))
	}
	mut chans_late '/^	core->chans = chans;/d'
	mut no_fifo '/init_buffer_fifo(&(chans\[i\].fifo));/d'
	mut no_slock '/spin_lock_init(&(chans\[i\].slock));/d'
	mut stale_chans '/^	core->chans = NULL;/d'
	mut gamma_any 's/if (atomic_read(&core->state) < TX_ISP_STATE_START)/if (0)/'
	mut no_sync '/synchronize_irq(/d;s/if (!notify->value \&\& ispdev->irq_dev)//'
	mut sync_early 's/if (!notify->value \&\& ispdev->irq_dev)/if (ispdev->irq_dev)/'
	echo "check_t20_core_open_race_1959: $n mutants die"
fi
