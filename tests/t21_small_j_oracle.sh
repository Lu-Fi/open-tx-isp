#!/bin/sh
# t21_small_j_oracle.sh: openimp #539 in Unicorn (tools/ko_emu/oracle_t21_small_j.py): vendor vs ours for the T21
# sixteen small OEM-layer functions (deflicker tune, brightness, AE min / gain / EV setters, wrappers; callee
# log, return, globals, caller argument slots).  Needs T21_OEM_KO, T21_RECOVERED_NOINL_O (tx_isp_t21_recovered.o of
# this tree: Kbuild flags plus -fno-inline -fno-ipa-cp -fno-ipa-vrp -fno-ipa-bit-cp -fno-ipa-pure-const -fno-ipa-ra
# -fno-ipa-icf -fno-ipa-sra -fno-ipa-modref so each callee stays a call) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T21_OEM_KO:-}" ] || [ ! -r "${T21_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t21_small_j_oracle: SKIP (T21_OEM_KO / T21_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T21_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
python3 "$H/../tools/ko_emu/oracle_t21_small_j.py" "$T21_OEM_KO" "$T21_RECOVERED_NOINL_O" --n "${N:-400}" || { echo "t21_small_j_oracle: FAIL"; exit 1; }
echo "t21_small_j_oracle: ok"
