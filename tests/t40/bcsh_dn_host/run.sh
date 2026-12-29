#!/bin/sh
# T40 day/night: BCSH day registers after day->night(saturation 0)->day x3 must equal the boot day ones.
# run.sh [<sensor-t40.bin> [ev]]
# Without a bin: T40_TUNING_BIN, else the pinned SDK submodule's sensor-iq/t40/gc2053.bin, else SKIP (make check).
# gc2053.bin has equal day and night BCSH words (#2600): the default then falls back to c4390.bin / gc4653.bin,
# whose banks differ; on those a missing night difference stays a FAIL. An explicit bin is never skipped.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
if [ $# -eq 0 ]; then
	BIN=${T40_TUNING_BIN:-$HERE/../../../external/ingenic-sdk/sensor-iq/t40/gc2053.bin}
	[ -r "$BIN" ] || { echo "t40_bcsh_dn_host: SKIP (no T40 tuning bin: set T40_TUNING_BIN or init external/ingenic-sdk)"; [ -z "$T40_ORACLE_STRICT" ] || exit 1; exit 0; }
	set -- "$BIN"
	DEFAULT=1
fi
OUT=${TMPDIR:-/tmp}/t40_bcsh_dn_host.$$
mkdir -p "$OUT"
cc -O0 -no-pie -fno-pie -w -pthread -o "$OUT/t" "$HERE/main.c"
rc=0
"$OUT/t" "$@" || rc=$?
if [ "$rc" = 77 ] && [ -n "$DEFAULT" ]; then
	echo "t40_bcsh_dn_host: $1 has equal day and night BCSH words (unsuitable), trying another bin"
	for b in c4390 gc4653; do
		F=$(dirname "$1")/$b.bin
		[ -r "$F" ] || continue
		rc=0
		"$OUT/t" "$F" || rc=$?
		[ "$rc" != 77 ] || rc=1	# a bin that must differ but does not is a driver fault
		break
	done
	if [ "$rc" = 77 ]; then
		echo "t40_bcsh_dn_host: SKIP (no bin with a day/night BCSH difference)"
		rm -rf "$OUT"
		[ -z "$T40_ORACLE_STRICT" ] || exit 1
		exit 0
	fi
fi
[ "$rc" = 0 ] || rc=1
rm -rf "$OUT"
exit $rc
