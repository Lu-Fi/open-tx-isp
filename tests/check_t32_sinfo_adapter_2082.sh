#!/bin/sh
# openimp #2082: T32 / T33 /proc/jz/sensor i2c_adapter = client->adapter->nr (stock tx-isp-t32.ko sinfo_show 0x1358..0x136c).
# The common code applies adapter_nr_offset to the i2c_adapter, so a sensor-relative offset reads past it.
H=$(cd "$(dirname "$0")" && pwd)
F=$H/../driver/t32/tx_isp_t32_sinfo.c
chk() { grep -q '^	\.adapter_nr_offset = offsetof(struct i2c_adapter, nr),' "$1"; }
chk "$F" || { echo "check_t32_sinfo_adapter_2082: adapter number is not read from i2c_adapter.nr"; exit 1; }
if [ "$1" = --mutate ]; then
	sed 's/offsetof(struct i2c_adapter, nr)/T32_SENSOR_INFO + 0x3c/' "$F" | chk /dev/stdin && { echo "mutant survived"; exit 1; }
fi
echo "check_t32_sinfo_adapter_2082: ok"
