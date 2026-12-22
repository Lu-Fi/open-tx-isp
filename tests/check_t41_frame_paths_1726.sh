#!/bin/sh
# check_t41_frame_paths_1726.sh [--mutate]   (openimp #1726, #539)
# T41 frame_chan_event vs stock tx-isp-t41.ko 0x109f0: an empty queue is not an error (no isp_err3), every event
# stores lastaddr[channel id], a queue head that is not in state 3 is counted once per pass that is left, a NULL
# event block returns 0 with the stock note.
# Source guard; oracles (T41_OEM_KO + T41_NOINL_O = tx_isp_t41_recovered.o built with -fno-inline, python3
# unicorn/pyelftools; else SKIP): tools/ko_emu/oracle_t41_frame_chan_event_539y.py, and the two that show ours equal
# to stock as it is: oracle_t41_fd_work_539y.py (ispcore_irq_main_fd_work 0x6f3c0), oracle_t41_isp_open_539y.py
# (tx_isp_open 0x12e70); oracle_t41_streamon_539y.py: stock part of ispcore_frame_channel_streamon (0x70604; the
# FIFO priming passes the low byte of the MSCA channel like stock 0x706f0).
# openimp #1727: ispcore_core_ops_init (stock 0x72f68) writes the two bus words (io + 0x1301206c = 0,
# io + 0x13012028 = 0x8840400f) on every enable with valid dimensions (stock 0x733e4, reached from the end of the
# channel format loop 0x7343c too), not only in state 4; oracle_t41_core_init_539y.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^int32_t frame_chan_event\(uintptr_t pad_addr, uint32_t event_code, uintptr_t desc_addr\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_frame_paths_1726: frame_chan_event not found"; return 1; }
	grep -q 'lastaddr\[chan_id\] = dma;' "$T/fn.c" || { echo "check_t41_frame_paths_1726: lastaddr[] is not stored (stock 0x10d48)"; return 1; }
	[ "$(grep -c 'isp_err3++;' "$T/fn.c")" = 1 ] || { echo "check_t41_frame_paths_1726: isp_err3 must count in one place (key not queued, stock 0x10e04)"; return 1; }
	awk '/if \(node == pending_head\) \{/{p=1} p{print} p&&/return 0;/{exit}' "$T/fn.c" > "$T/empty.c"
	grep -q '0x2f4) == 4' "$T/empty.c" || { echo "check_t41_frame_paths_1726: empty queue: the note needs channel state 4 (stock 0x10af4)"; return 1; }
	if grep -q 'isp_err3' "$T/empty.c"; then echo "check_t41_frame_paths_1726: empty queue counts isp_err3 (stock 0x10b28 does not)"; return 1; fi
	awk '/0x48\) != 3\) \{/{p=1} p{print} p&&/continue;/{exit}' "$T/fn.c" > "$T/state.c"
	grep -q 'continue;' "$T/state.c" || { echo "check_t41_frame_paths_1726: a wrong buffer state must go on with the next pass (stock 0x10db4)"; return 1; }
	awk '/if \(!descriptor\) \{/{p=1} p{print} p&&/return/{exit}' "$T/fn.c" | grep -q 'return 0;' || { echo "check_t41_frame_paths_1726: NULL event block must return 0 (stock 0x10ab4)"; return 1; }
	grep -q 'uint32_t fifo = \*(uint8_t \*)(channel + 0x78);' "$1" || { echo "check_t41_frame_paths_1726: streamon FIFO priming must pass the low byte of +0x78 (stock 0x706f0 lbu)"; return 1; }
	awk '/^int64_t ispcore_core_ops_init\(uintptr_t subdev_ptr, uintptr_t init_ptr\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/init.c"
	grep -q '^        if (\*state != 4) {$' "$T/init.c" || { echo "check_t41_frame_paths_1726: core init: the channel format loop must be the state != 4 arm (stock 0x733dc)"; return 1; }
	[ "$(grep -c '^        \*(volatile uint32_t \*)(mips_io_port_base + 0x130120\(6c) = 0\|28) = 0x8840400f\);$' "$T/init.c")" = 2 ] || { echo "check_t41_frame_paths_1726: core init: the two bus words must be written on every enable (stock 0x733e4, #1727)"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in 's/lastaddr\[chan_id\] = dma;/(void)dma;/' \
		 's/^            continue;$/            break;/' \
		 's/0x2f4) == 4)/0x2f4) != 4)/' \
		 's/^        dump_msca_regs();\n        return 0;/&/;/if (!descriptor) {/,/return 0;/s/return 0;/return -EINVAL;/' \
		 '/if (node == pending_head) {/a\        isp_err3++;' \
		 's/uint32_t fifo = \*(uint8_t \*)(channel + 0x78);/uint32_t fifo = *(uint32_t *)(channel + 0x78);/' \
		 's/^        if (\*state != 4) {$/        if (*state == 4) {/' \
		 's/^        \(\*(volatile uint32_t \*)(mips_io_port_base + 0x13012028) = 0x8840400f;\)$/        if (*state == 4) \1/'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_frame_paths_1726: source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_frame_paths_1726: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_frame_paths_1726: $k/$k source mutants killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_frame_paths_1726: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
K=$H/../tools/ko_emu
for o in frame_chan_event:800:8 fd_work:600:6 isp_open:600:5 streamon:500:5 core_init:800:7; do
	n=${o%%:*}; r=${o#*:}; c=${r%%:*}; m=${r#*:}
	out=$(python3 "$K/oracle_t41_${n}_539y.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-$c}" 2>&1 | tail -1)
	echo "$out" | grep -q ' 0 mismatches .*never run: -$' || { echo "check_t41_frame_paths_1726: $n oracle FAIL: $out"; exit 1; }
	if [ $mut = 1 ]; then
		k=1
		while [ $k -le "$m" ]; do
			python3 "$K/oracle_t41_${n}_539y.py" "$T41_OEM_KO" "$T41_NOINL_O" --n 300 --mutate $k >/dev/null 2>&1 || { echo "check_t41_frame_paths_1726: $n oracle mutant $k survived"; exit 1; }
			k=$((k + 1))
		done
	fi
	echo "check_t41_frame_paths_1726: $n oracle ok ($out)"
done
