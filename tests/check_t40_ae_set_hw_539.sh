#!/bin/sh
# check_t40_ae_set_hw_539.sh [--mutate]   (openimp #539)
# T40 tisp_ae_set_hardware_param (AE statistics hardware set-up) is readable C and stays stock-equal: the u16 table
# packing, the 2/3 scale of word 35 below 255, the update gate and the register order.  Source guard on
# driver/t40/tx_isp_t40_recovered.c, --mutate: every source mutant must fail.  Behaviour proof:
# tools/ko_emu/oracle_t40_ae_set_hw_539.py when T40_OEM_KO and T40_RECOVERED_NOINL_O are set, else only the
# source guard (a SKIP is an error with T40_ORACLE_STRICT=1).  No temporary files.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
n=check_t40_ae_set_hw_539
[ -r "$f" ] || { echo "$n: $f not readable"; exit 1; }
src() {
	body=$(awk '/^int64_t tisp_ae_set_hardware_param\(uintptr_t ae_ctx, uint32_t channel\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "$n: function not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "$n: $what"; r=1; }
	done <<'LIST'
1@register bank changed@    const uint32_t base = channel != 0 ? 0x19200 : 0x19000;
1@scale threshold changed@    if (level < 255)
1@2/3 scale changed@        level = level * 2 / 3;
1@last word packing changed@    last = ((uint32_t)tbl[37] << 20) | ((uint32_t)tbl[36] << 16) | (level << 8) | tbl[34];
1@update gate (mode 0) changed@    if ((*(const uint8_t *)(uintptr_t)ctx->upd_152 == 1 && mode == 0) ||
1@update gate (mode 2) changed@        (*(const uint8_t *)(uintptr_t)ctx->upd_184 == 1 && mode == 2)) {
1@word 0 packing changed@        reg[0] = ((uint32_t)tbl[3] << 28) | ((uint32_t)tbl[2] << 16) | ((uint32_t)tbl[1] << 12) | tbl[0];
1@word 4 packing changed@        reg[4] = ((uint32_t)tbl[18] << 16) | ((uint32_t)tbl[17] << 8) | tbl[16];
1@word 8 packing changed@        reg[8] = ((uint32_t)tbl[33] << 16) | ((uint32_t)tbl[32] << 8) | tbl[31];
1@register block write changed@            system_reg_write(base + 4 + 4 * i, reg[i]);
1@last register write changed@    system_reg_write(base + 0x28, last);
1@trigger call changed@    system_reg_set_ae_trig(1, channel);
0@lifted labels are back@goto 
LIST
	return $r
}
src < "$f" || exit 1
echo "$n: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "$n: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "$n: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/^    if (level < 255)$/    if (level <= 255)/
s/^        level = level \* 2 \/ 3;/        level = level * 3 \/ 2;/
s/^    const uint32_t base = channel != 0 ? 0x19200 : 0x19000;$/    const uint32_t base = channel == 1 ? 0x19200 : 0x19000;/
s/ctx->upd_184 == 1 && mode == 2)) {$/ctx->upd_184 == 1 || mode == 2)) {/
s/^            system_reg_write(base + 4 + 4 \* i, reg\[i\]);$/            system_reg_write(base + 4 * i, reg[i]);/
s/^    system_reg_set_ae_trig(1, channel);$/    system_reg_set_ae_trig(0, channel);/
MUT
	echo "$n: $k/$k source mutations killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$n: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_ae_set_hw_539.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-600}" 2>&1)
echo "$out" | grep -q '^RESULT: PASS$' || { echo "$out" | tail -6; echo "$n: oracle FAIL"; exit 1; }
echo "$n: oracle ok (stock == ours)"
