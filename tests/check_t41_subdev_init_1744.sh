#!/bin/sh
# check_t41_subdev_init_1744.sh [--mutate]   (openimp #1744, #539: T41 de-lift batch fableAB 2026-12-22)
# T41 tx_isp_subdev_init (stock tx-isp-t41.ko 0x163c8) is readable C with typed views (descriptor, pad, sub device).
# The way to a 0 return is equal to stock: the pads are counted on top of the counters of the sub device, and only
# type 1 pads get an input pad entry.  Ours on purpose (#1744): the failure cleanup, three windows at most, NULL
# checks, input pads without an output pad.
# Source guard; oracle (T41_OEM_KO + T41_NOINL_O = tx_isp_t41_recovered.o built with -fno-inline, python3
# unicorn/pyelftools; else SKIP): tools/ko_emu/oracle_t41_subdev_init_539ab.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^int tx_isp_subdev_init\(struct platform_device \*pdev, void \*sd, void \*ops\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_subdev_init_1744: tx_isp_subdev_init not found"; return 1; }
	grep -q '^			dev->num_outpads++;$' "$T/fn.c" && grep -q '^			dev->num_inpads++;$' "$T/fn.c" && ! grep -qE 'num_(out|in)pads = ' "$T/fn.c" ||
		{ echo "check_t41_subdev_init_1744: the pad counters are not counted up in place (stock 0x16784)"; return 1; }
	grep -q '^			if (desc->pads\[i\].type != 1)$' "$T/fn.c" ||
		{ echo "check_t41_subdev_init_1744: input pad entries are not limited to type 1 (stock 0x169a4)"; return 1; }
	if grep -nE '\(\(?(unsigned )?char \*\)\(?sd\)? \+ 0x' "$T/fn.c"; then echo "check_t41_subdev_init_1744: raw sub device offset in tx_isp_subdev_init"; return 1; fi
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	n=0
	sed 's/^			dev->num_outpads++;$/			dev->num_outpads = 1;/' "$f" > "$T/m1.c"
	sed 's/^			if (desc->pads\[i\].type != 1)$/			if (desc->pads[i].type == 2)/' "$f" > "$T/m2.c"
	sed 's/^	dev->ops = ops;$/	*(void **)((char *)sd + 0xfc) = ops;/' "$f" > "$T/m3.c"
	for m in 1 2 3; do
		cmp -s "$f" "$T/m$m.c" && { echo "check_t41_subdev_init_1744: source mutant $m did not apply"; exit 1; }
		src "$T/m$m.c" >/dev/null && { echo "check_t41_subdev_init_1744: source mutant $m survived"; exit 1; }
		n=$((n + 1))
	done
	echo "check_t41_subdev_init_1744: $n/3 source mutants killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_subdev_init_1744: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
K=$H/../tools/ko_emu
out=$(python3 "$K/oracle_t41_subdev_init_539ab.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-800}" 2>&1 | tail -1)
echo "$out" | grep -q ', 0 mismatches; .*vendor insns run 420/420$' || { echo "check_t41_subdev_init_1744: oracle FAIL: $out"; exit 1; }
if [ $mut = 1 ]; then
	for k in 1 2 3 4 5 6 7 8; do
		python3 "$K/oracle_t41_subdev_init_539ab.py" "$T41_OEM_KO" "$T41_NOINL_O" --n 150 --mutate $k >/dev/null 2>&1 || { echo "check_t41_subdev_init_1744: oracle mutant $k survived"; exit 1; }
	done
fi
echo "check_t41_subdev_init_1744: oracle ok ($out)"
