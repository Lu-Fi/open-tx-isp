#!/bin/sh
# check_t41_unreg_platforms_2146.sh [--mutate]   (openimp #2146, walk part)
# T41 tx_isp_unregister_platforms walks all 16 platform slots like stock tx-isp-t41.ko 0x135b0 (addiu s2,a0,128),
# not the count word at list - 4 (tx_isp_probe stores it only after the register loop: a register failure in the
# loop left the registered sub devices behind).
# Source guard (+ --mutate source mutants); oracle (T41_OEM_KO + T41_NOINL_O, unicorn/pyelftools; else SKIP):
# tools/ko_emu/oracle_t41_unreg_platforms_2146.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^void tx_isp_unregister_platforms\(uintptr_t list_addr\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_unreg_platforms_2146: tx_isp_unregister_platforms not found"; return 1; }
	grep -q '^	end = entry + 16 \* 2;$' "$T/fn.c" || { echo "check_t41_unreg_platforms_2146: walk all 16 slots (stock 0x135cc)"; return 1; }
	if grep -q 'entry - 4' "$T/fn.c"; then echo "check_t41_unreg_platforms_2146: the count word bounds the walk"; return 1; fi
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in 's/^	end = entry + 16 \* 2;$/	end = entry + 15 * 2;/' \
		 's/^	end = entry + 16 \* 2;$/	end = entry + *(uint32_t *)((char *)entry - 4) * 2;/'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_unreg_platforms_2146: source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_unreg_platforms_2146: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_unreg_platforms_2146: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_unreg_platforms_2146: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/oracle_t41_unreg_platforms_2146.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-1000}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches.*never run: -$' || { echo "check_t41_unreg_platforms_2146: oracle FAIL: $out"; exit 1; }
echo "check_t41_unreg_platforms_2146: ok ($out)"
