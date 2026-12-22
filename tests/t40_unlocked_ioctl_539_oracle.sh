#!/bin/sh
# t40_unlocked_ioctl_539_oracle.sh: openimp #539 in Unicorn (tools/ko_emu/oracle_t40_unlocked_ioctl_539.py): vendor vs
# ours tx_isp_unlocked_ioctl for every command our function handles like the stock one (callees and callbacks trapped).
# SKIP: commands with an open issue (0xc0045431 bypass bind, openimp #1722).  Needs T40_OEM_KO,
# T40_RECOVERED_NOINL_O (tests/t40_recovered_o.sh --noinline) and python3 unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T40_OEM_KO:-}" ] || [ ! -r "${T40_RECOVERED_NOINL_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t40_unlocked_ioctl_539_oracle: SKIP (T40_OEM_KO / T40_RECOVERED_NOINL_O / python3 unicorn+pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
python3 "$H/../tools/ko_emu/oracle_t40_unlocked_ioctl_539.py" "$T40_OEM_KO" "$T40_RECOVERED_NOINL_O" --n "${N:-40}" --skip "${SKIP-0xc0045431}" --tally || { echo "t40_unlocked_ioctl_539_oracle: FAIL"; exit 1; }
echo "t40_unlocked_ioctl_539_oracle: ok"
