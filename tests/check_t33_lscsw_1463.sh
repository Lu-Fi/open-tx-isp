#!/bin/sh
# check_t33_lscsw_1463.sh [driver]   (Lu-Fi/openimp#1463)
# A T33 bin switch rebuilds the LSC tables unflipped (vendor tisp_lsc_switch_para); the switch must re-apply the
# orientation the old tables carried (t33_lsc_mf) through t33_lsc_hvflip, default on (lsc_sw_keep 0).
d=${1:-$(dirname "$0")/../driver}
f=$d/t32/tx_isp_t32_hw.c
[ -f "$f" ] || { echo "check_t33_lscsw_1463: missing $f" >&2; exit 2; }
fail=0
b=$(awk 'index($0, "static noinline_for_stack void t33_sw_tone(") == 1 {on = 1} on {print} on && /^}[[:space:]]*$/ {exit}' "$f")
echo "$b" | awk '/mf = t33_lsc_mf;/ {m = NR} /t33_lsc_mf = 0;/ {z = NR} /t33_lsc_switch_para\(0,/ {s = NR}
	/if \(mf && !t33_lsc_sw_keep\)/ {k = NR} /t33_lsc_hvflip\(0, mf & 1U, \(mf >> 1\) & 1U\);/ {h = NR}
	END {exit !(m && z > m && s > z && k > s && h == k + 1)}' ||
	{ echo "check_t33_lscsw_1463: t33_sw_tone does not re-apply the LSC orientation after the switch"; fail=1; }
grep -q '^static unsigned int t33_lsc_sw_keep;$' "$f" || { echo "check_t33_lscsw_1463: lsc_sw_keep must default to 0"; fail=1; }
# t33_lsc_hvflip must exchange from the fresh tables (mf 0) by the requested orientation
grep -q 't33_lsc_mf_delta(&t33_lsc_mf, flip, mirror, &df, &dm);' "$f" ||
	{ echo "check_t33_lscsw_1463: t33_lsc_hvflip no longer works on the delta against t33_lsc_mf"; fail=1; }
[ $fail -eq 0 ] && echo "check_t33_lscsw_1463: ok"
exit $fail
