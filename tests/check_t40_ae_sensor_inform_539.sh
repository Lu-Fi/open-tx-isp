#!/bin/sh
# check_t40_ae_sensor_inform_539.sh [--mutate]   (openimp #539, #1750)
# T40 t40_ae_sensor_inform_unlocked (stock tisp_ae_sensor_inform, tx-isp-t40.ko 0x21504) is readable C.  Fixed on the
# way (#1750): isp_printf gets the stock format and value (the lift passed one argument).
# Source guard on driver/t40/tx_isp_t40_recovered.c, --mutate: every source mutant must fail.  Behaviour proof:
# tools/ko_emu/oracle_t40_ae_sensor_inform_539.py when T40_OEM_KO and T40_RECOVERED_NOINL_O are set, else only the
# source guard (a SKIP is an error with T40_ORACLE_STRICT=1).  No temporary files.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
[ -r "$f" ] || { echo "check_t40_ae_sensor_inform_539: $f not readable"; exit 1; }
src() {
	body=$(awk '/^static uint32_t t40_ae_packed_ratio\(uint32_t q, uint32_t packed\)$/{p=1}
		/^static int32_t t40_ae_sensor_inform_unlocked\(uint32_t ch, uintptr_t ctx_addr, uintptr_t ctrls_addr\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t40_ae_sensor_inform_539: function not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t40_ae_sensor_inform_539: $what"; r=1; }
	done <<'LIST'
1@isp_printf lost its format or value (#1750)@    isp_printf(0, "Long max isp dg     %d\n", lim[3]);
1@ratio shift count is not masked like sllv@    return fix_point_div_32(q, (packed >> 16) << (q & 31U), (packed & 0xffffU) << (q & 31U));
1@channel > 1 is not rejected@    if (ch > 1)
1@long max integration time is not the sensor word 0x34@    lim[0] = sc->w34;
1@long max again is not clamped to the sensor maximum@    if (gain < lim[1])
1@long min integration time is not taken from the sensor@    lim[4] = sc->min_integration_time;
1@WDR limits are not gated by the flag value 1@    if (*(const uint8_t *)(uintptr_t)ctx->wdr_flag == 1) {
1@short max again is not clamped to the sensor maximum@        if (gain < lim[9])
1@ctrl word 5 is not the long max again@    ctrls[5] = lim[1];
1@ctrl word 20 is not the short max again@    ctrls[20] = lim[9];
1@flicker block word 2 is not par h46@    afl[2] = par->h46;
1@cache word +1284 is not the ratio of par +0x30@    cache[1284 / 4] = t40_ae_packed_ratio(q, par->w30);
1@flicker block word 4 changed@    afl[4] = ((par->w34 << 1) & 0xffff0000U) + 2;
1@flicker block word 5 changed@    afl[5] = ((par->w30 << 1) & 0xffff0000U) + 2;
0@register-named locals are back@uintptr_t *s0
LIST
	return $r
}
src < "$f" || exit 1
echo "check_t40_ae_sensor_inform_539: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t40_ae_sensor_inform_539: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t40_ae_sensor_inform_539: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/^    isp_printf(0, "Long max isp dg     %d\\n", lim\[3\]);/    isp_printf(0);/
s/(packed >> 16) << (q \& 31U)/(packed >> 16) << q/
s/^    lim\[0\] = sc->w34;/    lim[0] = sc->w58;/
s/^    if (gain < lim\[1\])/    if (gain > lim[1])/
s/ctx->wdr_flag == 1) {/ctx->wdr_flag != 0) {/
s/^    ctrls\[5\] = lim\[1\];/    ctrls[5] = lim[2];/
s/^    afl\[2\] = par->h46;/    afl[2] = par->h44;/
s/^    afl\[4\] = ((par->w34 << 1) \& 0xffff0000U) + 2;/    afl[4] = ((par->w34 << 1) \& 0xffff0000U) + 1;/
MUT
	echo "check_t40_ae_sensor_inform_539: $k/$k source mutations killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_ae_sensor_inform_539: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_ae_sensor_inform_539.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-400}" 2>&1)
echo "$out" | grep -q '^RESULT: PASS$' || { echo "$out" | tail -6; echo "check_t40_ae_sensor_inform_539: oracle FAIL"; exit 1; }
echo "check_t40_ae_sensor_inform_539: oracle ok (stock == ours)"
