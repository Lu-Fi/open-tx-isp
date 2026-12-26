#!/bin/sh
# check_t40_ccm_route_2130.sh [--mutate] [driver/t40]   (openimp #2130)
# T40 Set/GetCCMAttr: CCM / BCSH routing and the saturation flag like stock tisp_s_ccm_attr 0x72418 (host run of the real bodies),
# GetAwbAttr gives back the custom block that was set (source guard).
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); f=${1:-$H/../driver/t40}/tx_isp_t40_recovered.c
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT
fn() { awk -v n="$2" 'index($0, n) == 1 && !/;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
check() {
	{ grep '^static uint8_t t40_bcsh_ctrl\[40\]' "$1"; for q in 'void t40_ccm_attr_to_bcsh(' 'int t40_ccm_attr_set(' 'int t40_ccm_attr_get('; do fn "$1" "static $q"; done; } > "$W/b.inc"
	[ "$(grep -c '^}' "$W/b.inc")" = 3 ] || { echo "check_t40_ccm_route_2130: bodies not found"; return 1; }
	${CC:-cc} -O1 -w -DBODY_INC="\"$W/b.inc\"" "$H/t40_ccm_route_2130_host.c" -o "$W/h" || { echo "check_t40_ccm_route_2130: host build failed"; return 2; }
	"$W/h" || return 1
	fn "$1" 'static void regtrace_t40_awb_attr_snapshot(' | grep -q '^    attr->custom = t40_awb_set_custom;' &&
		fn "$1" 'static int regtrace_t40_tuning_set_awb_attr(' | grep -q '^    t40_awb_set_custom = attr.custom;' &&
		fn "$1" 'int32_t tisp_s_awb_attr(' | grep -q '^        t40_awb_set_custom = attr->custom;' ||
		{ echo "check_t40_ccm_route_2130: the AWB custom block is not kept"; return 1; }
}
check "$f" || exit 1
if [ $mut = 1 ]; then
	k=0; n=0
	m() {
		n=$((n + 1)); sed "$1" "$f" > "$W/x.c"; cmp -s "$f" "$W/x.c" && { echo "check_t40_ccm_route_2130: mutant $n changes nothing"; return; }
		check "$W/x.c" > /dev/null 2>&1; [ $? = 1 ] && k=$((k + 1)) || echo "check_t40_ccm_route_2130: mutant $n survived: $1"
	}
	m 's/^        ((uint8_t \*)attr)\[1\] = 0;$/        ;/'
	m 's/^            ((uint8_t \*)attr)\[1\] = buf\[1\] != 0;$/            ;/'
	m 's/^    if ((top & BIT(15)) || !(top & BIT(9)))$/    if (1)/'
	m 's/^    if (!ret && !(top & BIT(15))) {$/    if (!ret \&\& !(top \& BIT(9))) {/'
	m 's/^    if (!ret && !(top & BIT(15))) {$/    if (!(top \& BIT(15))) {/'
	m 's/^            attr\[1\] = attr\[5\] = attr\[9\] = 1024U;$/            attr[1] = 1024U;/'
	m '/^    t40_bcsh.in\[BI_USER_CCM_B\] = buf\[1\];$/d'
	m '/^    if (!(top & (BIT(15) | BIT(9))) && t40_bcsh_ctrl\[1\] == 1)$/,+1d'
	m 's/== BIT(9) ? t40_bcsh_ctrl : t40_ccm_ctrl/== BIT(15) ? t40_bcsh_ctrl : t40_ccm_ctrl/'
	m '/^    t40_awb_set_custom = attr.custom;$/d'
	m '/^    attr->custom = t40_awb_set_custom;$/d'
	[ $k = $n ] || exit 1
	echo "check_t40_ccm_route_2130: $k/$n mutants killed"
fi
echo "check_t40_ccm_route_2130: ok"
