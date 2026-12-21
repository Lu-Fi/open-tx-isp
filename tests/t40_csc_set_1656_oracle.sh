#!/bin/sh
# t40_csc_set_1656_oracle.sh: openimp #1656 in Unicorn (tools/ko_emu/oracle_t40_csc_set_1656.py): vendor vs ours
# tisp_csc_set_attr (CSC register writes, set_csc_version tail call, stored attribute).  Needs T40_OEM_KO,
# T40_RECOVERED_O (tx_isp_t40_recovered.o of this tree, Kbuild flags) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_csc_set_1656_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
python3 "$H/../tools/ko_emu/oracle_t40_csc_set_1656.py" "$T40_OEM_KO" "$T40_RECOVERED_O" --n "${N:-2000}" ||
	{ echo "t40_csc_set_1656_oracle: FAIL"; exit 1; }
echo "t40_csc_set_1656_oracle: ok"
