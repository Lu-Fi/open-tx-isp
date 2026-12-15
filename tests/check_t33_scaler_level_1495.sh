#!/bin/sh
# check_t33_scaler_level_1495.sh [--mutate] [driver]   (Lu-Fi/openimp#1495)
# T33 IMP_ISP_Tuning_SetScalerLevel like the vendor (tx-isp-t33.ko tisp_set_scaler_level_control 0xf9c08 ->
# tisp_set_scaler_level_control_set 0xd5b94): the T33 build routes the tuning entry into the proven port
# t33_set_scaler_level_control_set (set >= 3 / set not enabled / bad mode -> -1, level curve, slot 6, curve write,
# slot 1) on msca_info[0] and mscaCfgMode; T32 (vendor stub returning 0) keeps the stored copy.  Source check +
# mutations; the port itself is proven by tests/t33_binoracle r11E.
mut=0
[ "$1" = "--mutate" ] && { mut=1; shift; }
d=${1:-$(dirname "$0")/../driver}
ctl=$d/t32/tx_isp_t32_tunctl.c; osd=$d/t33/tx_isp_t33_osd.c; hdr=$d/t32/tx_isp_t33_r11E.h
[ -f "$ctl" ] && [ -f "$osd" ] && [ -f "$hdr" ] || { echo "usage: $0 [--mutate] [driver]" >&2; exit 2; }
check() {	# ctl osd hdr
	c=$(awk '/^#ifdef TX_ISP_T33$/ {buf=""; on=1} on{buf=buf $0 "\n"} /^#endif/ {if (on && buf ~ /t32_tx_os_tisp_set_scaler_level_control/) {printf "%s", buf; exit} on=0}' "$1")
	[ -n "$c" ] || { echo "check_t33_scaler_level_1495: no T33 branch of the scaler level entry"; return 1; }
	echo "$c" | grep -q 'return t33_msca_scaler_level_set(ch, buf);' &&
		echo "$c" | grep -q '^#else' && echo "$c" | grep -q 't32_tc_put(t32_tc\[ch\].scaler, buf, 12)' ||
		{ echo "check_t33_scaler_level_1495: T33 entry not routed to the MSCA port (T32 keeps the copy)"; return 1; }
	grep -q 'r = t33_set_scaler_level_control_set(msca_info, mscaCfgMode, 0, buf);' "$2" &&
		grep -q '^T33_OSD_LOCKED(t33_msca_scaler_level_set)' "$2" &&
		grep -q 'if (ch >= T33_OSD_CH || !attr_get())' "$2" ||
		{ echo "check_t33_scaler_level_1495: MSCA port not called on the live state"; return 1; }
	grep -q '^	r = t33_set_scaler_level_control_set(msca_info, mscaCfgMode, 0, buf);' "$2" &&
		awk '/r = t33_set_scaler_level_control_set\(msca_info/ {on=1} on && /refresh_done\(!r\);/ {ok=1} /^}/ {on=0} END {exit !ok}' "$2" &&
		grep -q 'Beyond vendor (user OK 2026-12-15' "$2" ||
		{ echo "check_t33_scaler_level_1495: list 23 refresh only on success, marked beyond vendor, is missing"; return 1; }
	grep -q '^	if (s > 2) {' "$3" && grep -q 'if (b\[202 + s\] != 1) {' "$3" &&
		grep -q 'tisp_reg_write_t33(ch, 23, cfg_mode ? 6 : 0xf004c, bypass);' "$3" &&
		grep -q 'tisp_msca_t33_ch_curve_write(ch, s);' "$3" &&
		grep -q 'tisp_reg_write_t33(ch, 23, cfg_mode ? 1 : 0xf0010, 1);' "$3" ||
		{ echo "check_t33_scaler_level_1495: port lost a vendor check or register write"; return 1; }
	return 0
}
check "$ctl" "$osd" "$hdr" || exit 1
if [ $mut = 1 ]; then
	tmp=$(mktemp -d) || exit 2
	mt() {	# file sed-expr
		sed "$2" "$1" > "$tmp/m"
		cmp -s "$1" "$tmp/m" && { echo "check_t33_scaler_level_1495: mutation did not apply: $2"; rm -rf "$tmp"; exit 1; }
		case $1 in "$ctl") a="$tmp/m $osd $hdr";; "$osd") a="$ctl $tmp/m $hdr";; *) a="$ctl $osd $tmp/m";; esac
		if check $a >/dev/null; then echo "check_t33_scaler_level_1495: mutation not detected: $2"; rm -rf "$tmp"; exit 1; fi
	}
	mt "$ctl" 's/return t33_msca_scaler_level_set(ch, buf);/return t32_tc_put(t32_tc[ch].scaler, buf, 12);/'
	mt "$ctl" 's/^#else$/#elif 0/'
	mt "$osd" 's/r = t33_set_scaler_level_control_set(msca_info, mscaCfgMode, 0, buf);/r = 0;/'
	mt "$osd" 's/^T33_OSD_LOCKED(t33_msca_scaler_level_set)//'
	mt "$osd" 's/refresh_done(!r);/refresh_done(1);/'
	mt "$osd" 's/refresh_done(!r);/(void)r;/'
	mt "$osd" 's/Beyond vendor (user OK 2026-12-15/Vendor equal (user OK 2026-12-15/'
	mt "$hdr" 's/^	if (s > 2) {/	if (s > 3) {/'
	mt "$hdr" 's/if (b\[202 + s\] != 1) {/if (b[202 + s] == 7) {/'
	mt "$hdr" 's/cfg_mode ? 6 : 0xf004c, bypass/cfg_mode ? 6 : 0xf0050, bypass/'
	mt "$hdr" 's/tisp_msca_t33_ch_curve_write(ch, s);/(void)s;/'
	rm -rf "$tmp"
fi
echo "check_t33_scaler_level_1495: ok"
