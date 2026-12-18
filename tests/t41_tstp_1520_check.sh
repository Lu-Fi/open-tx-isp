#!/bin/sh
# openimp #1520: T41 tisp_tstp_reg_cfg = stock tx-isp-t41.ko a7149dfe 0x63d00 (31 pipeline-top writes from
# main_tstp, tail call result returned).  The lifted body wrote a stale a1 to 22 registers (like T40 #142).
# 1) source: tisp_tstp_reg_cfg runs t41_tstp_regs() and writes every entry, no lifted a1 writes left;
# 2) host: t41_tstp_regs() on 4 fixed blocks equals the frozen stock writes (t41_tstp_1520_expected.inc);
# 3) stock oracle (T41_OEM_KO = tx-isp-t41.ko a7149dfe + python3 unicorn/pyelftools): the frozen table is
#    regenerated from the stock code and must be unchanged, else SKIP.
# --mutate: source/header mutations must fail the guard.
set -e
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}
CC=${CC:-cc}; T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
check() {
	b=$(awk '$0 == "int32_t tisp_tstp_reg_cfg(void)" {p=1} p{print} p&&/^}/{exit}' "$1/tx_isp_t41_recovered.c")
	[ -n "$b" ] || { echo "t41_tstp_1520: tisp_tstp_reg_cfg not found"; return 1; }
	echo "$b" | grep -q ', a1)' && { echo "t41_tstp_1520: lifted stale-a1 write left"; return 1; }
	for l in 'n = t41_tstp_regs(p, reg, val);' 'ret = system_reg_write(reg[i], val[i]);' 'return ret;'; do
		echo "$b" | grep -qF "$l" || { echo "t41_tstp_1520: tisp_tstp_reg_cfg lacks: $l"; return 1; }
	done
	$CC -std=c99 -O2 -Wall -Wextra -Werror -I"$1" -I"$H" -o "$T/h" "$H/t41_tstp_1520_host.c" || { echo "t41_tstp_1520: host build"; return 1; }
	"$T/h"
}
check "$D" || { echo "t41_tstp_1520: FAIL"; exit 1; }
if [ "$1" = "--mutate" ]; then
	mkdir -p "$T/d"; cp "$D/tx_isp_t41_tstp.h" "$D/tx_isp_t41_recovered.c" "$T/d/"
	k=0
	for m in 'tx_isp_t41_recovered.c@ret = system_reg_write(reg[i], val[i]);@ret = system_reg_write(reg[i], val[0]);' \
		 'tx_isp_t41_tstp.h@((t41_tstp_h(p, 12) << 16) & 0x70000)@((t41_tstp_h(p, 12) << 16) & 0xf0000)' \
		 'tx_isp_t41_tstp.h@T41_TSTP_PUT(16, t41_tstp_w(p, 34));@T41_TSTP_PUT(16, t41_tstp_w(p, 36));' \
		 'tx_isp_t41_tstp.h@T41_TSTP_PUT(80 + 4 * i, t41_tstp_w(p, 78 + 4 * i));@T41_TSTP_PUT(80 + 4 * i, t41_tstp_w(p, 82 + 4 * i));' \
		 'tx_isp_t41_tstp.h@T41_TSTP_PUT(168, t41_tstp_h(p, 152) & 3);@T41_TSTP_PUT(168, t41_tstp_h(p, 152) & 1);'; do
		f=${m%%@*}; r=${m#*@}; from=${r%%@*}; to=${r#*@}
		python3 -c 'import sys; p, a, b = sys.argv[1:4]; s = open(p).read(); open(p, "w").write(s.replace(a, b, 1))' "$T/d/$f" "$from" "$to"
		cmp -s "$D/$f" "$T/d/$f" && { echo "t41_tstp_1520: mutation did not apply: $from"; exit 1; }
		check "$T/d" >/dev/null 2>&1 && { echo "t41_tstp_1520: mutation survived: $from"; exit 1; }
		cp "$D/$f" "$T/d/$f"; k=$((k + 1))
	done
	echo "t41_tstp_1520: $k/5 mutations caught"
fi
if [ -r "${T41_OEM_KO:-}" ] && python3 -c 'import unicorn, elftools' 2>/dev/null; then
	python3 "$H/../tools/ko_emu/oracle_t41_tstp_1520.py" "$T41_OEM_KO" --emit > "$T/exp.inc"
	cmp -s "$T/exp.inc" "$H/t41_tstp_1520_expected.inc" || { echo "t41_tstp_1520: FAIL frozen table differs from the stock code"; exit 1; }
	echo "t41_tstp_1520: frozen table equals the stock code"
else
	echo "t41_tstp_1520: stock oracle SKIP (T41_OEM_KO / unicorn)"
fi
echo "t41_tstp_1520: PASS"
