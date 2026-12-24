#!/bin/sh
# openimp #1952: T10/T20 SetSensorFPS with a zero numerator or denominator word returns -EINVAL before the
# sensor ioctl (the sensor drivers divide by the low word).  Host test on the real function text; --mutate
# removes each half of the guard and must fail.  Beyond vendor, error path only (docs/BEYOND_VENDOR.md).
set -e
d=$(cd "$(dirname "$0")" && pwd)
SRC=$d/../driver/t20/sdk/source/apical-isp/tx-isp-core-tuning.c
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
awk '/^static inline int apical_isp_fps_s_control\(/{f=1} f{print} f&&/^}/{exit}' "$SRC" | sed -e 's/arg.value = (int)&ioctl;/arg.value = (long)\&ioctl;/' > "$w/fn.c"
[ -s "$w/fn.c" ] || { echo "FAIL: apical_isp_fps_s_control not found in $SRC"; exit 1; }
run() { $CC -O1 -w -DFN_FILE="\"$1\"" -o "$w/t" "$d/t20_fps_zero_word_1952_host.c" && "$w/t"; }
run "$w/fn.c"
if [ "$1" = "--mutate" ]; then
	n=0
	mut() {
		sed -e "$2" "$w/fn.c" > "$w/m.c"
		cmp -s "$w/fn.c" "$w/m.c" && { echo "FAIL: mutant $1 did not change the source"; exit 1; }
		if run "$w/m.c" > "$w/m.log" 2>&1; then echo "FAIL: mutant $1 passes"; exit 1; fi
		n=$((n + 1))
	}
	mut no_den 's/if (!(fps >> 16) || !(fps & 0xffff))/if (!(fps >> 16))/'
	mut no_num 's/if (!(fps >> 16) || !(fps & 0xffff))/if (!(fps \& 0xffff))/'
	mut no_guard 's/if (!(fps >> 16) || !(fps & 0xffff))/if (0)/'
	echo "check_t20_fps_zero_word_1952: $n mutants die"
fi
