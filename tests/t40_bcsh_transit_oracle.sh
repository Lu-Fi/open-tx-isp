#!/bin/sh
# t40_bcsh_transit_oracle.sh: openimp #539 in Unicorn (tools/ko_emu/oracle_t40_bcsh_transit.py): vendor vs ours for
# tisp_bcsh_ev_update_TransitParam with its own callees and with the callees trapped (heap, call log).  Needs T40_OEM_KO,
# T40_RECOVERED_O (tx_isp_t40_recovered.o of this tree, Kbuild flags) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_bcsh_transit_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
python3 "$H/../tools/ko_emu/oracle_t40_bcsh_transit.py" "$T40_OEM_KO" "$T40_RECOVERED_O" --n "${N:-1000}" || { echo "t40_bcsh_transit_oracle: FAIL"; exit 1; }
echo "t40_bcsh_transit_oracle: ok"
