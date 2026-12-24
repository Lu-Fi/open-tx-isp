#!/bin/sh
# check_t41_ae_algo_set_2159.sh [--mutate]   (openimp #2159, beyond vendor)
# T41 custom-AE set ioctl (t41_ae_algo_hw_set): after tisp_ae_deinit freed ae_info[ch] (or its state block) a late
# result from a registered library returns -EINVAL instead of running tisp_ae_algo_handle on NULL (stock
# tisp_ae_algo_handle loads ae_info[ch] +4 unchecked).
# Source guard (+ --mutate source mutants); own model (T41_NOINL_O, unicorn/pyelftools; else SKIP):
# tools/ko_emu/model_t41_ae_algo_set_2159.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_vae.h
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^static int t41_ae_algo_hw_set\(u32 \*u\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_ae_algo_set_2159: t41_ae_algo_hw_set not found"; return 1; }
	awk '/t41_kernel_data_ptr\(aei\) \|\| !t41_kernel_data_ptr\(\(void \*\)\(uintptr_t\)aei\[1\]\)\)$/{g=1; next} g{print; exit}' "$T/fn.c" | grep -q 'return -EINVAL;' ||
		{ echo "check_t41_ae_algo_set_2159: ae_info[ch] and its state must be checked (-EINVAL)"; return 1; }
	awk '/t41_kernel_data_ptr\(aei\)/{g=1} /vae_tisp_ae_algo_handle/{print g ? "ok" : "late"; exit}' "$T/fn.c" | grep -q ok ||
		{ echo "check_t41_ae_algo_set_2159: the check must come before tisp_ae_algo_handle"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in '/t41_kernel_data_ptr(aei) || /{N;d}' \
		 's/!t41_kernel_data_ptr(aei) || !t41_kernel_data_ptr((void \*)(uintptr_t)aei\[1\]))$/!t41_kernel_data_ptr(aei))/' \
		 '/t41_kernel_data_ptr(aei) || /{n;s/return -EINVAL;/return 0;/}'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_ae_algo_set_2159: source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_ae_algo_set_2159: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_ae_algo_set_2159: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_ae_algo_set_2159: source ok, model SKIP (T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/model_t41_ae_algo_set_2159.py" "$T41_NOINL_O" --n "${N:-600}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches' || { echo "check_t41_ae_algo_set_2159: model FAIL: $out"; exit 1; }
echo "check_t41_ae_algo_set_2159: ok ($out)"
