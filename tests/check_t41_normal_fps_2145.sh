#!/bin/sh
# check_t41_normal_fps_2145.sh [--mutate]   (openimp #2145)
# T41 sensor_get_normal_fps like stock tx-isp-t41.ko 0x12a30: Q8 of the packed fps word num << 16 | den at
# g_ispcore + 0x178 + ch * 0x60 (two divu 0x12a54 / 0x12a68, andi 0xffff); the old lift added the core pointer to
# the numerator and never divided.  den 0 gives 0 (XBurst2 divu lo 0, #1501).
# Source guard (+ --mutate source mutants); oracle (T41_OEM_KO + T41_NOINL_O, unicorn/pyelftools; else SKIP):
# tools/ko_emu/oracle_t41_normal_fps_2145.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^uint32_t sensor_get_normal_fps\(uintptr_t state\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_normal_fps_2145: sensor_get_normal_fps not found"; return 1; }
	grep -q '^    uint32_t num = fps >> 16, den = fps & 0xffff;$' "$T/fn.c" || { echo "check_t41_normal_fps_2145: num / den split (stock 0x12a4c / 0x12a50)"; return 1; }
	grep -q '^    if (!den)$' "$T/fn.c" || { echo "check_t41_normal_fps_2145: den 0 must give 0 without a C division (XBurst2 divu, #1501)"; return 1; }
	grep -q '^    return (((num / den) << 8) + (((num % den) << 8) / den)) & 0xffff;$' "$T/fn.c" || { echo "check_t41_normal_fps_2145: Q8 formula (stock 0x12a54..0x12a78)"; return 1; }
	if grep -q 'core) <<' "$T/fn.c"; then echo "check_t41_normal_fps_2145: the core pointer is added to the numerator"; return 1; fi
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in 's/^    uint32_t num = fps >> 16, den = fps & 0xffff;$/    uint32_t num = fps \& 0xffff, den = fps >> 16;/' \
		 '/^    if (!den)$/{N;d}' \
		 's/) & 0xffff;$/) \& 0xff00;/'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_normal_fps_2145: source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_normal_fps_2145: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_normal_fps_2145: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_normal_fps_2145: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/oracle_t41_normal_fps_2145.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-3000}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches.*never run: -$' || { echo "check_t41_normal_fps_2145: oracle FAIL: $out"; exit 1; }
echo "check_t41_normal_fps_2145: ok ($out)"
