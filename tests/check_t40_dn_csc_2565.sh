#!/bin/sh
# check_t40_dn_csc_2565.sh [--mutate] [driver/t40]   (openimp #2565)
# T40 night picture is grey like stock: the CSC chroma clip 0xd030 (stock ispcore_irqstatus_func 0x79950 night, 0x7990c day one
# frame after the bank, tisp_main_init 0x1f20c at a night start), the BCSH block keeps the colour strength of the bank.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); d=$(cd "${1:-$H/../driver/t40}" && pwd) || exit 2; n=check_t40_dn_csc_2565
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" 'index($0, n) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	{ grep '^#define T40_CSC_D030_' "$1"; fn "$1" 'static void t40_dn_csc_request('; fn "$1" 'int32_t ispcore_irqstatus_func('
	  fn "$1" 'static int regtrace_t40_running_mode_apply('
	  fn "$1" 'static int regtrace_t40_tuning_set_running_mode('; } > "$W/fn.h"
	${CC:-cc} -w -O1 -fno-strict-aliasing -no-pie -fno-pie -I"$W" -o "$W/t" "$H/t40_dn_csc_2565_host.c" 2> "$W/err" || { head -3 "$W/err"; return 1; }
	timeout 60 "$W/t" || return 1
	fn "$1" 'static int regtrace_t40_refresh_daynight_pipeline(void)' | grep -A1 'regtrace_isp_m0_apply_saturation(' | grep -q '^ *min_t(uint32_t, regtrace_bcsh_saturation, 255U)));' || { echo "$n: bank switch does not keep the saturation"; return 1; }
	fn "$1" 'static int regtrace_isp_m0_set_saturation(' | grep -q 'regtrace_isp_m0_apply_saturation(saturation);' || { echo "$n: SetSaturation at night"; return 1; }
	grep -q 'sat_ret = regtrace_isp_m0_apply_saturation((uint8_t)sat);' "$1" || { echo "$n: frame-done saturation at night"; return 1; }
	awk '/subret = regtrace_tisp_main_init_csc_version\($/{p=1} p&&/regtrace_core_write\(0x40, reg40\)/{exit} p{print}' "$1" | tr -d ' \n' |
		grep -q 'if(READ_ONCE(regtrace_running_mode)==1U){.*regtrace_core_write(0xd030,T40_CSC_D030_NIGHT);(void)regtrace_core_write(0xd000,0xffffffffU);}' || { echo "$n: night at start has no chroma clip"; return 1; }
}
check "$d/tx_isp_t40_recovered.c" || { echo "$n: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	k=0
	while IFS= read -r m; do
		sed "$m" "$d/tx_isp_t40_recovered.c" > "$W/m.c"; cmp -s "$d/tx_isp_t40_recovered.c" "$W/m.c" && { echo "$n: mutation did not apply: $m"; exit 1; }
		check "$W/m.c" > /dev/null 2>&1 && { echo "$n: mutant not caught: $m"; exit 1; }
		k=$((k + 1))
	done <<'M'
s/^#define T40_CSC_D030_NIGHT .*/#define T40_CSC_D030_NIGHT 0xff00ff00U/
s/^        \*(uint32_t \*)(tuning + 32) = mode;/        ;/
/^    if (mode)$/,+1d
/^    if (!mode)$/,+1d
s/^    csc_switch = 1;$/    ;/
s/min_t(uint32_t, regtrace_bcsh_saturation, 255U));/mode ? 0U : 128U);/
s/apply_saturation((uint8_t)sat);/apply_saturation(mode ? 0U : (uint8_t)sat);/
s/regtrace_core_write(0xd030, T40_CSC_D030_NIGHT)/regtrace_core_write(0xd030, T40_CSC_D030_DAY)/
M
	echo "$n: $k mutants caught"
fi
echo "$n: OK"
