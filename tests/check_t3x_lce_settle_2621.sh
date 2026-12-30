#!/bin/sh
# T32 / T33: the LCE curves reach their place on a picture that stays the same (t3x_lce_settle_2621_host.c, openimp #2621).
# Needs the IQ bins of the sensors (T32_IQ_DIR, T33_IQ_DIR or the directory of T33_IQ_BIN); a SoC without bins is a SKIP.
H=$(cd "$(dirname "$0")" && pwd)
D=$H/../driver/t32
CC=${HOSTCC:-cc}
A=${T32_IQ_DIR:-/mnt/NVMe/git/scratch-builds/ingenic-sdk-motor-params/sensor-iq/t32}
B=${T33_IQ_DIR:-$(dirname "${T33_IQ_BIN:-/nonexistent/x}")}
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
build() { # <driver dir> <output> <defs>
	$CC -O1 -fno-pie -Wall -Wextra -Werror -Wno-unused-function $3 -I"$H/t32_oracle" -I"$1" \
		"$H/t3x_lce_settle_2621_host.c" "$H/t32_oracle/env.c" -no-pie -o "$2"
}
one() { # <t32|t33> <defs> <bin dir> <header> <mutation>...
	s=$1
	def=$2
	dir=$3
	h=$4
	shift 4
	ls "$dir"/*.bin >/dev/null 2>&1 || { echo "t3x_lce_settle_2621 $s: SKIP (no bins in '$dir')"; return 0; }
	build "$D" "$T/ok" "$def" || return 1
	timeout 120 "$T/ok" "$dir"/*.bin || return 1
	b=$(ls "$dir"/*-day.bin | head -1)
	for m in "$@"; do
		rm -rf "$T/d"
		cp -r "$D" "$T/d"
		sed -i "$m" "$T/d/$h"
		cmp -s "$D/$h" "$T/d/$h" && { echo "t3x_lce_settle_2621 $s: mutation did not apply: $m"; return 1; }
		build "$T/d" "$T/m" "$def" || return 1
		timeout 60 "$T/m" "$b" >/dev/null 2>&1 && { echo "t3x_lce_settle_2621 $s: mutation NOT detected: $m"; return 1; }
	done
	return 0
}
one t32 "" "$A" tx_isp_t32_lce.h 's/if (par\[108\] && !st->mode/if (!st->mode/' || exit 1
one t33 -DTX_ISP_T33 "$B" tx_isp_t33_lcepf.h '/^static inline void t33_lcepf_converge/,/^}/s/cur\[i\] = (u8)(t + hi)/cur[i] = (u8)t/' || exit 1
echo "t3x_lce_settle_2621: ok"
