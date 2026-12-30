#!/bin/sh
# check_t40_lsc_refused_2612.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #2612)
# T40 lens shading with a tuning bank whose mesh does not fit the picture: the block stays bypassed (TOP bit 1) after the block
# init and over every day/night switch, until a bank with a usable mesh comes.  Runs the bank gate, the init and the switch code
# of the driver with the real tx_isp_t40_lsc_lit.inc; a refused word count must not reach the
# per-frame gain and colour-temperature follow (guard page behind the buffers).
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
h=$(cd "$(dirname "$0")" && pwd); d=$(cd "${1:-$h/../driver/t40}" && pwd); N=check_t40_lsc_refused_2612
[ -f "$d/tx_isp_t40_recovered.c" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
cut_fn() { awk -v h="$2" 'index($0, h) == 1 { p = 1 } p { print } p && /^}/ { exit }' "$1"; }
run() { # directory
	r=$1/tx_isp_t40_recovered.c
	{
		grep '^static bool t40_lsc_mesh_ok' "$r"
		cut_fn "$r" 'static void t40_lsc_top_bit('
		cut_fn "$r" 'static bool regtrace_t40_lsc_bank_matches('
		echo 'static void gate(const uint8_t *flags) {'
		cut_fn "$r" 'static void regtrace_t40_apply_raw_tuning_gates(' | awk '/^    if \(flags\[1\]\) \{/ { p = 1 } p { print } p && /^    }$/ { exit }'
		echo '}'
		echo 'static void start_gate(const uint8_t *flags) {'
		cut_fn "$r" 'static int regtrace_isp_block_init_once(' | grep '^    t40_lsc_mesh_ok = false;'
		echo 'gate(flags); }'
		echo 'static void block_init(uint32_t nbuf) {'
		cut_fn "$r" 'static int regtrace_isp_block_init_once(' | awk '/^    if \(regtrace_enable_lsc_lit\) \{/ { p = 1 } p { print } p && /^    }$/ { exit }'
		echo '}'
		echo 'static int dn_switch(uint32_t nbuf, uint32_t width, uint32_t height) { int ret = 0, subret = 0;'
		cut_fn "$r" 'static int regtrace_t40_refresh_daynight_pipeline(' | awk '/^    if \(regtrace_enable_lsc_lit/ { p = 1 } /^    if \(regtrace_t40_quality_profile/ { exit } p { print }'
		echo 'return ret; }'
	} > "$T/lsc_flow.inc"
	${HOSTCC:-cc} -std=gnu11 -O1 -g -w -fno-strict-aliasing -I"$T" -DLSC_INC="\"$1/tx_isp_t40_lsc_lit.inc\"" \
		-o "$T/host" "$h/t40_lsc_refused_2612_host.c" 2> "$T/err" || { head -5 "$T/err"; return 3; }
	timeout 20 "$T/host" > "$T/run" 2>&1; rc=$?
	grep -m4 -E '^FAIL' "$T/run"
	return $rc
}
run "$d" || { echo "$N: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "$N: ok"; exit 0; }
k=0
while IFS='@' read -r file m; do
	rm -rf "$T/m"; mkdir "$T/m"; cp "$d/tx_isp_t40_recovered.c" "$d/tx_isp_t40_lsc_lit.inc" "$T/m/"
	sed "$m" "$d/$file" > "$T/m/$file"
	cmp -s "$d/$file" "$T/m/$file" && { echo "mutation does not apply: $m"; exit 1; }
	(run "$T/m") > "$T/out" 2>&1; rc=$?
	[ $rc = 1 ] || { echo "mutation rc $rc, not killed: $m"; head -3 "$T/out"; exit 1; }
	k=$((k + 1))
done <<'EOF'
tx_isp_t40_recovered.c@s/^        t40_lsc_mesh_ok = lsc_ret == 0;.*/        t40_lsc_mesh_ok = true;/
tx_isp_t40_recovered.c@/^static int regtrace_t40_refresh_daynight_pipeline(/,/^}/s/^        t40_lsc_top_bit();//
tx_isp_t40_recovered.c@s/^            t40_lsc_mesh_ok = subret == 0;//
tx_isp_t40_recovered.c@s/^            t40_lsc_mesh_ok = subret == 0;/            t40_lsc_mesh_ok = false;/
tx_isp_t40_recovered.c@s/^    if (!t40_lsc_mesh_ok || (regtrace_t40_force_bypass \& BIT(1)))/    if (!t40_lsc_mesh_ok)/
tx_isp_t40_recovered.c@s/^    if (!t40_lsc_mesh_ok || (regtrace_t40_force_bypass \& BIT(1)))/    if (regtrace_t40_force_bypass \& BIT(1))/
tx_isp_t40_recovered.c@s/^        t40_lsc_top_bit();      .*/        regtrace_t40_quality_top40_final \&= ~BIT(1);/
tx_isp_t40_recovered.c@s/^    t40_lsc_mesh_ok = false;//
tx_isp_t40_lsc_lit.inc@s/words > LSC_LIT_MAX_WORDS/words > 65535/
tx_isp_t40_lsc_lit.inc@s/^	if (lsc_lit_valid_judge(height, width, cell_h, cell_w, count) < 0) {/	if (0) {/
EOF
echo "$N: $k/$k mutations killed"
