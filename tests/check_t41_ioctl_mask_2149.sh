#!/bin/sh
# check_t41_ioctl_mask_2149.sh [--mutate]   (openimp #2149)
# T41 isp_core_tunning_unlocked_ioctl honours tx_isp_core_ioctl_mask like stock isp_core_tunning_default_ioctl
# 0xc684..0xc6e0: a control id (& 0xf7ffffff) < 0xc0 whose bit (id & 0xf) is set in mask[id >> 4] is logged
# ("ioctl off, cmd=0x%08x") and answered 0 without running.
# Source guard (+ --mutate source mutants); oracle (T41_OEM_KO + T41_NOINL_O, unicorn/pyelftools; else SKIP):
# tools/ko_emu/oracle_t41_ioctl_mask_2149.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^int64_t isp_core_tunning_unlocked_ioctl\(uintptr_t filp_addr, uint32_t cmd_code, uint32_t arg_addr\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_ioctl_mask_2149: isp_core_tunning_unlocked_ioctl not found"; return 1; }
	grep -q '^        uint32_t mid = request.id & 0xf7ffffffU;$' "$T/fn.c" || { echo "check_t41_ioctl_mask_2149: id & 0xf7ffffff (stock 0xc690)"; return 1; }
	grep -q '^        if (mid < 0xc0 && ((t41_core_ioctl_mask\[mid >> 4\] >> (request.id & 0xf)) & 1)) {$' "$T/fn.c" ||
		{ echo "check_t41_ioctl_mask_2149: mask bit test (stock 0xc694..0xc6c0)"; return 1; }
	awk '/t41_core_ioctl_mask\[mid >> 4\]/{g=1; next} g&&/isp_printf\(0, t41_pf_82, request.id\);/{p=1; next} p&&/^            return 0;$/{print "ok"; exit} g&&/WAIT_FRAME_DONE/{exit}' "$T/fn.c" | grep -q ok ||
		{ echo "check_t41_ioctl_mask_2149: masked id: isp_printf(0, ioctl off) + return 0 before any route (stock 0xc6c8..0xc6e4)"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in 's/if (mid < 0xc0 \&\& ((t41_core/if (mid <= 0xc0 \&\& ((t41_core/' \
		 's/mask\[mid >> 4\] >> (request.id \& 0xf))/mask[mid >> 3] >> (request.id \& 0xf))/' \
		 's/uint32_t mid = request.id \& 0xf7ffffffU;/uint32_t mid = request.id \& 0xffffffffU;/' \
		 '/isp_printf(0, t41_pf_82, request.id);/{n;s/return 0;/return -1;/}'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_ioctl_mask_2149: source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_ioctl_mask_2149: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_ioctl_mask_2149: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_ioctl_mask_2149: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/oracle_t41_ioctl_mask_2149.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-1500}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches.*never run: -$' || { echo "check_t41_ioctl_mask_2149: oracle FAIL: $out"; exit 1; }
echo "check_t41_ioctl_mask_2149: ok ($out)"
