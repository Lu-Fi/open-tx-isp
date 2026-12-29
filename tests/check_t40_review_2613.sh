#!/bin/sh
# check_t40_review_2613.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #2613)
# Small T40 findings of the 2026-12-29 review, run with the functions of the driver:
#  - a frozen white balance runs the AWB pass like stock (tisp_awb_main_process 0x33b0c has no early return; the freeze flag is read in
#    tisp_awb_set_gain 0x310ac), so the exposure still reaches gamma, CCM, ADR, defog and BCSH;
#  - a module load that cannot create its device nodes is undone and fails;
#  - an exposure the sensor refuses is sent three more times and then only on every 32nd call.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
h=$(cd "$(dirname "$0")" && pwd); d=${1:-$h/../driver/t40}; N=check_t40_review_2613
[ -f "$d/tx_isp_t40_recovered.c" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
fn() { awk -v h="$2" '!p && index($0, h) == 1 { b = ""; p = 1 } p == 1 { b = b $0 "\n"; if (/;$/) p = 0; else if (/^\{/) { p = 2; printf "%s", b; next } } p == 2 { print } p == 2 && /^}/ { exit }' "$1"; }
run() { # source
	{
		fn "$1" 'int64_t tisp_awb_main_process('
		fn "$1" 'int32_t tx_isp_t40_core_init('
		fn "$1" 'static int regtrace_ae_sensor_apply_maybe('
	} > "$T/fn.inc"
	${HOSTCC:-cc} -std=gnu11 -O1 -w -fno-strict-aliasing -I"$T" -o "$T/host" "$h/t40_review_2613_host.c" 2> "$T/err" || { head -5 "$T/err"; return 3; }
	timeout 20 "$T/host"
}
run "$d/tx_isp_t40_recovered.c" || { echo "$N: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "$N: ok"; exit 0; }
k=0
while read -r m; do
	sed "$m" "$d/tx_isp_t40_recovered.c" > "$T/m.c"
	cmp -s "$d/tx_isp_t40_recovered.c" "$T/m.c" && { echo "mutation does not apply: $m"; exit 1; }
	(run "$T/m.c") > "$T/out" 2>&1; rc=$?
	[ $rc = 1 ] || { echo "mutation rc $rc, not killed: $m"; head -3 "$T/out"; exit 1; }
	k=$((k + 1))
done <<'EOF'
/^int64_t tisp_awb_main_process(/,/^}/s/^    if (READ_ONCE(regtrace_awb_control_mode) == 1U) {/    if (READ_ONCE(regtrace_awb_control_mode) == 1U || READ_ONCE(regtrace_awb_control_frozen)) {/
/^int64_t tisp_awb_main_process(/,/^}/s/^    if (READ_ONCE(regtrace_awb_control_mode) == 1U) {/    if (0) {/
s/^        if (!ret && bootstrap_ret) {.*/        if (0) {/
/^int32_t tx_isp_t40_core_init(void)$/,/^}/s/^            tx_isp_t40_core_exit();//
/^int32_t tx_isp_t40_core_init(void)$/,/^}/s/^            return bootstrap_ret;/            return 0;/
/^static int regtrace_ae_sensor_apply_maybe(/,/^}/s/(refused\[channel\] > 3 \&\& (++waited\[channel\] \& 31U))/0/
/^static int regtrace_ae_sensor_apply_maybe(/,/^}/s/(refused\[channel\] > 3 \&\& (++waited\[channel\] \& 31U))/refused[channel] > 3/
/^static int regtrace_ae_sensor_apply_maybe(/,/^}/s/^    if (!forced || !ret) {/    if (0) {/
/^static int regtrace_ae_sensor_apply_maybe(/,/^}/s/^            refused\[channel\] = 0;//
/^static int regtrace_ae_sensor_apply_maybe(/,/^}/s/^        refused\[channel\] = 4;//
EOF
echo "$N: $k/$k mutations killed"
