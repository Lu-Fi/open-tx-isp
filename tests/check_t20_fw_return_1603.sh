#!/bin/sh
# openimp #1603: the shared T10/T20 firmware unit (3.10 and 7.x) has no non-void function that can end without a
# return.  Builds tests/t20_fw/fw_unit.c (includes driver/t20/tx_isp_t20_firmware.c) with -Werror=return-type
# instead of the default -w (other warnings are not counted).  Stock defect_pixel_fsm_switch_state / color_matrix_fsm_switch_state end in jr ra
# with v0 unset there; ours returns 0 like the unchanged-state path.
set -e
cd "$(dirname "$0")/t20_fw"
CC=${HOSTCC:-cc}
F="-m32 -fno-pic -ffreestanding -mno-sse -mno-mmx -malign-double -fno-stack-protector -fno-strict-aliasing -fno-common -fno-delete-null-pointer-checks -fno-strict-overflow -fconserve-stack -fomit-frame-pointer -std=gnu99 -fpermissive -include pre.h -Os"
echo 'int x;' | $CC -m32 -x c -c -o /dev/null - 2>/dev/null || { echo "check_t20_fw_return_1603: SKIP (no -m32 host compiler)"; exit 0; }
o=$(mktemp); trap 'rm -f "$o"' EXIT
if ! $CC $F -Werror=return-type -c -o "$o" fw_unit.c 2> "$o.err"; then
	grep -m4 "return-type" "$o.err"; rm -f "$o.err"; echo "FAIL: tx_isp_t20_firmware.c has a non-void path without a return (#1603)"; exit 1
fi
rm -f "$o.err"
echo "check_t20_fw_return_1603: ok"
