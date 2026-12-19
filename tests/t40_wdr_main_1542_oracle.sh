#!/bin/sh
# t40_wdr_main_1542_oracle.sh: openimp #1542 / #1551 in Unicorn (tools/ko_emu/oracle_t40_wdr_main_1542.py): vendor vs ours
# tisp_wdr_main_process (callees trapped) and the short-frame stores.  Needs T40_OEM_KO, T40_RECOVERED_NOINL_O
# (tests/t40_recovered_o.sh --noinline) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_wdr_main_1542_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
python3 "$H/../tools/ko_emu/oracle_t40_wdr_main_1542.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-3000}" || { echo "t40_wdr_main_1542_oracle: FAIL"; exit 1; }
echo "t40_wdr_main_1542_oracle: ok"
