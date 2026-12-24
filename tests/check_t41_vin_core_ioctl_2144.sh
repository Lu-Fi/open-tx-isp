#!/bin/sh
# check_t41_vin_core_ioctl_2144.sh [--mutate]   (openimp #2144)
# T41 VIN core ops ioctl like stock tx-isp-t41.ko: vin_subdev_core_ops +0x20 (.data 0x1194) points at the VIN-unit
# twin of vic_core_ops_ioctl (0x5480: only 0x1000000, forwarded to core->init of the active sensor), not at the VIC
# handler 0x2fa4 (the GPIO events 0x100000c ran twice through tx_isp_notify).
# Source guard (+ --mutate source mutants); oracle (T41_OEM_KO + T41_NOINL_O, unicorn/pyelftools; else SKIP):
# tools/ko_emu/oracle_t41_vin_core_ioctl_2144.py (function vs stock 0x5480 + the patched ops tables).
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	grep -q '^    \*(const void \*\*)((char \*)vin_subdev_core_ops + 0x20) = (const void \*)&vin_core_ops_ioctl;' "$1" ||
		{ echo "check_t41_vin_core_ioctl_2144: vin_subdev_core_ops +0x20 must be vin_core_ops_ioctl (stock .data 0x1194 -> 0x5480)"; return 1; }
	grep -q '^    \*(const void \*\*)((char \*)vic_core_ops + 0x20) = (const void \*)&vic_core_ops_ioctl;' "$1" ||
		{ echo "check_t41_vin_core_ioctl_2144: vic_core_ops +0x20 must stay vic_core_ops_ioctl (stock 0x1048 -> 0x2fa4)"; return 1; }
	awk '/^int32_t vin_core_ops_ioctl\(uintptr_t vin_addr, uint32_t cmd, uintptr_t arg_addr\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_vin_core_ioctl_2144: vin_core_ops_ioctl not found"; return 1; }
	grep -q '^    if (cmd != 0x1000000 || arg\[1\] >= 3)$' "$T/fn.c" || { echo "check_t41_vin_core_ioctl_2144: only 0x1000000 (stock 0x5484)"; return 1; }
	grep -q 'vin_addr + 284 + arg\[1\]' "$T/fn.c" || { echo "check_t41_vin_core_ioctl_2144: active sensor slot vin + 0x11c (stock 0x5490)"; return 1; }
	grep -q 'core_ops + 4)' "$T/fn.c" || { echo "check_t41_vin_core_ioctl_2144: core->init at +4 (stock 0x54c0)"; return 1; }
	grep -q 'return ret == -ENOIOCTLCMD ? 0 : ret;' "$T/fn.c" || { echo "check_t41_vin_core_ioctl_2144: -ENOIOCTLCMD answer is 0 (stock 0x54dc)"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in 's/(const void \*)&vin_core_ops_ioctl;/(const void *)\&vic_core_ops_ioctl;/' \
		 's/^    if (cmd != 0x1000000 || arg\[1\] >= 3)$/    if (cmd != 0x1000004 || arg[1] >= 3)/' \
		 's/vin_addr + 284 + arg\[1\]/vin_addr + 288 + arg[1]/' \
		 's/core_ops + 4)/core_ops + 8)/' \
		 's/return ret == -ENOIOCTLCMD ? 0 : ret;/return ret;/'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_vin_core_ioctl_2144: source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_vin_core_ioctl_2144: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_vin_core_ioctl_2144: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_vin_core_ioctl_2144: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/oracle_t41_vin_core_ioctl_2144.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-2000}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches.*never run: -$' || { echo "check_t41_vin_core_ioctl_2144: oracle FAIL: $out"; exit 1; }
echo "check_t41_vin_core_ioctl_2144: ok ($out)"
