#!/bin/sh
# check_t41_bounded_2161.sh [--mutate]   (openimp #2161, #2160)
# T41: no wait without an end in stop, WDR and debug-node paths, no deadlock between /proc/t41_awb_dump and the AWB
# de-init, RAW data type range.  Source guard (+ --mutate); model (T41_NOINL_O, unicorn/pyelftools; else SKIP):
# tools/ko_emu/model_t41_bounded_2161.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c; a=$D/tx_isp_t41_awb_runtime.inc
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
fn() { awk -v h="$2" 'index($0,h)&&/^[a-z]/&&!/;$/&&!/;.*\/\*/{p=1} p{print} p&&/^}/{exit}' "$1" | tr -d '\n\t'; }
no() { echo "check_t41_bounded_2161: $1"; return 1; }
src() {
	fn "$1" ' tisp_channel_main_stop(' | grep -q 'time_after_eq(jiffies, deadline)) {[^}]*break; *}' || { no "main_stop: the wait for the running frame must end"; return 1; }
	fn "$1" ' tisp_s_wdr_en(' | grep -q 'for (i = 0; !(system_reg_read(0x204) & 1); i++) {if (i == 100000) {[^}]*break;}' || { no "wdr_en: the idle poll must end"; return 1; }
	x=$(fn "$1" ' t41_proc_ivdc_writel(')
	echo "$x" | grep -q 'wait_for_completion_interruptible_timeout(&dev->done, 2 \* HZ);.*snap->request = 0;.*dma_free_coherent' || { no "snapyuv: bounded wait, request withdrawn before the buffer is freed"; return 1; }
	echo "$x" | grep -q 'if (!va || !pa)' || { no "snapyuv: an empty ispmem pool gives pa 0"; return 1; }
	x=$(fn "$1" ' t41_isp_save_cmd_set(')
	echo "$x" | grep -q 'while (saveflag)' && { no "savenv12: wait without an end"; return 1; }
	echo "$x" | grep -q '(uint64_t)size \* savenum > 940000000U' || { no "savenv12: size * savenum wraps at 32 bit"; return 1; }
	fn "$2" ' t41_native_awb_deinit(' | grep -q 'mutex_unlock(&t41_native_awb_lock);.*remove_proc_entry("t41_awb_dump",NULL);' || { no "remove_proc_entry must run outside the AWB mutex"; return 1; }
}
src "$f" "$a" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in '/after 2 s, stopped anyway/,/break;/{s/break;/deadline = jiffies + HZ;/}' 's/if (i == 100000) {/if (0) {/' 's/^		if (!va || !pa) {/		if (!va) {/' \
		's/wait_for_completion_interruptible_timeout(&dev->done, 2 \* HZ)/wait_for_completion_interruptible(\&dev->done)/' '/^		snap->request = 0;$/d' \
		's/(uint64_t)size \* savenum/size * savenum/' 's/^    if (dump) { remove_proc_entry("t41_awb_dump",NULL); vfree(dump); }$//'; do
		sed "$e" "$f" > "$T/m.c"; sed "$e" "$a" > "$T/m.i"
		cmp -s "$f" "$T/m.c" && cmp -s "$a" "$T/m.i" && { no "source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" "$T/m.i" >/dev/null && { no "source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_bounded_2161: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_bounded_2161: source ok, model SKIP (T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/model_t41_bounded_2161.py" "$T41_NOINL_O" --n "${N:-200}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches ' || { echo "check_t41_bounded_2161: model FAIL: $out"; exit 1; }
echo "check_t41_bounded_2161: ok ($out)"
