#!/bin/sh
# t40_csi_probe_1849_oracle.sh: openimp #1849, tx_isp_csi_probe (stock 0x81d0) in Unicorn: the vendor tx-isp-t40.ko vs ours
# (tools/ko_emu/t33_binoracle.py with the hand state spec tools/ko_emu/hand_t40/tx_isp_csi_probe.spec).  The whole
# 648-byte device block is compared after the call, so every store of the probe counts (stock 0x8354..0x83ec).
# The spec fails on the lift before d6434e3b8 (stores at +0x21c/+0x220/+0x23c/+0x24c, +0x238/+0x264 left 0).
# Needs T40_OEM_KO, T40_RECOVERED_O (tests/t40_recovered_o.sh) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_csi_probe_1849_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
out=$(python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T40_OEM_KO" "$T40_RECOVERED_O" \
	"$H/../tools/ko_emu/hand_t40/tx_isp_csi_probe.spec" --n "${N:-600}" 2>&1) ||
	{ echo "t40_csi_probe_1849_oracle: FAIL tx_isp_csi_probe"; echo "$out" | grep -v '^MISMATCH' | tail -4; echo "$out" | grep -m2 '^MISMATCH' | cut -c1-400; exit 1; }
echo "$out" | grep -q '^t33_binoracle:.* 0 mismatches' ||
	{ echo "t40_csi_probe_1849_oracle: FAIL tx_isp_csi_probe (no 0-mismatch summary)"; echo "$out" | tail -3; exit 1; }
echo "$out" | grep '^t33_binoracle:' | sed 's/^/tx_isp_csi_probe: /'
echo "t40_csi_probe_1849_oracle: tx_isp_csi_probe oracle ok"
