#!/bin/sh
# t40_bcsh_ev_1383_oracle.sh: openimp #1383 in Unicorn (tools/ko_emu/oracle_t40_bcsh_ev_update.py): vendor vs ours for
# tisp_bcsh_ev_update and tisp_bcsh_ev_set_parameter (heap, call log, register writes, v0).  Needs T40_OEM_KO,
# T40_RECOVERED_O (tx_isp_t40_recovered.o of this tree, Kbuild flags) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_bcsh_ev_1383_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
python3 "$H/../tools/ko_emu/oracle_t40_bcsh_ev_update.py" "$T40_OEM_KO" "$T40_RECOVERED_O" --n "${N:-1000}" || { echo "t40_bcsh_ev_1383_oracle: FAIL"; exit 1; }
echo "t40_bcsh_ev_1383_oracle: ok"
