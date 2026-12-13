#!/bin/sh
# t23_vsio_1424_oracle.sh: openimp #1424 in Unicorn (tools/ko_emu/t33_binoracle.py, spec t23_vsio_1424.spec):
# vendor tx-isp-t23.ko vic_sensor_ops_ioctl vs our readable rewrite (command table 0x200000c..0x2000018, VIC state
# word, GPIO request/direction/free loop, GPIO table copy).  GPIO numbers stay valid (our private_gpio_free checks
# gpio_is_valid).  Needs T23_OEM_KO, T23_CORE_O (tx_isp_t23_core.o of this tree, Kbuild flags) and python3
# unicorn + pyelftools, else SKIP.
H=$(cd "$(dirname "$0")" && pwd)
if [ ! -r "${T23_OEM_KO:-}" ] || [ ! -r "${T23_CORE_O:-}" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "t23_vsio_1424_oracle: SKIP (T23_OEM_KO / T23_CORE_O / python3 unicorn+pyelftools missing)"
	[ -z "${T23_ORACLE_STRICT:-}" ] || exit 1; exit 0
fi
python3 "$H/../tools/ko_emu/t33_binoracle.py" "$T23_OEM_KO" "$T23_CORE_O" "$H/t23_vsio_1424.spec" --n "${N:-2000}" || { echo "t23_vsio_1424_oracle: FAIL"; exit 1; }
echo "t23_vsio_1424_oracle: ok"
