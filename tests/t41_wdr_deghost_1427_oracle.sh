#!/bin/sh
# t41_wdr_deghost_1427_oracle.sh: openimp #1427 in Unicorn (tools/ko_emu/oracle_t41_wdr_deghost_1427.py): vendor
# tx-isp-t41.ko Tiziano_wdr_deghost_fpga (0x39e74, with its helpers) vs ours (driver/t41/tx_isp_t41_wdr_deghost.h),
# N cases (default 2000) incl. the WDR blocks of the T41 tuning bins (T41_BINS dir, else random blocks only),
# full vendor coverage.  Needs T41_OEM_KO, T41_RECOVERED_O (tx_isp_t41_recovered.o of this tree, Kbuild flags) and
# python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t41_wdr_deghost_1427_oracle: SKIP (T41_OEM_KO / T41_RECOVERED_O / python3 unicorn+pyelftools missing)"
	[ -z "${T41_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
python3 "$H/../tools/ko_emu/oracle_t41_wdr_deghost_1427.py" "$T41_OEM_KO" "$T41_RECOVERED_O" --n "${N:-2000}" \
	${T41_BINS:+--bins "$T41_BINS"} --quiet || { echo "t41_wdr_deghost_1427_oracle: FAIL"; exit 1; }
echo "t41_wdr_deghost_1427_oracle: ok"
