#!/bin/sh
# check_t41_params_copy_1673.sh [--mutate]   (openimp #1673, #539)
# T41 tisp_params_copy: readable, table-driven C rebuilt from the stock tx-isp-t41.ko (0x1df2c).  The lifted body
# read its fifth argument (the linear flag) from a zeroed local, so the linear variant of 19 tuning sections was never
# copied (stock: wdr == 0 && linear == 1), and it returned whatever stock leaves in v0.
# Source guard on driver/t41/tx_isp_t41_recovered.c (section table = stock facts, frozen as a checksum; copy rules),
# --mutate: every source mutant must fail.  Behaviour proof: tools/ko_emu/oracle_t41_params_copy.py (Unicorn, stock
# instructions vs our object: live block after the call) when T41_OEM_KO and T41_RECOVERED_O are set.
# No temporary files: the function text is kept in a shell variable, mutants are piped.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T41_DIR:-$H/../driver/t41}/tx_isp_t41_recovered.c
[ -r "$f" ] || { echo "check_t41_params_copy_1673: $f not readable"; exit 1; }
TABLE_SUM="3501624765 1382"
# src: source text on stdin -> 0 when every stock fact is present
src() {
	body=$(awk '/^static const struct t41_params_section t41_params_sections\[27\] = \{$/{p=1} /^int32_t tisp_params_copy\(uint32_t ch, uintptr_t bank_addr, uint32_t wdr, uint32_t mode_only, uint32_t linear\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t41_params_copy_1673: tisp_params_copy not found"; return 1; }
	r=0
	rows=$(printf '%s\n' "$body" | grep -E '^[[:space:]]*\{.*\},[[:space:]]*/\* bit +[0-9]+ \*/$' | tr -d ' \t')
	[ "$(printf '%s\n' "$rows" | wc -l)" = 27 ] || { echo "check_t41_params_copy_1673: section table does not have 27 rows"; r=1; }
	[ "$(printf '%s\n' "$rows" | cksum)" = "$TABLE_SUM" ] || { echo "check_t41_params_copy_1673: section table differs from the stock table"; r=1; }
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t41_params_copy_1673: $what"; r=1; }
	done <<'LIST'
1@section mask is not the first bank word@uint32_t mask = *(const uint32_t *)(const void *)bank;
1@live block is not tparamsP[ch]@uint8_t *live = (uint8_t *)(uintptr_t)(&tparamsP)[ch];
1@sections are not selected by their mask bit@if (!(mask & (1U << bit)))
1@common part is not skipped for mode_only@if (!mode_only)
1@common copy is not live + s->live <- bank + s->bank@memcpy(live + s->live, bank + s->bank, s->len);
1@WDR variant is not tied to wdr == 1@if (wdr == 1)
1@WDR copy does not read bank_wdr@memcpy(live + s->mode_live, bank + s->bank_wdr, s->mode_len);
1@linear variant is not tied to wdr == 0 && linear == 1 (lost fifth argument)@else if (wdr == 0 && linear == 1)
1@linear copy does not read bank_linear@memcpy(live + s->mode_live, bank + s->bank_linear, s->mode_len);
1@result is not 0@	return 0;
LIST
	return $r
}
src < "$f" || exit 1
echo "check_t41_params_copy_1673: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t41_params_copy_1673: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t41_params_copy_1673: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/else if (wdr == 0 \&\& linear == 1)/else if (wdr == 0 \&\& 0 == 1)/
s/else if (wdr == 0 \&\& linear == 1)/else if (linear == 1)/
s/^\t\tif (wdr == 1)$/\t\tif (wdr)/
s/^\t\tif (!mode_only)$/\t\tif (mode_only)/
s/bank + s->bank_linear, s->mode_len);/bank + s->bank_wdr, s->mode_len);/
s/0x638,   0x9d8,   0x698,  832 }/0x638,   0x9d8,   0x698,  836 }/
s/0x1789c, 0x1e4c4, 0x1e198,  812 }/0x1789c, 0x1e4c8, 0x1e198,  812 }/
/bit 26 \*\/$/d
MUT
	echo "check_t41_params_copy_1673: $k/$k source mutations killed"
fi
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t41_params_copy_1673: oracle SKIP (T41_OEM_KO / T41_RECOVERED_O / python3 unicorn+pyelftools)"
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t41_params_copy.py" "$T41_OEM_KO" "$T41_RECOVERED_O" --n "${N:-300}" 2>&1 | tail -1)
case "$out" in *" 0 mismatches "*"never run: -;"*) ;; *) echo "$out"; echo "check_t41_params_copy_1673: oracle FAIL"; exit 1;; esac
echo "check_t41_params_copy_1673: oracle ok (stock == ours, all stock instructions run)"
