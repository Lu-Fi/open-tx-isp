#!/bin/sh
# check_t41_ccm_bypass_2153.sh [--mutate]   (openimp #2153)
# T41 SetCCMAttr (t41_tuning_ccm) follows the top-bypass branch table of stock tisp_s_ccm_attr (tx-isp-t41.ko
# 0x6c71c): bit 15 = BCSH bypassed, bit 9 = CCM bypassed; both on: CCM <- user attr, BCSH <- identity with the
# user flag bytes; CCM off: BCSH <- user attr; BCSH off: CCM <- user attr; both off: CCM <- user attr, -1.
# Beyond vendor: both on returns 0 (stock -1).
# Source guard (+ --mutate source mutants); oracle (T41_OEM_KO + T41_NOINL_O, unicorn/pyelftools; else SKIP):
# tools/ko_emu/oracle_t41_ccm_bypass_2153.py.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); D=${T41_DIR:-$H/../driver/t41}; f=$D/tx_isp_t41_recovered.c
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
src() {
	awk '/^static int t41_tuning_ccm\(unsigned int channel, unsigned int is_get,$/{p=1} p{print} p&&/^}/{exit}' "$1" > "$T/fn.c"
	[ -s "$T/fn.c" ] || { echo "check_t41_ccm_bypass_2153: t41_tuning_ccm not found"; return 1; }
	for l in '    ccm_on = !(bypass & 0x200);' '    bcsh_on = !(bypass & 0x8000);' '    if (ccm_on || !bcsh_on) {' \
		 '        if (ccm_on)	/* stock 0x6c744..0x6c778: flag bytes kept, Q16 identity */' \
		 '                bm.word[i] = i % 4 == 0 ? 65536 : 0;' '        t41_ccm_manual_matrix(&bm, t41_bcsh_ccm_q10);' \
		 '        WRITE_ONCE(t41_bcsh_ccm_manual, bm.manual);' '    if (ccm_on || !bcsh_on)' '    if (bcsh_on)' \
		 '    return !ccm_on && !bcsh_on ? -1 : 0;	/* stock 0x6c79c: both blocks bypassed */'; do
		grep -qxF "$l" "$T/fn.c" || { echo "check_t41_ccm_bypass_2153: missing in t41_tuning_ccm: $l"; return 1; }
	done
	grep -q 'READ_ONCE(t41_bcsh_ccm_manual) ?$' "$1" && grep -q '^ *t41_bcsh_ccm_q10 : NULL, words);$' "$1" ||
		{ echo "check_t41_ccm_bypass_2153: t41_bcsh_update must use the BCSH copy of the CCM attribute"; return 1; }
	return 0
}
src "$f" || exit 1
if [ $mut = 1 ]; then
	k=0
	for e in 's/    ccm_on = !(bypass \& 0x200);/    ccm_on = !(bypass \& 0x400);/' \
		 's/        if (ccm_on)	\/\* stock 0x6c744/        if (!ccm_on)	\/* stock 0x6c744/' \
		 's/    return !ccm_on \&\& !bcsh_on ? -1 : 0;/    return 0;/' \
		 's/    if (ccm_on || !bcsh_on) {/    if (ccm_on) {/' \
		 's/bm.word\[i\] = i % 4 == 0 ? 65536 : 0;/bm.word[i] = i % 4 == 0 ? 32768 : 0;/' \
		 's/READ_ONCE(t41_bcsh_ccm_manual) ?$/READ_ONCE(t41_ccm_man.manual) ?/'; do
		sed "$e" "$f" > "$T/m.c"
		cmp -s "$f" "$T/m.c" && { echo "check_t41_ccm_bypass_2153: source mutant did not apply: $e"; exit 1; }
		src "$T/m.c" >/dev/null && { echo "check_t41_ccm_bypass_2153: source mutant survived: $e"; exit 1; }
		k=$((k + 1))
	done
	echo "check_t41_ccm_bypass_2153: $k/$k source mutants killed"
fi
PY=${T41_UC_PY:-python3}
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_NOINL_O:-}" ] || ! "$PY" -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_ccm_bypass_2153: source ok, oracle SKIP (T41_OEM_KO / T41_NOINL_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$("$PY" "$H/../tools/ko_emu/oracle_t41_ccm_bypass_2153.py" "$T41_OEM_KO" "$T41_NOINL_O" --n "${N:-1200}" 2>&1 | tail -1)
echo "$out" | grep -q ' 0 mismatches.*never run: -$' || { echo "check_t41_ccm_bypass_2153: oracle FAIL: $out"; exit 1; }
echo "check_t41_ccm_bypass_2153: ok ($out)"
