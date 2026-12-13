#!/bin/sh
# t40_tccm_1419_oracle.sh: openimp #1419 in Unicorn (tools/ko_emu/t33_binoracle.py, spec t40_tccm_1419.spec):
# vendor tx-isp-t40.ko tisp_bcsh_Tccm_RGBYUV vs our readable rewrite (sign/magnitude A*B*C products
# by fix_point_mult2_32, hue rotation by the 5th argument, round-toward-zero shift).  Needs T40_OEM_KO,
# T40_RECOVERED_O (tx_isp_t40_recovered.o of this tree, Kbuild flags) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_tccm_1419_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T40_OEM_KO" "$T40_RECOVERED_O" "$H/t40_tccm_1419.spec" --n "${N:-2000}" && python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T40_OEM_KO" "$T40_RECOVERED_O" "$H/t40_tccm_1419_wide.spec" --n "${N:-1000}" || { echo "t40_tccm_1419_oracle: FAIL"; exit 1; }
echo "t40_tccm_1419_oracle: ok"
