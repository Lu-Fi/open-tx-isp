#!/bin/sh
# openimp #1957: T10/T20 firmware branches that no scenario replay takes, equal to the stock tx-isp-t20.ko:
# isp_io_write_sample 0x16f08 / 0x16f28 (misaligned: no write), masked sequence opcode 0x3N with N >= 4 0x17c44
# (skipped), selftest_calibration_revision 0x19ab0 (2 unless GET), iridix 32-bit table 0x212f0 (low halfword),
# sensor FSM flag 0x26c50 (return) and event 11 0x26d24 (counts down in state 3), NR rows 0x2e6f8 (table 0x51).
# Host test on the real function text; --mutate restores each old form and must fail.
set -e
d=$(cd "$(dirname "$0")" && pwd)
SRC=$d/../driver/t20/tx_isp_t20_firmware.c
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
for f in isp_io_write_sample sensor_load_binary_sequence selftest_calibration_revision sensor_fsm_process_state sensor_fsm_process_event; do
	awk -v n="$f" 'index($0, n "(") && /^[a-z]/ && !/;$/{f=1} f{print} f&&/^}/{exit}' "$SRC" > "$w/one.c"
	[ -s "$w/one.c" ] || { echo "FAIL: $f not found"; exit 1; }
	cat "$w/one.c" >> "$w/fn.c"
done
body() { awk -v n="$1" 'index($0, n "(") && /^[a-z]/ && !/;$/{f=1} f{print} f&&/^}/{exit}' "$SRC"; }
body iridix_initialize | sed -n '/_GET_UINT_PTR(0xcf)/,/^	}/p' | grep -q 'APICAL_WRITE_32(0x1c04, val & 0xffff);' ||
	{ echo "FAIL: iridix_initialize writes the full 32-bit entry of table 0xcf"; exit 1; }
body noise_reduction_update | grep -q '^		_GET_ROWS(T20_CAL_NOISE_PROFILE_START));' ||
	{ echo "FAIL: noise_reduction_update does not take the row count of table 0x51"; exit 1; }
run() { $CC -O1 -w -fpermissive -fno-builtin -DFN_FILE="\"$1\"" -o "$w/t" "$d/t20_fw_latent_1957_host.c" && "$w/t"; }
run "$w/fn.c"
if [ "$1" = "--mutate" ]; then
	n=0
	mut() {
		sed -e "$2" "$w/fn.c" > "$w/m.c"
		cmp -s "$w/fn.c" "$w/m.c" && { echo "FAIL: mutant $1 did not change the source"; exit 1; }
		if run "$w/m.c" > "$w/m.log" 2>&1; then echo "FAIL: mutant $1 passes"; exit 1; fi
		n=$((n + 1))
	}
	mut misaligned2 's/if ((addr & 1) == 0) {/if (1) {/'
	mut misaligned4 's/if ((addr & 3) == 0)/if (1)/'
	mut seq_long 's/if (len >= 5) {/if (0) {/'
	mut revision 's/return 2;	.*stock 0x19ab0.*/return 0;/'
	mut flag 's/return fsm->field_d8;/continue;/'
	mut event11_state 's/} else if (state == 3) {/} else if (state == 2) {/'
	echo "check_t20_fw_latent_1957: $n mutants die"
fi
