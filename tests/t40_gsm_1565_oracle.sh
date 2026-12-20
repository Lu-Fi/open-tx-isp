#!/bin/sh
# t40_gsm_1565_oracle.sh: openimp #1565 in Unicorn (tools/ko_emu/oracle_t40_gsm_1565.py): stock vs ours, the nine T40 GSM
# histogram functions (callees trapped, fix_point helpers real).  Needs T40_OEM_KO, T40_RECOVERED_NOINL_O
# (tests/t40_recovered_o.sh --noinline) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_gsm_1565_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
python3 "$H/../tools/ko_emu/oracle_t40_gsm_1565.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-2000}" || { echo "t40_gsm_1565_oracle: FAIL"; exit 1; }
echo "t40_gsm_1565_oracle: ok"
