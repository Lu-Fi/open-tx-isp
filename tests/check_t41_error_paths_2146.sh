#!/bin/sh
# check_t41_error_paths_2146.sh [--mutate]   (openimp #2146, #2147)
# T41 error paths leave nothing half done: a failed STREAMON takes its buffers back, a refused misc device is never
# deregistered, a failed firmware thread start undoes tisp_init (state 2 never reaches the off path).
# Source guard (+ --mutate); model (T41_NOINL_O, unicorn/pyelftools; else SKIP): tools/ko_emu/model_t41_error_paths_2146.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
no() { echo "check_t41_error_paths_2146: $1"; return 1; }
src() {
	awk '/^int t41_frame_channel_streamon_clean\(/{p=1} p{print} p&&/^}/{exit}' "$1" | tr -d '\n' > "$T/s"
	grep -q 'if (ret) {[^}]*__vb2_queue_cancel((void \*)&ch->queue_type);[^}]*return ret;' "$T/s" || { no "enqueue error must cancel the queue"; return 1; }
	grep -q 'if (link_ret) {[^}]*tx_isp_t41_frame_channel_streamoff(channel);[^}]*return link_ret;' "$T/s" || { no "a failed deferred link must stop the stream"; return 1; }
	awk '/firmware thread start failed/{p=1} p{print} p&&/return -EINVAL;/{exit}' "$1" | tr -d '\n' > "$T/t"
	grep -q '(core + 556) = 0;.*tisp_process_deinit(vinum);.*tisp_disable_tuning();.*tisp_deinit(vinum);.*memset(core + 736 + vinum \* 132, 0, 132);' "$T/t" ||
		{ no "a failed firmware thread start must undo tisp_init"; return 1; }
	awk '/^int32_t isp_core_delete_aisp\(/&&!/;$/{p=1} p{print} p&&/^}/{exit}' "$1" | grep -A1 '^    if (tuning->misc.fops)$' | grep -q misc_deregister || { no "aisp: deregister only a registered device"; return 1; }
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in '/openimp #2147: take back/,+1d' 's/^            tx_isp_t41_frame_channel_streamoff(channel);.*$/            ;/' '/firmware thread start failed/,/return -EINVAL;/{/ tisp_deinit(vinum);/d}' \
		's/^    if (tuning->misc.fops)$/    if (1)/'; do
		sed "$e" "$f" > "$T/m.c"; cmp -s "$f" "$T/m.c" && { no "source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { no "source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_error_paths_2146: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_error_paths_2146: source ok, model SKIP (T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/model_t41_error_paths_2146.py" "$T41_NOINL_O" --n "${N:-300}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches ' || { echo "check_t41_error_paths_2146: model FAIL: $out"; exit 1; }
echo "check_t41_error_paths_2146: ok ($out)"
