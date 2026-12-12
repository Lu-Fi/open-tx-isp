#!/bin/sh
# t40_g_ctrl_oracle.sh: openimp #539 in Unicorn (tools/ko_emu/oracle_t40_g_ctrl.py): vendor vs ours for
# tx_isp_core_ops_g_ctrl on every vendor-equal control id (call log, return, heap).  Needs T40_OEM_KO,
# T40_RECOVERED_NOINL_O (tx_isp_t40_recovered.o of this tree, t40_recovered_o.sh --noinline: Kbuild flags plus -fno-inline -fno-ipa-cp -fno-ipa-vrp
# -fno-ipa-bit-cp -fno-ipa-pure-const -fno-ipa-ra -fno-ipa-icf -fno-ipa-sra -fno-ipa-modref so each getter stays a call) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_g_ctrl_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
python3 "$H/../tools/ko_emu/oracle_t40_g_ctrl.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-30}" --ids vendor --unsafe || { echo "t40_g_ctrl_oracle: FAIL"; exit 1; }
echo "t40_g_ctrl_oracle: ok"
