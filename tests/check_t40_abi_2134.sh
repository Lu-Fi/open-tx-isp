#!/bin/sh
# check_t40_abi_2134.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #2134)
# T40 ioctl / ABI findings of the 2026-12-24 review: a tuning set made while the block init runs is applied after it, SwitchBin
# loads the file it names and leaves the bank in use alone, SET / GET default bin path share one store (stock 0x12398), a failed
# VIDEO_S_STREAM stops the slots it started, a forced exposure the sensor refused is sent again, a failed probe takes its
# /proc files along, and a second ISP module fails to load.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
h=$(cd "$(dirname "$0")" && pwd); d=${1:-$h/../driver/t40}; N=check_t40_abi_2134
[ -f "$d/tx_isp_t40_recovered.c" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
fn() { awk -v h="$2" '!p&&index($0,h)==1{b="";p=1} p==1{b=b $0 "\n"; if(/;$/){p=0} else if(/^\{/){p=2; printf "%s",b; next}} p==2{print} p==2&&/^}/{exit}' "$1"; }
has() { # function head, fixed text, what is wrong without it
	fn "$r" "$1" | grep -qF -- "$2" || { echo "FAIL: $3"; b=1; }
}
run() { # source
	r=$1; b=0
	has 'static long regtrace_tx_isp_ioctl(' 'memcpy((char *)core + T40_CORE_BIN_PATH + 68 * bp.vinum, bp.path' 'SetDefaultBinPath is not stored where GetDefaultBinPath reads'
	has 'int32_t tx_isp_video_s_stream(' 'unwind = (char *)link_arg + slot_offset;' 'a failed VIDEO_S_STREAM stops other slots than the started ones'
	has 'static int regtrace_ae_sensor_apply_maybe(' 'forced_applied[channel] = 0;' 'an exposure the sensor refused is not sent again'
	has 'int tx_isp_core_probe(' 't40_isp_proc_core_remove();' 'a failed core probe leaves /proc files on the freed object'
	has 'int tx_isp_fs_remove(' 'fs_isp_ch0_pdtime = 0;' 'pointer into the freed frame source object'
	has 'noinline ssize_t t40_video_input_cmd_set(' 'kzalloc(count + 2, GFP_KERNEL)' 'sen_reg without a register reads past the buffer'
	fn "$r" 'static int regtrace_register_one_misc(' | grep -q EBUSY && { echo "FAIL: the module loads without its nodes next to another ISP module"; b=1; }
	fn "$r" 'static long regtrace_isp_m0_default_tuning_ioctl(' | grep -q '\*(uint32_t \*)(tuning + 0x20) = READ_ONCE(regtrace_running_mode)' || { echo "FAIL: the antiflicker set does not go to the bank of the running mode"; b=1; }
	{
		fn "$r" 'static bool t40_pset_wanted('
		fn "$r" 'static void t40_pset_record('; fn "$r" 'static bool t40_pset_record('
		fn "$r" 'static void t40_pset_replay('
	} > "$T/pset.inc"
	grep -q '^static void t40_pset_record' "$T/pset.inc" && sed -i '/^static void t40_pset_record/,/^}/{s/^static void/static bool/;s/return;/return true;/}' "$T/pset.inc"
	fn "$r" 'static uint32_t regtrace_tiziano_load_parameters_safe(' > "$T/load.inc"
	${HOSTCC:-cc} -std=gnu11 -O1 -w -fno-strict-aliasing -I"$T" -o "$T/host" "$h/t40_abi_2134_host.c" 2> "$T/err" || { head -5 "$T/err"; return 3; }
	timeout 20 "$T/host" || b=1
	return $b
}
run "$d/tx_isp_t40_recovered.c" || { echo "$N: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "$N: ok"; exit 0; }
k=0
while read -r m; do
	sed "$m" "$d/tx_isp_t40_recovered.c" > "$T/m.c"
	cmp -s "$d/tx_isp_t40_recovered.c" "$T/m.c" && { echo "mutation does not apply: $m"; exit 1; }
	(run "$T/m.c") > "$T/out" 2>&1; rc=$?
	[ $rc = 1 ] || { echo "mutation rc $rc, not killed: $m"; exit 1; }
	k=$((k + 1))
done <<'EOF'
/^static bool t40_pset_wanted(/,/^}/s/t40_pset_live/regtrace_isp_block_init_ran/
/^static void t40_pset_replay(const char \*where)$/,/^}/s/^        goto again;.*/        ;/
/^static void t40_pset_replay(const char \*where)$/,/^}/s/^        WRITE_ONCE(t40_pset_live, true);/        ;/
s/^        path = (const char \*)path_arg + 4;/        path = (const char *)path_arg;/
s/^    if (path_arg && ((const char \*)path_arg)\[4\])$/    if (path_arg)/
s/^    if (!path_arg)$/    if (1)/
s/^    mutex_lock(&regtrace_t40_running_mode_lock);$/;/
s/^            unwind = (char \*)link_arg + slot_offset;/            unwind = (char *)link_arg + (slot_offset << 2);/
EOF
echo "$N: $k/$k mutations killed"
