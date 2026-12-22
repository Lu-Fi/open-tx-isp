#!/bin/sh
# check_t41_mipi_on_1745.sh [--mutate]   (openimp #1745, #539: T41 de-lift batch fableAB 2026-12-22)
# T41 mipi_phy_stream_on (stock tx-isp-t41.ko 0x7634, mipi_phy_stream_on.constprop.3): the channel state is compared
# signed (0x76c4 slti) and the settle time is the stock arithmetic (32-bit product, signed divide by 2000, unsigned
# clamp to 255; 0x782c..0x784c).  The sensor bus attribute and the CSI device fields have names.
# Source guard; oracle (T41_OEM_KO + T41_NOINL_O = tx_isp_t41_recovered.o built with -fno-inline, python3
# unicorn/pyelftools; else SKIP): tools/ko_emu/oracle_t41_mipi_on_539ab.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^int32_t mipi_phy_stream_on\(const void \*csi_arg, int32_t \*stream\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_mipi_on_1745: mipi_phy_stream_on not found"; return 1; }
	grep -q '^    if ((int32_t)state < 2 || !enable)' "$T/fn.c" || { echo "check_t41_mipi_on_1745: the channel state is not compared signed (stock 0x76c4 slti)"; return 1; }
	grep -q '^        settle = (uint32_t)((int32_t)(115 \* attr->clock) / 2000 + 4);$' "$T/fn.c" ||
		{ echo "check_t41_mipi_on_1745: the settle time is not the stock signed divide (0x7838)"; return 1; }
	if grep -nE '\(attr \+ 0x|\(csi \+ 0x1[89]' "$T/fn.c"; then echo "check_t41_mipi_on_1745: raw attribute / CSI offset in mipi_phy_stream_on"; return 1; fi
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	n=0
	sed 's/^    if ((int32_t)state < 2 || !enable)/    if (state < 2 || !enable)/' "$f" > "$T/m1.c"
	sed 's|^        settle = (uint32_t)((int32_t)(115 \* attr->clock) / 2000 + 4);$|        settle = (115 * attr->clock) / 2000 + 4;|' "$f" > "$T/m2.c"
	for m in 1 2; do
		cmp -s "$f" "$T/m$m.c" && { echo "check_t41_mipi_on_1745: source mutant $m did not apply"; exit 1; }
		src "$T/m$m.c" >/dev/null && { echo "check_t41_mipi_on_1745: source mutant $m survived"; exit 1; }
		n=$((n + 1))
	done
	echo "check_t41_mipi_on_1745: $n/2 source mutants killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_mipi_on_1745: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
K=$H/../tools/ko_emu
out=$(python3 "$K/oracle_t41_mipi_on_539ab.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-800}" 2>&1 | tail -1)
echo "$out" | grep -q ', 0 mismatches; .*returns: -$' || { echo "check_t41_mipi_on_1745: oracle FAIL: $out"; exit 1; }
if [ $mut = 1 ]; then
	for k in 1 2 3 4 5 6 7 8; do
		python3 "$K/oracle_t41_mipi_on_539ab.py" "$T41_OEM_KO" "$T41_NOINL_O" --n 200 --mutate $k >/dev/null 2>&1 || { echo "check_t41_mipi_on_1745: oracle mutant $k survived"; exit 1; }
	done
fi
echo "check_t41_mipi_on_1745: oracle ok ($out)"
