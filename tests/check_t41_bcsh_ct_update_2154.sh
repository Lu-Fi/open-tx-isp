#!/bin/sh
# check_t41_bcsh_ct_update_2154.sh [--mutate]   (openimp #2154)
# T41 tisp_bcsh_ct_update (event 11 via tisp_ct_update) keeps the stock gates of 0x5df7c (CCM manual +172 == 1 ->
# 1; tisp_bcsh_interp_by_ct(ch, x, ct, ct2, 0) != 0 -> 0) and rebuilds the BCSH set with t41_bcsh_update at the
# gated CT / last EV instead of tisp_bcsh_aitp_to_hard, whose tisp_bcsh_BCS_adjust was a branch-to-self (hang).
# Source guard (+ --mutate source mutants); oracle (T41_OEM_KO + T41_NOINL_O, unicorn/pyelftools; else SKIP):
# tools/ko_emu/oracle_t41_bcsh_ct_update_2154.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^int32_t tisp_bcsh_ct_update\(uint32_t channel, uint32_t x, uint32_t ct, uint32_t ct2\)$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_bcsh_ct_update_2154: tisp_bcsh_ct_update not found"; return 1; }
	grep -q 'tisp_bcsh_aitp_to_hard(\|tisp_bcsh_BCS_adjust(' "$T/fn.c" && { echo "check_t41_bcsh_ct_update_2154: the self-loop chain aitp_to_hard / BCS_adjust is back"; return 1; }
	grep -A1 -q '^    if (info->ccm_manual_en == 1)$' "$T/fn.c" && grep -A1 '^    if (info->ccm_manual_en == 1)$' "$T/fn.c" | grep -q '^        return 1;$' ||
		{ echo "check_t41_bcsh_ct_update_2154: CCM manual -> 1 (stock 0x5dfac)"; return 1; }
	grep -A1 '^    ret = tisp_bcsh_interp_by_ct(channel, x, ct, ct2, 0);' "$T/fn.c" | grep -q '^    if (ret != 0)$' ||
		{ echo "check_t41_bcsh_ct_update_2154: interp gate (stock 0x5dfc4)"; return 1; }
	grep -q '^    t41_bcsh_update(READ_ONCE(slot->ct), READ_ONCE(slot->ev), 0);$' "$T/fn.c" || { echo "check_t41_bcsh_ct_update_2154: rebuild at CT / EV, force 0"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in 's/READ_ONCE(slot->ev), 0);$/READ_ONCE(slot->ev), 1);/' \
		 's/t41_bcsh_update(READ_ONCE(slot->ct), READ_ONCE(slot->ev)/t41_bcsh_update(READ_ONCE(slot->ev), READ_ONCE(slot->ct)/' \
		 '/^    if (info->ccm_manual_en == 1)$/{n;s/return 1;/return 0;/}' \
		 '/^    ret = tisp_bcsh_interp_by_ct(channel, x, ct, ct2, 0);/{n;s/if (ret != 0)/if (ret < 0)/}'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_bcsh_ct_update_2154: source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_bcsh_ct_update_2154: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_bcsh_ct_update_2154: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_bcsh_ct_update_2154: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/oracle_t41_bcsh_ct_update_2154.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-1200}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches.*never run: -$' || { echo "check_t41_bcsh_ct_update_2154: oracle FAIL: $out"; exit 1; }
echo "check_t41_bcsh_ct_update_2154: ok ($out)"
