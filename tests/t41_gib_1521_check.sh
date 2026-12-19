#!/bin/sh
# openimp #1521: T41 tisp_gib_write_reg = stock tx-isp-t41.ko a7149dfe 0x32e48 (mode 0 all, 1 ctrl, 2 0x8030..,
# 3 LUT only; LUT loop writes curve entry i; returns 0).  The lifted loop read entry i+1 of the first curve.
# 1) host: the function cut from tx_isp_t41_recovered.c on 16 fixed cases equals the frozen stock write logs;
# 2) stock oracle (T41_OEM_KO + python3 unicorn/pyelftools): the frozen table is regenerated from the stock code
#    and must be unchanged, else SKIP.  --mutate: source mutations must fail the host check.
set -e
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}
CC=${CC:-cc}; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
check() {
	awk '/^\/\* WHOLE_DRIVER_CANDIDATE fn_0000000000032e08 /{p=1} p{print} p&&/^#undef T41_GIB_H$/{exit}' "$1/tx_isp_t41_recovered.c" > "$T/cut.c"
	grep -q '^int32_t tisp_gib_write_reg(uint32_t channel, uint32_t mode)$' "$T/cut.c" || { echo "t41_gib_1521: tisp_gib_write_reg not found"; return 1; }
	$CC -std=gnu99 -O2 -Wall -Wextra -Werror -Wno-unused-function -I"$H" -DT41_GIB_CUT="\"$T/cut.c\"" -o "$T/h" "$H/t41_gib_1521_host.c" || { echo "t41_gib_1521: host build"; return 1; }
	"$T/h"
}
check "$D" || { echo "t41_gib_1521: FAIL"; exit 1; }
if [ "$1" = "--mutate" ]; then
	mkdir -p "$T/d"; cp "$D/tx_isp_t41_recovered.c" "$T/d/"; k=0
	for m in 't = T41_GIB_LUT() + 2 * i;@t = T41_GIB_LUT() + 2 * (i + 1);' \
		 'if (mode == 0 || mode == 2) {@if (mode == 2) {' \
		 'T41_GIB_PAIR(216, 206, 0xfff)@T41_GIB_PAIR(216, 206, 0x3ff)' \
		 '((T41_GIB_B(p, 806) << 12) & 0x1000)@((T41_GIB_B(p, 806) << 12) & 0x3000)' \
		 '    system_reg_write(0x50160, 0x1f0102);@    system_reg_write(0x50160, 0x1f0101);'; do
		r=${m#*@}; from=${m%%@*}; to=$r
		python3 -c 'import sys; p, a, b = sys.argv[1:4]; s = open(p).read(); open(p, "w").write(s.replace(a, b, 1))' "$T/d/tx_isp_t41_recovered.c" "$from" "$to"
		cmp -s "$D/tx_isp_t41_recovered.c" "$T/d/tx_isp_t41_recovered.c" && { echo "t41_gib_1521: mutation did not apply: $from"; exit 1; }
		check "$T/d" >/dev/null 2>&1 && { echo "t41_gib_1521: mutation survived: $from"; exit 1; }
		cp "$D/tx_isp_t41_recovered.c" "$T/d/"; k=$((k + 1))
	done
	echo "t41_gib_1521: $k/5 mutations caught"
fi
if [ -r "${T41_OEM_KO:-}" ] && python3 -c 'import unicorn, elftools' 2>/dev/null; then
	python3 "$H/../tools/ko_emu/oracle_t41_gib_1521.py" "$T41_OEM_KO" --emit > "$T/exp.inc"
	cmp -s "$T/exp.inc" "$H/t41_gib_1521_expected.inc" || { echo "t41_gib_1521: FAIL frozen table differs from the stock code"; exit 1; }
	echo "t41_gib_1521: frozen table equals the stock code"
else
	echo "t41_gib_1521: stock oracle SKIP (T41_OEM_KO / unicorn)"
fi
echo "t41_gib_1521: PASS"
