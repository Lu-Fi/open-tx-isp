#!/bin/sh
# T32/T33 LCE MXU bracket only around the MXU2 v4 groups (openimp #1322 B10-01): t32_lcebr_1322_host.c on the
# driver header must pass, every mutant must fail (a mutant that does not build is an error).
# Usage: check_t32_lcebr_1322.sh [driver dir]
D=${1:-$(dirname "$0")/../driver}
H=$(dirname "$0")
CC=${CC:-cc}
B=$D/t32/tx_isp_t32_blkirq.h
[ -f "$B" ] || { echo "usage: $0 [driver dir]" >&2; exit 2; }
T=$(mktemp -d /tmp/t32lcebr.XXXXXX) || exit 1
trap 'rm -rf "$T"' EXIT
build() { $CC -O1 -fno-pie -Wall -Wextra -Werror -Wno-unused-function -I"$H/t32_oracle" -I"$1" "$H/t32_lcebr_1322_host.c" "$H/t32_oracle/env.c" -no-pie -o "$2" 2>"$2.err"; }
build "$D/t32" "$T/ok" || { echo "t32_lcebr_1322: build FAIL"; head -5 "$T/ok.err"; exit 1; }
"$T/ok" || { echo "t32_lcebr_1322: FAIL"; exit 1; }
n=0
mut() { # <name> <sed>
	n=$((n + 1))
	mkdir -p "$T/m$n"
	cp "$D"/t32/*.h "$T/m$n/"
	sed "$2" "$B" >"$T/m$n/tx_isp_t32_blkirq.h"
	cmp -s "$B" "$T/m$n/tx_isp_t32_blkirq.h" && { echo "t32_lcebr_1322: mutant $1 did not apply"; exit 1; }
	build "$T/m$n" "$T/m$n/bin" || { echo "t32_lcebr_1322: mutant $1 does not build"; exit 1; }
	"$T/m$n/bin" >"$T/m$n/log" 2>&1 && { echo "t32_lcebr_1322: mutant $1 survived"; exit 1; }
	echo "t32_lcebr_1322: mutant $1 killed"
}
mut old-bracket 's/^static void t32_blk_mxu_begin(u32 zero) { (void)zero; }/static void t32_blk_mxu_begin(u32 zero) { (void)zero; if (t32_blk.mx \&\& t32_blk.ops->mxu_begin) t32_blk.ops->mxu_begin(); }/'
mut v4-no-mx-check 's/	bool mx = t32_blk.mx \&\& t32_blk.ops->mxu_begin \&\& t32_blk.ops->mxu_end;/	bool mx = t32_blk.ops->mxu_begin \&\& t32_blk.ops->mxu_end;/'
mut v4-no-begin '/^static void t32_blk_soft_v4(/,/^}/{0,/		t32_blk.ops->mxu_begin();/s/		t32_blk.ops->mxu_begin();/		(void)0;/}'
mut v4-no-end '/^static void t32_blk_soft_v4(/,/^}/{0,/		t32_blk.ops->mxu_end();/s/		t32_blk.ops->mxu_end();/		(void)0;/}'
mut t41-bracket '/^static void t32_blk_soft_t41(/,/^}/s/	t32_lce_t41(par, w, update, \&t32_blk_t41_ops);/	if (t32_blk.ops->mxu_begin) {\n		t32_blk.ops->mxu_begin();\n	}\n	t32_lce_t41(par, w, update, \&t32_blk_t41_ops);\n	if (t32_blk.ops->mxu_end) {\n		t32_blk.ops->mxu_end();\n	}/'
echo "t32_lcebr_1322: PASS ($n mutants killed)"
