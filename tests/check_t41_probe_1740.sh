#!/bin/sh
# check_t41_probe_1740.sh [--mutate]   (openimp #1740, #539: T41 de-lift batch fableAB 2026-12-22)
# T41 tx_isp_probe (stock tx-isp-t41.ko 0x16e7c) is readable C with named device-block offsets.  A refused misc
# device "tx-isp" ends the probe like stock (0x16ff4 bgez: message line 2926, -ENOENT, module deinit, platform
# unregister, free); the lift had dropped that branch and went on without /dev/tx-isp.
# Source guard; oracle (T41_OEM_KO + T41_NOINL_O = tx_isp_t41_recovered.o built with -fno-inline, python3
# unicorn/pyelftools; else SKIP): tools/ko_emu/oracle_t41_probe_539ab.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^int tx_isp_probe\(struct platform_device \*pdev\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_probe_1740: tx_isp_probe not found"; return 1; }
	grep -A1 '^    ret = private_misc_register(misc);$' "$T/fn.c" | grep -q '^    if (ret < 0) {$' ||
		{ echo "check_t41_probe_1740: the misc_register result is not tested (stock 0x16ff4 bgez)"; return 1; }
	grep -A3 '^    if (ret < 0) {$' "$T/fn.c" | grep -q '^        goto deinit_module;$' && grep -q '^        ret = -ENOENT;$' "$T/fn.c" ||
		{ echo "check_t41_probe_1740: a refused misc device does not end the probe with -ENOENT and the module deinit"; return 1; }
	if grep -nE '\(\(?char \*\)\(?ispdev\)? \+ 0x' "$T/fn.c"; then echo "check_t41_probe_1740: raw device-block offset in tx_isp_probe"; return 1; fi
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	n=0
	sed 's/^    if (ret < 0) {$/    if (0) {/' "$f" > "$T/m1.c"
	sed 's/^        ret = -ENOENT;$/        ret = -EBUSY;/' "$f" > "$T/m2.c"
	sed 's/^    misc = &T41_ISPDEV_AT(ispdev, T41_ISPDEV_MISC, struct miscdevice);$/    misc = (struct miscdevice *)((char *)ispdev + 0xc);/' "$f" > "$T/m3.c"
	for m in 1 2 3; do
		cmp -s "$f" "$T/m$m.c" && { echo "check_t41_probe_1740: source mutant $m did not apply"; exit 1; }
		src "$T/m$m.c" >/dev/null && { echo "check_t41_probe_1740: source mutant $m survived"; exit 1; }
		n=$((n + 1))
	done
	echo "check_t41_probe_1740: $n/3 source mutants killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_probe_1740: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
K=$H/../tools/ko_emu
out=$(python3 "$K/oracle_t41_probe_539ab.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-800}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches; .*never run: -$' || { echo "check_t41_probe_1740: oracle FAIL: $out"; exit 1; }
if [ $mut = 1 ]; then
	for k in 1 2 3 4 5 6 7 8 9; do
		python3 "$K/oracle_t41_probe_539ab.py" "$T41_OEM_KO" "$T41_NOINL_O" --n 120 --mutate $k >/dev/null 2>&1 || { echo "check_t41_probe_1740: oracle mutant $k survived"; exit 1; }
	done
fi
echo "check_t41_probe_1740: oracle ok ($out)"
