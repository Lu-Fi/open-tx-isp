#!/bin/sh
# t40_bcsh_restart_1462_oracle.sh: openimp #1462 in Unicorn (tools/ko_emu/oracle_t40_bcsh_restart_1462.py): vendor vs ours
# for BCSH init / main EV update / main CT update / re-init (inner state, outer tables, register writes).  Needs
# T40_OEM_KO, T40_RECOVERED_NOINL_O (tests/t40_recovered_o.sh --noinline) and python3 unicorn + pyelftools, else SKIP;
# T40_TUNING_BIN adds its day / night banks to the random ones.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_bcsh_restart_1462_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
BIN=
[ -r "${T40_TUNING_BIN:-}" ] && BIN=$T40_TUNING_BIN
# shellcheck disable=SC2086
python3 "$H/../tools/ko_emu/oracle_t40_bcsh_restart_1462.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" $BIN --n "${N:-300}" ||
	{ echo "t40_bcsh_restart_1462_oracle: FAIL"; exit 1; }
echo "t40_bcsh_restart_1462_oracle: ok"
