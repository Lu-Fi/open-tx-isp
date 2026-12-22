#!/bin/sh
# check_t40_small_1222.sh [--mutate]   (openimp #539, #1728)
# T40 tisp_s_module_control and tisp_lce_curve_init_default are readable C rebuilt from the stock tx-isp-t40.ko; both
# return what stock returns (the lifts returned 0 on the tail-call paths, #1728).
# Source guard on driver/t40/tx_isp_t40_recovered.c, --mutate: every source mutant must fail.  Behaviour proof:
# tools/ko_emu/oracle_t40_small_1222.py when T40_OEM_KO and T40_RECOVERED_NOINL_O are set, else only the source guard
# (a SKIP is an error with T40_ORACLE_STRICT=1).  No temporary files.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
[ -r "$f" ] || { echo "check_t40_small_1222: $f not readable"; exit 1; }
src() {
	body=$(awk '/^int32_t tisp_s_module_control\(uint32_t a0, uint32_t a1\)$/{p=1} /^int32_t tisp_lce_curve_init_default\(uint32_t a0\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t40_small_1222: functions not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t40_small_1222: $what"; r=1; }
	done <<'LIST'
1@bypass word does not keep the upper 10 register bits@    uint32_t word = (a1 & 0x3fffff) | (old & 0xffc00000);
1@LCE top state is not tied to bits 7 / 21@    if (changed & 0x200080)
1@uninitialised-module mask is not picked by day / night@    if ((word | 0xffc00000 | masks[day_night_storage[a0] != 0]) != 0xffffffff)
1@refusal does not print stock line 284@        return isp_printf(2, t40_1146_184, t40_1146_185, 284, t40_1146_185, 284);
1@a changed MDNS bit does not end in tisp_mdns_reg_trig@        return tisp_mdns_reg_trig(a0);
1@LCE curve is not at +5940@    uint8_t *curve = para + 5940;
1@LCE curve is not 512 bytes@    for (n = 16; n < 512; n *= 2)
1@LCE word ramp is not 32 steps of 32@        ramp[i] = (uint16_t)(i * 32);
1@LCE result is not the last memcpy@    return (int32_t)(uintptr_t)memcpy(bank + 1024, bank, 1024);
LIST
	return $r
}
src < "$f" || exit 1
echo "check_t40_small_1222: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t40_small_1222: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t40_small_1222: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/    uint32_t word = (a1 \& 0x3fffff) | (old \& 0xffc00000);/    uint32_t word = (a1 \& 0x1fffff) | (old \& 0xffc00000);/
s/    if (changed \& 0x200080)/    if (changed \& 0x200000)/
s/masks\[day_night_storage\[a0\] != 0\]) != 0xffffffff)/masks[day_night_storage[a0] == 0]) != 0xffffffff)/
s/        return tisp_mdns_reg_trig(a0);/        return 0;/
s/    for (n = 16; n < 512; n \*= 2)/    for (n = 16; n < 256; n *= 2)/
s/    return (int32_t)(uintptr_t)memcpy(bank + 1024, bank, 1024);/    memcpy(bank + 1024, bank, 1024); return 0;/
MUT
	echo "check_t40_small_1222: $k/$k source mutations killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_small_1222: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_small_1222.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-600}" 2>&1)
case "$out" in *" 0 mismatches"*" 0 mismatches"*) ;; *) echo "$out" | tail -4; echo "check_t40_small_1222: oracle FAIL"; exit 1;; esac
echo "check_t40_small_1222: oracle ok (stock == ours, both functions)"
