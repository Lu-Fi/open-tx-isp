#!/bin/sh
# check_t41_tuning_gate_2149.sh [--mutate]   (openimp #2149)
# T41 isp_core_tunning_unlocked_ioctl refuses every control with -1 unless the tuning state (tuning +0x94) is 3,
# like stock tx-isp-t41.ko 0xc7c4..0xc7dc (file->private_data +0x100 -> core, +0x230 -> tuning; state 3 = node
# opened in core state 2).  An fd kept open across a slake (state 1) or a re-activation (state 2) no longer drives
# the tisp_* setters on a clock-gated / re-initialised ISP.
# Source guard (+ --mutate source mutants); oracle (T41_OEM_KO + T41_NOINL_O, unicorn/pyelftools; else SKIP):
# tools/ko_emu/oracle_t41_tuning_gate_2149.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^int64_t isp_core_tunning_unlocked_ioctl\(uintptr_t filp_addr, uint32_t cmd_code, uint32_t arg_addr\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_tuning_gate_2149: isp_core_tunning_unlocked_ioctl not found"; return 1; }
	awk '/t41_tuning_core_state\(filp_addr\)/{g=1} g&&/^        return -1;$/{print "ok"; exit} /private_copy_from_user|mutex_lock/{exit}' "$T/fn.c" | grep -q ok ||
		{ echo "check_t41_tuning_gate_2149: the state gate must come before any copy / lock (stock 0xc7d8)"; return 1; }
	grep -q 'if (!tun || \*(uint32_t \*)(void \*)(tun + 148) != 3)$' "$T/fn.c" || { echo "check_t41_tuning_gate_2149: gate on tuning +0x94 == 3 (stock 0xc7d4)"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in 's/(tun + 148) != 3)$/(tun + 148) != 2)/' \
		 's/(tun + 148) != 3)$/(tun + 144) != 3)/' \
		 '/^    if (!tun || \*(uint32_t \*)(void \*)(tun + 148) != 3)$/{n;s/return -1;/return -EINVAL;/}'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_tuning_gate_2149: source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_tuning_gate_2149: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_tuning_gate_2149: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_tuning_gate_2149: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/oracle_t41_tuning_gate_2149.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-600}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches.*never run: -$' || { echo "check_t41_tuning_gate_2149: oracle FAIL: $out"; exit 1; }
echo "check_t41_tuning_gate_2149: ok ($out)"
