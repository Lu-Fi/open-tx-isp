#!/bin/sh
# check_t41_reqbufs_2143.sh [--mutate]   (openimp #2143)
# T41 frame channel REQBUFS (t41_frame_channel_reqbufs_clean) like stock frame_channel_unlocked_ioctl 0x11320:
# the new buffers are indexed from the buffer count re-read after __vb2_queue_free (stock 0x116ec / 0x11744 lw +0x218),
# never from the pre-free count (a second REQBUFS(n) without REQBUFS(0) wrote past buffers[64] into the channel),
# and the count becomes the number allocated (stock 0x117d4 sw s1,+0x218).
# Source guard (+ --mutate source mutants); oracle (T41_OEM_KO + T41_NOINL_O, python3 unicorn/pyelftools; else SKIP):
# tools/ko_emu/oracle_t41_reqbufs_2143.py (sequences of 1..4 REQBUFS calls per channel, every vendor branch insn).
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^int t41_frame_channel_reqbufs_clean\(void \*channel, void __user \*user_req\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_reqbufs_2143: t41_frame_channel_reqbufs_clean not found"; return 1; }
	awk '/__vb2_queue_free\(&ch->queue_word, old_count\);/{f=1} f&&/^    base = ch->buffer_count;$/{print "ok"; exit}' "$T/fn.c" | grep -q ok ||
		{ echo "check_t41_reqbufs_2143: the index base must be the count re-read after __vb2_queue_free (stock 0x116ec)"; return 1; }
	if grep -q 'old_count + ' "$T/fn.c"; then echo "check_t41_reqbufs_2143: the pre-free count is used as index base (stock re-reads +0x218)"; return 1; fi
	grep -q '^        buffer->index = base + index;$' "$T/fn.c" || { echo "check_t41_reqbufs_2143: buffer index must be base + i (stock 0x116f8)"; return 1; }
	grep -q '^        ch->buffers\[base + index\] = buffer;$' "$T/fn.c" || { echo "check_t41_reqbufs_2143: slot must be buffers[base + i] (stock 0x11744)"; return 1; }
	grep -q '^    ch->buffer_count = allocated;' "$T/fn.c" || { echo "check_t41_reqbufs_2143: count must be the number allocated (stock 0x117d4)"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in 's/^    base = ch->buffer_count;$/    base = old_count;/' \
		 's/^    ch->buffer_count = allocated;/    ch->buffer_count = old_count + allocated;/' \
		 's/^        buffer->index = base + index;$/        buffer->index = old_count + index;/' \
		 's/^        ch->buffers\[base + index\] = buffer;$/        ch->buffers[old_count + index] = buffer;/'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_reqbufs_2143: source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_reqbufs_2143: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_reqbufs_2143: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_reqbufs_2143: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}${T41_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/oracle_t41_reqbufs_2143.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-400}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches .*never run: -$' || { echo "check_t41_reqbufs_2143: oracle FAIL: $out"; exit 1; }
echo "check_t41_reqbufs_2143: ok ($out)"
