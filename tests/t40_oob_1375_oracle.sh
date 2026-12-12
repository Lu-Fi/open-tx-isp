#!/bin/sh
# t40_oob_1375_oracle.sh: openimp #1375 part 2 in Unicorn (tools/ko_emu/oracle_t40_oob_1375.py): vendor vs ours for
# tiziano_adr_stat_calc / tiziano_adr_ev_func and store containment of the fixed T40 functions.  Needs T40_OEM_KO,
# T40_RECOVERED_O (tx_isp_t40_recovered.o of this tree, Kbuild flags) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_oob_1375_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
python3 "$H/../tools/ko_emu/oracle_t40_oob_1375.py" "$T40_OEM_KO" "$T40_RECOVERED_O" --n "${N:-300}" || { echo "t40_oob_1375_oracle: FAIL"; exit 1; }
echo "t40_oob_1375_oracle: ok"
