#!/bin/sh
# check_t40_ae_algo_open_539.sh [--mutate]   (openimp #539)
# T40 tx_isp_set_ae_algo_open (custom AE library open) reads the sensor attribute through
# struct t40_ae_algo_open_attr and stays stock-equal apart from the documented H1 differences.  Source guard on
# driver/t40/tx_isp_t40_recovered.c, --mutate: every source mutant must fail.  Behaviour proof:
# tools/ko_emu/oracle_t40_ae_algo_open_539.py when T40_OEM_KO and T40_RECOVERED_NOINL_O are set, else only the
# source guard (a SKIP is an error with T40_ORACLE_STRICT=1).  No temporary files.
mut=0; [ "$1" = "--mutate" ] && mut=1
H=$(cd "$(dirname "$0")" && pwd); f=${T40_DIR:-$H/../driver/t40}/tx_isp_t40_recovered.c
[ -r "$f" ] || { echo "check_t40_ae_algo_open_539: $f not readable"; exit 1; }
src() {
	body=$(awk '/^struct t40_ae_algo_open_attr \{$/{p=1} /^int32_t tx_isp_set_ae_algo_open_isra_28\(void\* core_arg, int32_t user_addr\)$/{p=1} p{print} p&&/^}/{p=0}')
	[ -n "$body" ] || { echo "check_t40_ae_algo_open_539: function not found"; return 1; }
	r=0
	while IFS='@' read -r cnt what pat; do
		[ "$(printf '%s\n' "$body" | grep -cF -- "$pat")" = "$cnt" ] || { echo "check_t40_ae_algo_open_539: $what"; r=1; }
	done <<'LIST'
1@attr: gains are not at +0xa0@    uint8_t reserved_000[0xa0];
1@attr: integration time is not at +0xb0@    uint8_t reserved_0a8[0xb0 - 0xa8];
1@attr: short integration time is not at +0x110@    uint8_t reserved_0b4[0x110 - 0xb4];
1@attr: short again is not at +0x118@    uint8_t reserved_114[0x118 - 0x114];
1@attr: short dgain is not at +0x130@    uint8_t reserved_11c[0x130 - 0x11c];
1@version word check changed@    if (u[0] != 0x336ac) {   /* OEM 0x11670: lui v0,0x3; addiu v0,13996 */
1@channel range check is gone@    if (ch >= T40_ALGO_IDX_COUNT)
1@library init call changed@    tisp_ae_algo_init(ch, 1, u);
1@slot word changed@    u[27] = regtrace_get_u32(core, 384 + ch * 96);      /* sp+132 */
1@integration time word changed@    u[3] = attr->integration_time;                      /* sp+36 */
1@again word changed@    u[4] = tisp_math_exp2(attr->again, 16, 10);         /* sp+40 */
1@dgain word changed@    u[5] = tisp_math_exp2(attr->dgain, 16, 10);         /* sp+44 */
1@short integration time word changed@    u[15] = attr->integration_time_short;               /* sp+84 */
1@short again word changed@    u[16] = tisp_math_exp2(attr->again_short, 16, 10);  /* sp+88 */
1@short dgain word changed@    u[17] = tisp_math_exp2(attr->dgain_short, 16, 10);  /* sp+92 */
1@WDR flag word changed@    if (regtrace_get_u32(core, (ch + 182) * 4 + 4) != 0) {      /* WDR */
0@raw attribute offsets are back@(attr + 1
LIST
	return $r
}
src < "$f" || exit 1
echo "check_t40_ae_algo_open_539: source ok"
if [ $mut = 1 ]; then
	k=0
	while read -r m; do
		[ "$(sed "$m" "$f" | cksum)" != "$(cksum < "$f")" ] || { echo "check_t40_ae_algo_open_539: mutation does not apply: $m"; exit 1; }
		if sed "$m" "$f" | src > /dev/null; then echo "check_t40_ae_algo_open_539: mutation survived: $m"; exit 1; fi
		k=$((k + 1))
	done <<'MUT'
s/^    uint8_t reserved_0a8\[0xb0 - 0xa8\];$/    uint8_t reserved_0a8[0xb4 - 0xa8];/
s/^    if (ch >= T40_ALGO_IDX_COUNT)$/    if (ch > T40_ALGO_IDX_COUNT)/
s/^    tisp_ae_algo_init(ch, 1, u);$/    tisp_ae_algo_init(ch, 0, u);/
s/^    u\[15\] = attr->integration_time_short; /    u[15] = attr->integration_time; /
s/^    u\[4\] = tisp_math_exp2(attr->again, 16, 10);/    u[4] = tisp_math_exp2(attr->dgain, 16, 10);/
s/^    if (regtrace_get_u32(core, (ch + 182) \* 4 + 4) != 0) {/    if (regtrace_get_u32(core, (ch + 182) * 4) != 0) {/
MUT
	echo "check_t40_ae_algo_open_539: $k/$k source mutations killed"
fi
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "check_t40_ae_algo_open_539: oracle SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/oracle_t40_ae_algo_open_539.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-400}" 2>&1)
echo "$out" | grep -q '^RESULT: PASS$' || { echo "$out" | tail -6; echo "check_t40_ae_algo_open_539: oracle FAIL"; exit 1; }
echo "check_t40_ae_algo_open_539: oracle ok (stock == ours)"
