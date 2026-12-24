#!/bin/sh
# check_t41_frame_queue_2147.sh [--mutate]   (openimp #2147 A-03, A-13)
# A-03 (beyond vendor): t41_frame_channel_dqbuf_clean unlinks the done list under the channel +0x2e0 spinlock,
#   the lock frame_chan_event appends under (stock DQBUF 0x11320 used +0x230: two locks for one list).
# A-13: QBUF stores the buffer byte +0x4c like stock (sb at 0x11ad4 = 1, 0x11bc8 = 2, 0x11c60 = 0x1e), not words.
# Source guard (+ --mutate source mutants); model (T41_NOINL_O, unicorn/pyelftools):
# tools/ko_emu/model_t41_dqbuf_lock_2147.py; object check (T41_NOINL_O + T41_OBJDUMP / OBJDUMP / mipsel-linux-objdump): QBUF has >= 3 sb and no
# sw at offset 76.  Missing tools: SKIP.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
fn() { awk -v h="$2" 'index($0, h) == 1 {p=1} p{print} p&&/^}/{exit}' "$1"; }
src() {
	fn "$1" 'int t41_frame_channel_dqbuf_clean(void *channel, void __user *user_buf)' > "$T/dq.c"
	fn "$1" 'int t41_frame_channel_qbuf_clean(' > "$T/q.c"
	[ -s "$T/dq.c" ] && [ -s "$T/q.c" ] || { echo "check_t41_frame_queue_2147: QBUF / DQBUF not found"; return 1; }
	grep -q 'done_lock' "$T/dq.c" && { echo "check_t41_frame_queue_2147: DQBUF must not use the +0x230 lock"; return 1; }
	[ "$(grep -c '__private_spin_lock_irqsave((uint32_t)(uintptr_t)&ch->used_lock,' "$T/dq.c")" = 2 ] ||
		{ echo "check_t41_frame_queue_2147: DQBUF done unlink + used append under +0x2e0"; return 1; }
	grep -q '(uint32_t \*)(buffer + 0x4c)' "$T/q.c" && { echo "check_t41_frame_queue_2147: QBUF +0x4c word store (stock sb)"; return 1; }
	for v in '1;	/\* stock 0x11ad4 sb' '2;	/\* stock 0x11bc8 sb' '0x1e;	/\* stock 0x11c60 sb'; do
		grep -q "^    \*(uint8_t \*)(buffer + 0x4c) = $v" "$T/q.c" || { echo "check_t41_frame_queue_2147: QBUF byte +0x4c = $v"; return 1; }
	done
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in 's/(uint8_t \*)(buffer + 0x4c) = 2;/(uint32_t *)(buffer + 0x4c) = 2;/' \
		 '/stock 0x11ad4 sb/d' \
		 's/__private_spin_lock_irqsave((uint32_t)(uintptr_t)\&ch->used_lock,$/__private_spin_lock_irqsave((uint32_t)(uintptr_t)\&ch->done_lock,/' \
		 's/private_spin_unlock_irqrestore(\&ch->used_lock, flags);$/private_spin_unlock_irqrestore(\&ch->done_lock, flags);/'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_frame_queue_2147: source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_frame_queue_2147: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_frame_queue_2147: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_NOINL_O:-}" ]; then echo "check_t41_frame_queue_2147: source ok, model SKIP (T41_NOINL_O)"; exit 0; fi
OD=${T41_OBJDUMP:-${OBJDUMP:-mipsel-linux-objdump}}
if command -v "$OD" >/dev/null 2>&1; then
	"$OD" -d --no-show-raw-insn -j .text.t41_frame_channel_qbuf_clean "$T41_NOINL_O" > "$T/q.s" 2>/dev/null
	sb=$(grep -cE '[[:space:]]sb[[:space:]]+[^,]+,76\(' "$T/q.s"); sw=$(grep -cE '[[:space:]]sw[[:space:]]+[^,]+,76\(' "$T/q.s")
	[ "$sb" -ge 3 ] && [ "$sw" = 0 ] || { echo "check_t41_frame_queue_2147: object QBUF +76 stores sb=$sb sw=$sw (want sb >= 3, sw 0)"; exit 1; }
	obj="object sb76=$sb sw76=0"
else
	obj="object check SKIP (no mipsel objdump)"
fi
if ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then echo "check_t41_frame_queue_2147: source ok, $obj, model SKIP"; exit 0; fi
out=$("$PY" "$H/../tools/ko_emu/model_t41_dqbuf_lock_2147.py" "$T41_NOINL_O" --n "${N:-200}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t41_frame_queue_2147: model FAIL: $out"; exit 1; }
echo "check_t41_frame_queue_2147: ok ($obj; $out)"
