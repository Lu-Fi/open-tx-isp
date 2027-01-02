#!/bin/sh
# openimp #1964: T10/T20 firmware sites where stock spins or traps (tx-isp-t20.ko: endless polls 0x1a0e0 and
# 0x31090, divide trap in cmos_long_exposure_update 0x1f334, histogram walk without a lower bound 0x2acb0).
# Host test on the real function text; valid input is unchanged; --mutate must fail.  Beyond vendor.
set -e
d=$(cd "$(dirname "$0")" && pwd)
SRC=$("$d/t20_fw/onefile.sh")
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
for f in t20_sensor_ctrl t20_sensor_param t20_sensor_mode t20_sensor_set_mode t20_wdr_mode t20_wait_isp_state_clear resolution_active_image apical_wdr_fs_isp_setup cmos_long_exposure_update ae_calculate_exposure_ratio; do
	awk -v n="$f" 'index($0, n "(") && /^[a-z]/ && !/;$/{f=1} f{print} f&&/^}/{exit}' "$SRC" > "$w/one.c"
	[ -s "$w/one.c" ] || { echo "FAIL: $f not found"; exit 1; }
	cat "$w/one.c" >> "$w/fn.c"
done
run() { $CC -O1 -w -DFN_FILE="\"$1\"" -o "$w/t" "$d/t20_fw_bounds_1964_host.c" && "$w/t"; }
run "$w/fn.c"
if [ "$1" = "--mutate" ]; then
	n=0
	mut() {
		sed -e "$2" "$w/fn.c" > "$w/m.c"
		cmp -s "$w/fn.c" "$w/m.c" && { echo "FAIL: mutant $1 did not change the source"; exit 1; }
		if run "$w/m.c" > "$w/m.log" 2>&1; then echo "FAIL: mutant $1 passes"; exit 1; fi
		n=$((n + 1))
	}
	mut endless '/if (tries-- == 0) {/,/^		}/d'
	mut no_wait 's/while (APICAL_READ_32(reg) & 7) {/while (0) {/'
	mut wrong_reg 's/t20_wait_isp_state_clear(0x134);/t20_wait_isp_state_clear(0x138);/'
	mut div_trap '/if (short_time == 0)/,/return 0;/d'
	mut walk '/if (bin-- == 0)/,/break;/c\				bin--;'
	mut bin0 's/if (bin-- == 0)/if (--bin == 0)/'
	echo "check_t20_fw_bounds_1964: $n mutants die"
fi
