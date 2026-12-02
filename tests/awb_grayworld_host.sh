#!/bin/sh
# AWB study 2026-12-02 (C2): build + run tests/awb_grayworld_host.c (shared gray-world core vs the T41 port, T31 adapter
# switch-off byte identity), then two mutations that must be caught: in-window weight 4 -> 3 in the core, and the T31
# adapter writing the status on the switch-off path.  T31_BIN (optional) = a T31 sensor bin: its _ls_w_lut is compared too.
cd "$(dirname "$0")" || exit 2
CC=${CC:-cc}; W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
run() {  # $1 = driver root, $2 = tag
	mkdir -p "$W/$2/tests" && cp awb_grayworld_host.c "$W/$2/tests/" && ln -sfn "$1" "$W/$2/driver" || return 2
	$CC -O1 -Wall -Wextra -Werror "$W/$2/tests/awb_grayworld_host.c" -o "$W/$2/t" || return 2
	"$W/$2/t" > "$W/$2/out" 2>&1
}
run "$(pwd)/../driver" real; rc=$?; cat "$W/real/out"
[ $rc = 0 ] || { echo "awb_grayworld_host: FAIL (rc=$rc)"; exit 1; }
mut() {  # $1 = name, $2 = file below driver/, $3 = sed expression
	mkdir -p "$W/m$1" && cp -a ../driver/common ../driver/t31 ../driver/t41 ../driver/include "$W/m$1/" 2>/dev/null
	sed -i "$3" "$W/m$1/$2"
	cmp -s "../driver/$2" "$W/m$1/$2" && { echo "awb_grayworld_host: mutation $1 did not apply"; return 1; }
	run "$W/m$1" "r$1"; r=$?
	[ $r = 0 ] && { echo "awb_grayworld_host: mutation $1 NOT detected"; return 1; }
	echo "awb_grayworld_host: mutation $1 detected"
}
fail=0
mut win3 common/tx_isp_awb_grayworld.h 's/4U << p : unity/3U << p : unity/' || fail=1
mut offwrite t31/tx_isp_t31_awb_gwfb.h 's/\tif (!enable || enable > 3)\n\t\treturn 0;//; s/^\tif (!enable || enable > 3)$/\tif (enable > 3)/' || fail=1
[ $fail = 0 ] || { echo "awb_grayworld_host: FAIL (mutation)"; exit 1; }
echo "awb_grayworld_host: PASS"
