#!/bin/sh
# check_t40_blocks_2133.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #2133)
# T40 ISP block findings of the 2026-12-24 review: sharpness above 128 divides like stock (0x47f54, signed div), the AE and the
# frame-done follow keep off the tuning bank while a day/night switch copies it, SetModuleControl restarts the LCE (0x4bb70),
# the ADR takes every EV change (0x53c4c), the GIB gain update answers like 0x36558, and the never allocated writer contexts
# cannot be switched on.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
h=$(cd "$(dirname "$0")" && pwd); d=${1:-$h/../driver/t40}; N=check_t40_blocks_2133
[ -f "$d/tx_isp_t40_recovered.c" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
fn() { awk -v h="$2" '!p&&index($0,h)==1{b="";p=1} p==1{b=b $0 "\n"; if(/;$/){p=0} else if(/^\{/){p=2; printf "%s",b; next}} p==2{print} p==2&&/^}/{exit}' "$1"; }
run() { # driver directory
	r=$1/tx_isp_t40_recovered.c; b=0
	grep -q '^module_param_named(isr_oem_hw_refresh' "$r" && { echo "FAIL: isr_oem_hw_refresh can be switched on in a running module"; b=1; }
	fn "$r" 'static void regtrace_frame_done_tuning_follow(' > "$T/follow"
	[ "$(grep -c 'regtrace_t40_running_mode_lock' "$T/follow")" = 2 ] && grep -q 'if (!mutex_trylock' "$T/follow" && [ "$(grep -c '^ *return;' "$T/follow")" = 1 ] &&
		grep -B1 '^}' "$T/follow" | grep -q 'mutex_unlock(' || { echo "FAIL: the frame-done follow runs against a day/night switch"; b=1; }
	grep -q 't40_aet_parse(.*tparamsN' "$r" && { echo "FAIL: the AE parses the bank in use without the lock"; b=1; }
	fn "$r" 'char* tisp_awb_set_statis_localtion(' | grep -q '^        return NULL;' || { echo "FAIL: AWB statistics position without an AWB context"; b=1; }
	grep -A1 '^        t40_lsc_mesh_bad = lsc_ret != 0;' "$r" | grep -q '^        t40_lsc_top_bit();' || { echo "FAIL: lens shading runs without a usable mesh"; b=1; }
	{
		fn "$r" 'static int regtrace_t40_apply_dmsc_sharpness('
		fn "$r" 'int32_t tisp_gib_a_gian_update('
		fn "$r" 'static int t40_f3a_bank_parse('
		fn "$1/tx_isp_t40_lce.h" 'static void t40_lce_top_change('
		fn "$1/tx_isp_t40_lce.h" 'static void t40_lce_debug_get('
		fn "$1/tx_isp_t40_adr.h" 'static void t40_adr_ev_update('
	} > "$T/blk.inc"
	for f in 'int t40_f3a_bank_parse(void) { return -1; }' 'void t40_lce_top_change(void) { }' 'void t40_lce_debug_get(void *d) { memset(d, 0, 8); }'; do
		n=${f#* }; n=${n%%(*}; grep -q "^static .*$n(" "$T/blk.inc" || echo "static $f" >> "$T/blk.inc"
	done
	${HOSTCC:-cc} -std=gnu11 -O1 -w -fno-strict-aliasing -I"$T" -o "$T/host" "$h/t40_blocks_2133_host.c" 2> "$T/err" || { head -5 "$T/err"; return 3; }
	timeout 20 "$T/host" || b=1
	return $b
}
run "$d" || { echo "$N: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "$N: ok"; exit 0; }
k=0
while IFS='@' read -r file m; do
	rm -rf "$T/m"; mkdir "$T/m"; cp "$d/tx_isp_t40_recovered.c" "$d/tx_isp_t40_adr.h" "$d/tx_isp_t40_lce.h" "$T/m/"
	sed "$m" "$d/$file" > "$T/m/$file"
	cmp -s "$d/$file" "$T/m/$file" && { echo "mutation does not apply: $m"; exit 1; }
	(run "$T/m") > "$T/out" 2>&1; rc=$?
	[ $rc = 1 ] || { echo "mutation rc $rc, not killed: $m"; exit 1; }
	k=$((k + 1))
done <<'EOF'
tx_isp_t40_recovered.c@s/value += (int32_t)((target - value) \* (sharpness - 128U)) \/ 128;/value += ((target - value) * (sharpness - 128U)) >> 7;/
tx_isp_t40_recovered.c@/^int32_t tisp_gib_a_gian_update(/,/^}/s/return ret == 1;/return ret;/
tx_isp_t40_recovered.c@/^static int t40_f3a_bank_parse(/,/^}/s/^    if (!mutex_trylock.*/    if (0)/
tx_isp_t40_recovered.c@/^static int t40_f3a_bank_parse(/,/^}/s/^    mutex_unlock(.*//
tx_isp_t40_recovered.c@/^static void regtrace_frame_done_tuning_follow(/,/^}/s/^    mutex_unlock(.*//
tx_isp_t40_lce.h@s/^		t40_lce_refresh = start == 1 ? 3 : 4;/		t40_lce_refresh = 4;/
tx_isp_t40_lce.h@s/^			t40_lce_identity(t40_lce);$/			;/
tx_isp_t40_adr.h@/^static void t40_adr_ev_update(/,/^}/s/!regtrace_t40_adr_active)/!regtrace_t40_adr_active || t40_adr_ev_top == ev)/
EOF
echo "$N: $k/$k mutations killed"
