#!/bin/sh
# openimp #1956 (B-05): T10/T20 IQ bin validator on a 32-bit "unsigned long" build (the target width; the plain
# host test is 64 bit): rows * cols * width must not wrap, the night header must carry the day dims (the loader
# steps over the night table with the day size).  --mutate restores each old form and must fail.  Our own check.
set -e
d=$(cd "$(dirname "$0")" && pwd)
H=$d/../driver/t20/sdk/source/apical-isp/tx-isp-param-validate.h
CC=${HOSTCC:-cc}
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
run() { # header, -D flags
	h=$1; shift
	$CC -O1 -w "$@" -DTXP_HDR="\"$h\"" -o "$w/t" "$d/tx_isp_t20_param_validate_test.c" && "$w/t"
}
run "$H"
run "$H" -DTXP_TARGET32
if [ "$1" = "--mutate" ]; then
	n=0
	mut() { # name, perl expression
		perl -0pe "$2" "$H" > "$w/m.h"
		cmp -s "$H" "$w/m.h" && { echo "FAIL: mutant $1 did not change the source"; exit 1; }
		if run "$w/m.h" -DTXP_TARGET32 > "$w/m.log" 2>&1; then echo "FAIL: mutant $1 passes"; exit 1; fi
		n=$((n + 1))
	}
	mut product32 's/if \(rc && d > \(half - v->lt_size\) \/ rc\)\n\t\t\treturn -1;\n\t\tsize = rc \* d;/size = rc * d;\n\t\tif (size > half - v->lt_size)\n\t\t\treturn -1;/'
	mut no_night 's/(if \(txp_rd16\(buf \+ off \+ v->lt_size \+ size \+ v->lt_dims \+ d\) !=\n\t\t\t    txp_rd16\(buf \+ off \+ v->lt_dims \+ d\)\)\n\t\t\t\treturn -1;)/if (0) return -1;/'
	mut night_rows_only 's/for \(d = 0; d < 6; d \+= 2\)/for (d = 2; d < 6; d += 2)/'
	echo "check_t20_param_validate_1956: $n mutants die"
fi
