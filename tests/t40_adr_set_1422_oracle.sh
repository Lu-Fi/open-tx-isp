#!/bin/sh
# t40_adr_set_1422_oracle.sh: openimp #1422 in Unicorn (tools/ko_emu/oracle_t40_adr_set_1422.py): vendor vs ours for
# the ADR tuning set (tisp_adr_param_array_set: block, update flags, tiziano_adr_hardpars_ctl, control registers,
# Gauss weights).  Needs T40_OEM_KO, T40_RECOVERED_NOINL_O (t40_recovered_o.sh --noinline: the static C ADR functions
# stay callable) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_adr_set_1422_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
python3 "$H/../tools/ko_emu/oracle_t40_adr_set_1422.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-2000}" || { echo "t40_adr_set_1422_oracle: FAIL"; exit 1; }
echo "t40_adr_set_1422_oracle: ok"
