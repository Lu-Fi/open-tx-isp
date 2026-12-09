#!/bin/sh
# #1315 guard: T21 ispcore_sensor_ops_release_all_sensor must call the FIRST MEMBER of the sensor-ops table
# (vendor tx-isp-t21.ko 0x3105c: lw v0,196(a0); lw v0,12(v0); lw v0,0(v0); jalr v0 with a0 = subdev), not the table pointer.
HERE=$(cd "$(dirname "$0")" && pwd)
SRC=${T21_SRC:-$HERE/../driver/t21/tx_isp_t21_recovered.c}
python3 -I - "$SRC" <<'PY'
import sys
s = open(sys.argv[1], errors="replace").read()
i = s.index("int32_t ispcore_sensor_ops_release_all_sensor(void *param135)\n{")
b = s[i:s.index("\n}\n", i)]
assert "int32_t (*fn)(void *) = v0_2->release_all_sensor;" in b or "int32_t (*fn)(void *) = *(int32_t (**)(void *))v0_2;" in b, "fn must be the first member of the sensor ops"
assert "result = fn((void *)slot);" in b or "result = fn(slot);" in b, "fn must be called with the subdev"
assert "(int32_t (*)(void))v0_2" not in b, "table pointer must not be called"
print("PASS: t21 release_all_sensor calls ops->release_all_sensor(subdev)")
PY
