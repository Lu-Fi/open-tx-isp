#!/bin/sh
# check_t41_delift_539x.sh [--mutate]   (openimp #539, T41 de-lift batch fableX 2026-12-22)
# isp_irq_handle / isp_irq_thread_handle (stock tx-isp-t41.ko 0xd600 / 0xd6dc), tisp_bcsh_interp_by_ct (0x5cfa4) and
# tisp_ae_api_set_scene_par (0x2b87c) are readable C with typed views.  The irq fan-out and the scene attribute are
# kept equal to stock by the Unicorn oracles tools/ko_emu/oracle_t41_{irq_handle,ae_scene}_539x.py (T41_OEM_KO +
# T41_NOINL_O = tx_isp_t41_recovered.o built with -fno-inline and linked with tx_isp_t41_math.o, python3
# unicorn/pyelftools; else SKIP); tisp_bcsh_interp_by_ct by t41_bcsh_ct_1407_oracle (#1407).
# openimp #1736: ispcore_frame_channel_ir_qbuf takes and releases the channel lock at +0xa8 (the lift locked +0x2a0);
# oracle_t41_ir_qbuf_539x.py.  isp_subdev_init_clks (stock 0x132f8): oracle_t41_init_clks_539x.py, equal to stock
# but for one extra clk_put of a clock whose rate was refused (openimp #1731).
# Source guard: the three functions keep their typed views (no raw offset arithmetic comes back).
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
body() { awk -v s="$2" '$0 == s {p=1} p{print} p&&/^}/{exit}' "$1"; }
src() {
	for sig in 'int32_t isp_irq_handle(int32_t irq_no, void *irq_info_arg)' 'int32_t isp_irq_thread_handle(int32_t irq_no, void *irq_info_arg)' \
		'int64_t tisp_bcsh_interp_by_ct(uint32_t vinum, uint32_t unused1, uint32_t ct_arg, uint32_t unused3, uint32_t force)' \
		'int64_t tisp_ae_api_set_scene_par(uint32_t chan_id, uintptr_t attr_addr)' \
		'int32_t ispcore_frame_channel_ir_qbuf(uintptr_t pad_addr, uintptr_t buf_addr)'; do
		body "$1" "$sig" > "$T/fn.c"
		[ -s "$T/fn.c" ] || { echo "check_t41_delift_539x: not found: $sig"; return 1; }
		if grep -nE '\*\((const )?(u|uint|int)[0-9]+(_t)? \*\)\(\(?[a-z_]+ \+ [0-9]' "$T/fn.c"; then
			echo "check_t41_delift_539x: raw offset access in: $sig"; return 1; fi
	done
	# #1736: fn.c still holds ispcore_frame_channel_ir_qbuf; lock and unlock must name the same lock
	grep -q '__private_spin_lock_irqsave((uint32_t)(uintptr_t)chan->lock, ' "$T/fn.c" && grep -q 'private_spin_unlock_irqrestore(chan->lock, flags);' "$T/fn.c" ||
		{ echo "check_t41_delift_539x: ispcore_frame_channel_ir_qbuf does not lock / unlock chan->lock (+0xa8)"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	sed 's/^    bank->scene_mode = 1;  /    *(uint32_t *)(bank + 1676) = 1;  /' "$f" > "$T/m.c"
	cmp -s "$f" "$T/m.c" && { echo "check_t41_delift_539x: mutant did not apply"; exit 1; }
	src "$T/m.c" >/dev/null && { echo "check_t41_delift_539x: source mutant survived"; exit 1; }
	sed 's/__private_spin_lock_irqsave((uint32_t)(uintptr_t)chan->lock, /__private_spin_lock_irqsave((uint32_t)(uintptr_t)((uint32_t *)chan + 0xa8), /' "$f" > "$T/m.c"
	cmp -s "$f" "$T/m.c" && { echo "check_t41_delift_539x: mutant 2 did not apply"; exit 1; }
	src "$T/m.c" >/dev/null && { echo "check_t41_delift_539x: source mutant 2 survived"; exit 1; }
	echo "check_t41_delift_539x: 2/2 source mutants killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_delift_539x: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
K=$H/../tools/ko_emu
for o in "irq_handle 600 4" "ae_scene 800 5" "ir_qbuf 600 3" "init_clks 600 4"; do
	set -- $o
	out=$(python3 "$K/oracle_t41_$1_539x.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "$2" 2>&1 | tail -1)
	echo "$out" | grep -q ' 0 mismatches.*never run: -$' || { echo "check_t41_delift_539x: oracle FAIL: $out"; exit 1; }
	if [ $mut = 1 ]; then
		k=1
		while [ $k -le "$3" ]; do
			python3 "$K/oracle_t41_$1_539x.py" "$T41_OEM_KO" "$T41_NOINL_O" --n 300 --mutate $k >/dev/null 2>&1 || { echo "check_t41_delift_539x: $1 oracle mutant $k survived"; exit 1; }
			k=$((k + 1))
		done
	fi
	echo "check_t41_delift_539x: ok ($out)"
done
