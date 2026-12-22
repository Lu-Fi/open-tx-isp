#!/bin/sh
# check_t41_ct_1685.sh [--mutate]   (openimp #1685, #539)
# T41 tisp_ct_update / tx_isp_vin_reset vs stock tx-isp-t41.ko a7149dfe (0x1de34 / 0x627c): tisp_ct_update returns
# 0 on every path like stock (the lift returned the CCM bypass bit on the early exit).  Source guard; oracles
# (T41_OEM_KO + T41_RECOVERED_O + python3 unicorn/pyelftools, else SKIP): tools/ko_emu/oracle_t41_ct_update.py and
# oracle_t41_vin_reset.py (every stock instruction must run).
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	b=$(awk '/^int32_t tisp_ct_update\(uint32_t ch, uint32_t a1, uint32_t ct, uint32_t ct_hi\)$/{p=1} p{print} p&&/^}/{exit}' "$1")
	[ -n "$b" ] || { echo "check_t41_ct_1685: tisp_ct_update not found"; return 1; }
	echo "$b" | grep 'return' | grep -qv 'return 0;' && { echo "check_t41_ct_1685: tisp_ct_update returns something else than 0 (stock: always 0)"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	sed '/^int32_t tisp_ct_update(uint32_t ch/,/^}/s/        return 0;/        return bypass \& 0x200;/' "$f" > "$T/m.c"
	cmp -s "$f" "$T/m.c" && { echo "check_t41_ct_1685: mutant did not apply"; exit 1; }
	src "$T/m.c" >/dev/null && { echo "check_t41_ct_1685: mutant survived"; exit 1; }
	echo "check_t41_ct_1685: 1/1 source mutants killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_ct_1685: source ok, oracle SKIP (T41_OEM_KO / T41_RECOVERED_O / python3 unicorn+pyelftools)"
	exit 0
fi
for o in ct_update vin_reset; do
	out=$(python3 "$H/../tools/ko_emu/oracle_t41_$o.py" "$T41_OEM_KO" "$T41_RECOVERED_O" --n "${N:-1000}" 2>&1 | tail -1)
	echo "$out" | grep -q ' 0 mismatches$' || { echo "check_t41_ct_1685: oracle FAIL: $out"; exit 1; }
done
echo "check_t41_ct_1685: oracle ok (tisp_ct_update, tx_isp_vin_reset: vendor == ours, all stock instructions run)"
