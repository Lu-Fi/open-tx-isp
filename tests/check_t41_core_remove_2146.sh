#!/bin/sh
# check_t41_core_remove_2146.sh [--mutate]   (openimp #2146 A-04)
# T41 tx_isp_core_remove clears ispcore_sd (when it is this subdev) and cancels main_fs_work, main_fd_work and
# t41_native_awb_work before tx_isp_subdev_deinit (free_irq + iounmap) and kfree(core): a work queued by the last
# frame IRQ no longer runs on the unmapped ISP / freed core.  Beyond vendor (stock 0x750c4 has no cancel).
# Source guard (+ --mutate source mutants); model (T41_NOINL_O, unicorn/pyelftools; else SKIP):
# tools/ko_emu/model_t41_core_remove_2146.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^int tx_isp_core_remove\(struct platform_device \*pdev\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_core_remove_2146: tx_isp_core_remove not found"; return 1; }
	awk '/^	if \(READ_ONCE\(ispcore_sd\) == \(uint32_t\)\(uintptr_t\)module\)$/{a=1; next}
	     a==1&&/^		WRITE_ONCE\(ispcore_sd, 0\);$/{a=2; next}
	     a==2&&/^	cancel_work_sync\(\(struct work_struct \*\)\(void \*\)main_fs_work\);$/{b++}
	     a==2&&/^	cancel_work_sync\(&main_fd_work\);$/{b++}
	     a==2&&/^	cancel_work_sync\(&t41_native_awb_work\);$/{b++}
	     /^	tx_isp_subdev_deinit\(module\);$/{if (a==2 && b==3) print "ok"; exit}' "$T/fn.c" | grep -q ok ||
		{ echo "check_t41_core_remove_2146: ispcore_sd = 0 and the three work cancels must come before tx_isp_subdev_deinit"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in 's/^		WRITE_ONCE(ispcore_sd, 0);$/		(void)0;/' \
		 '/READ_ONCE(ispcore_sd) == /,/tx_isp_subdev_deinit(module)/{/cancel_work_sync(&main_fd_work);/d}' \
		 '/READ_ONCE(ispcore_sd) == /,/tx_isp_subdev_deinit(module)/{/cancel_work_sync(&t41_native_awb_work);/d}' \
		 's/^	if (READ_ONCE(ispcore_sd) == (uint32_t)(uintptr_t)module)$/	if (READ_ONCE(ispcore_sd) != (uint32_t)(uintptr_t)module)/'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_core_remove_2146: source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_core_remove_2146: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_core_remove_2146: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_core_remove_2146: source ok, model SKIP (T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/model_t41_core_remove_2146.py" "$T41_NOINL_O" --n "${N:-400}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t41_core_remove_2146: model FAIL: $out"; exit 1; }
echo "check_t41_core_remove_2146: ok ($out)"
