#!/bin/sh
# T33 bin path ioctl sel bound (openimp #1938): t33_bin_sel_host.c on the driver header must pass, and the two
# mutants (sel check removed, bound 5) must fail.  Usage: check_t33_bin_sel_1938.sh <driver dir>
D=${1:-../driver}
CC=${CC:-cc}
T=$(mktemp -d /tmp/t33binsel.XXXXXX) || exit 1
trap 'rm -rf "$T"' EXIT
H=$D/t32/tx_isp_t33_bin.h
build() { # <header dir> <out>
	$CC -O1 -Wall -Wextra -Werror -Wno-unused-function -I"$1" -I"$D/t32" "$(dirname "$0")/t33_bin_sel_host.c" -o "$2"
}
mkdir "$T/m1" "$T/m2"
build "$D/t32" "$T/ok" || exit 1
"$T/ok" || exit 1
sed 's/if (sel >= T33_BIN_SEL_MAX) {/if (0) {/' "$H" >"$T/m1/tx_isp_t33_bin.h"
sed 's/#define T33_BIN_SEL_MAX\t\t4/#define T33_BIN_SEL_MAX\t\t5/' "$H" >"$T/m2/tx_isp_t33_bin.h"
for m in m1 m2; do
	cmp -s "$H" "$T/$m/tx_isp_t33_bin.h" && { echo "t33_bin_sel: mutant $m did not apply"; exit 1; }
	build "$T/$m" "$T/$m/bin" || exit 1
	if "$T/$m/bin" >"$T/$m/log" 2>&1; then
		echo "t33_bin_sel: mutant $m survived"
		exit 1
	fi
	echo "t33_bin_sel: mutant $m killed ($(grep -c FAIL: "$T/$m/log") fails)"
done
echo "t33_bin_sel_1938: PASS"
