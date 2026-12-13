#!/bin/sh
# t41_bcsh_ct_1407_oracle.sh: openimp #1407 in Unicorn (tools/ko_emu/t33_binoracle.py, spec t41_bcsh_ct_1407.spec):
# vendor tx-isp-t41.ko tisp_bcsh_interp_by_ct vs our readable rewrite (CT knots, segment state, 9-entry s16
# interpolation with mult/madd + signed div, manual round/clamp path, force argument).  Needs T41_OEM_KO,
# T41_RECOVERED_O (tx_isp_t41_recovered.o of this tree, Kbuild flags) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T41_OEM_KO:-}" ] || [ ! -r "${T41_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t41_bcsh_ct_1407_oracle: SKIP (T41_OEM_KO / T41_RECOVERED_O / python3 unicorn+pyelftools missing)"
	[ -z "${T41_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T41_OEM_KO" "$T41_RECOVERED_O" "$H/t41_bcsh_ct_1407.spec" --n "${N:-2000}" || { echo "t41_bcsh_ct_1407_oracle: FAIL"; exit 1; }
echo "t41_bcsh_ct_1407_oracle: ok"
