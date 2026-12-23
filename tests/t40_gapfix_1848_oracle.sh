#!/bin/sh
# t40_gapfix_1848_oracle.sh: openimp #1848 .. #1855 (T40 proof-gap review) in Unicorn: the vendor tx-isp-t40.ko vs ours
# (tools/ko_emu/t33_binoracle.py with the hand state specs tools/ko_emu/hand_t40/<function>.spec) for
#   tx_isp_fs_probe (#1848, #1867)      tx_isp_csi_probe (#1849)                tx_isp_vic_activate_subdev (#1850)
#   subdev_sensor_ops_enum_input (#1851) Tzn_Msca_Shd_mask (#1852)               tx_isp_frame_chan_misc_register (#1853)
#   vic_sensor_ops_sync_sensor_attr (#1854)                                      tx_isp_csi_activate_subdev (#1855)
# Every spec fails on the lift before the fix (origin/next 1fa0dea09: 243 .. 600 of 600 cases per function).
# Needs T40_OEM_KO, T40_RECOVERED_O (tests/t40_recovered_o.sh) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_gapfix_1848_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
bad=0
for f in tx_isp_fs_probe tx_isp_csi_probe tx_isp_vic_activate_subdev subdev_sensor_ops_enum_input Tzn_Msca_Shd_mask \
	tx_isp_frame_chan_misc_register vic_sensor_ops_sync_sensor_attr tx_isp_csi_activate_subdev; do
	out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T40_OEM_KO" "$T40_RECOVERED_O" \
		"$H/../tools/ko_emu/hand_t40/$f.spec" --n "${N:-600}" 2>&1) ||
		{ echo "t40_gapfix_1848_oracle: FAIL $f"; echo "$out" | grep -v '^MISMATCH' | tail -4; echo "$out" | grep -m2 '^MISMATCH' | cut -c1-400; bad=1; continue; }
	echo "$out" | grep '^t33_binoracle:' | sed "s/^/$f: /"
done
[ $bad = 0 ] || exit 1
echo "t40_gapfix_1848_oracle: ok"
