#!/bin/sh
# check_t40_top_gates_2126.sh [--mutate] [driver/t40]   (openimp #2126)
# T40 TOP control words from the bank flags like stock tisp_main_init 0x1e2f8: bit 8 = DMSC, bit 13 = MDNS, 0x6c from the day bank.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t40}/tx_isp_t40_recovered.c
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" 'index($0, n) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	for q in 'void t40_lsc_top_bit(' 'uint32_t regtrace_t40_gates_reg6c_pack(' 'void regtrace_t40_gates_commit_reg6c(' 'void regtrace_t40_apply_raw_tuning_gates('; do fn "$1" "static $q"; done > "$W/b.inc"
	[ "$(grep -c '^}' "$W/b.inc")" = 4 ] || { echo "check_t40_top_gates_2126: bodies not found"; return 1; }
	${CC:-cc} -O1 -w -DBODY_INC="\"$W/b.inc\"" "$H/t40_top_gates_2126_host.c" -o "$W/h" || { echo "check_t40_top_gates_2126: host build failed"; return 2; }
	"$W/h" || return 1
	fn "$1" 'static int regtrace_isp_block_init_once(' | grep -q '^    regtrace_t40_gates_commit_reg6c(true);' &&
		fn "$1" 'static int regtrace_t40_refresh_daynight_pipeline(' | grep -q '^    regtrace_t40_gates_commit_reg6c(false);' ||
		{ echo "check_t40_top_gates_2126: 0x6c not written by the block init"; return 1; }
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	k=0; n=0
	m() {
		n=$((n + 1)); sed "$1" "$f" > "$W/x.c"; cmp -s "$f" "$W/x.c" && { echo "check_t40_top_gates_2126: mutant $n changes nothing"; return; }
		check "$W/x.c" > /dev/null 2>&1; [ $? = 1 ] && k=$((k + 1)) || echo "check_t40_top_gates_2126: mutant $n survived: $1"
	}
	m 's/!regtrace_disable_dmsc_lit && !flags\[8\];/!regtrace_disable_dmsc_lit \&\& !flags[13];/'
	m 's/regtrace_t40_quality_profile >= 1U && !flags\[13\];/regtrace_t40_quality_profile >= 1U;/'
	m 's/^    if (flags\[8\])   .*/    if (!regtrace_enable_dmsc_lit)/'
	m 's/^    if (regtrace_enable_mdns)$/    if (regtrace_enable_dmsc_lit)/'
	m 's/^        if (!init || !tparams_day)$/        if (!tparams_day)/'
	m 's/regtrace_t40_gates_reg6c_pack((uint32_t)tparams_day, regtrace_t40_gates_offset_now)/regtrace_t40_gates_reg6c_value/'
	m 's/(nbuf + gate_off + 0x40U);/(nbuf + 0x40U);/'
	m 's/^    regtrace_t40_gates_commit_reg6c(true);/    regtrace_t40_gates_commit_reg6c(false);/'
	[ $k = $n ] || exit 1
	echo "check_t40_top_gates_2126: $k/$n mutants killed"
fi
echo "check_t40_top_gates_2126: ok"
