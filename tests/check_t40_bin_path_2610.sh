#!/bin/sh
# check_t40_bin_path_2610.sh [--mutate] [driver/t40]   (Lu-Fi/openimp #2610)
# The default bin path (IMP_ISP_SetDefaultBinPath) and the SwitchBin name come from the application.  Stock uses the stored
# path as the sprintf format (tx_isp_switch_bin, tx_isp_get_default_bin_path), so "%200d" writes over the kernel stack.
# Runs the set, get and switch code of the driver with such paths, and scans the T40 sources for a printf-like call whose
# format is not a constant.
mut=0; [ "$1" = --mutate ] && { mut=1; shift; }
h=$(cd "$(dirname "$0")" && pwd); d=${1:-$h/../driver/t40}; N=check_t40_bin_path_2610
[ -f "$d/tx_isp_t40_recovered.c" ] || { echo "usage: $0 [--mutate] [driver/t40]" >&2; exit 2; }
T=$(mktemp -d) || exit 2
trap 'rm -rf "$T"' EXIT
run() { # directory
	r=$1/tx_isp_t40_recovered.c; b=0
	python3 -I "$h/user_format_scan.py" "$1" > "$T/scan"
	[ -s "$T/scan" ] || { echo "FAIL: the scan found not even the known calls"; b=1; }
	grep -vE 'isp_printf\(\.\.\. (what|text->fmt_done|text->fmt_config|fmt|\(const char \*\)\(uintptr_t\)a1) \.\.\.\)|private_kthread_run\(\.\.\. const char \*name \.\.\.\)' "$T/scan" &&
		{ echo "FAIL: format that is not a constant (above)"; b=1; }
	{
		awk '/^uint32_t tx_isp_switch_bin_isra_22\(.*\)$/ { p = 1 } p { print } p && /^}/ { exit }' "$r"
		echo 'static long get_ioctl(uint32_t *req, uint32_t dev, unsigned long arg) { uint32_t core; switch (0xc004542bU) {'
		awk '/^    case 0xc004542b:/ { p = 1 } p && /^    case 0xc004542e:/ { exit } p { print }' "$r"
		echo '} return 0; }'
		echo 'static long set_ioctl(unsigned int cmd, unsigned long arg) { long ret;'
		awk '/^    if \(cmd == REGTRACE_TISP_VIDIOC_SET_DEFAULT_BIN_PATH\) \{/ { p = 1 } p { print } p && /^    }/ { exit }' "$r"
		echo 'return -1; }'
	} > "$T/path.inc"
	${HOSTCC:-cc} -std=gnu11 -O1 -pthread -w -fno-strict-aliasing -fno-builtin -I"$T" -o "$T/host" "$h/t40_bin_path_2610_host.c" 2> "$T/err" ||
		{ head -5 "$T/err"; return 3; }
	timeout 20 "$T/host" || b=1
	return $b
}
run "$d" || { echo "$N: FAIL"; exit 1; }
[ $mut = 1 ] || { echo "$N: ok"; exit 0; }
k=0
while read -r m; do
	rm -rf "$T/m"; mkdir "$T/m"; sed "$m" "$d/tx_isp_t40_recovered.c" > "$T/m/tx_isp_t40_recovered.c"
	cmp -s "$d/tx_isp_t40_recovered.c" "$T/m/tx_isp_t40_recovered.c" && { echo "mutation does not apply: $m"; exit 1; }
	(run "$T/m") > "$T/out" 2>&1; rc=$?
	[ $rc = 1 ] || { echo "mutation rc $rc, not killed: $m"; head -3 "$T/out"; exit 1; }
	k=$((k + 1))
done <<'EOF'
s/^        strlcpy(req.path, \(.*\), sizeof(req.path));$/        sprintf(req.path, \1);/
s/^    req.path\[sizeof(req.path) - 1\] = '.0';.*//
s/^        strlcpy((char \*)&req\[1\], \(.*\), 64);$/        sprintf((char *)\&req[1], \1);/
s/^        strlcpy((char \*)&req\[1\], \(.*\), 64);$/        strlcpy((char *)\&req[1], \1, 128);/
s/^            bp.path\[sizeof(bp.path) - 1\] = '.0';//
s/^    file = filp_open(path, O_RDONLY, 0);$/&printk(path);/
EOF
echo "$N: $k/$k mutations killed"
