#!/bin/sh
# check_t41_v4l2_k7_1820.sh [--mutate]   (openimp #1820, #1604)
# 7.x recipe for driver/t41/tx_isp_t41_v4l2_sensor.c: the unit is built only with CONFIG_TX_ISP_T41_V4L2 on a mainline
# kernel (media/v4l2-fwnode.h), so the 4.4.94 oracle tree cannot compile it and the stock driver has no counterpart.
# T41_V4L2_KBUILD_CMD = the .<unit>.o.cmd of any open-tx-isp object of a thingino build against a 7.x kernel with
# CONFIG_V4L2_FWNODE (e.g. .../build/open-tx-isp-custom/driver/t10/.tx_isp_t10_firmware.o.cmd): its compiler and
# kernel flags compile the T41 bridge (SoC defines of that build replaced by the T41 Kbuild ones), then
# tests/t41_v4l2_k7_model.py runs tx_isp_t41_v4l2_sensor_get (t41_v4l2_sensor_get_locked inlined) against the model.
# --mutate: instruction mutants on the modelled paths must all die.  Without the input: SKIP line (an error with
# T41_ORACLE_STRICT=1).
H=$(cd "$(dirname "$0")" && pwd); R=$(cd "$H/.." && pwd); F=check_t41_v4l2_k7_1820
C=${T41_V4L2_KBUILD_CMD:-}
if [ ! -r "$C" ] || ! python3 -c "import unicorn, elftools" 2>/dev/null; then
	echo "$F: SKIP (T41_V4L2_KBUILD_CMD = .o.cmd of a 7.x open-tx-isp build / python3 unicorn+pyelftools)"
	[ -z "${T41_ORACLE_STRICT:-}" ] || exit 1
	exit 0
fi
L=$(head -1 "$C" | sed -e 's/^[a-z]*cmd_[^:]*:= //' -e 's# -Wp,-MM*D,[^ ]*##' -e 's# -c -o .*##' \
	-e 's# -DTX_ISP_T[0-9A-Z_]*##g' -e 's# -DCONFIG_SOC_T[0-9A-Z]*##g' -e 's# -include [^ ]*tx_isp_t[0-9]*_k7\.h##')
K=$(echo "$L" | grep -o '/[^ ]*/build/linux-[^/ ]*' | head -1)
[ -d "$K" ] && [ -r "$K/include/media/v4l2-fwnode.h" ] || { echo "$F: FAIL (kernel tree '$K' of $C has no media/v4l2-fwnode.h)"; exit 1; }
T=$(mktemp -d); trap 'rm -rf "$T"' EXIT
( cd "$K" && eval "$L -DCONFIG_TX_ISP_T41_V4L2 -DTX_ISP_SINFO_STATIC_NAME -I'$R/driver/include' -iquote '$R/driver/t41' -w -c -o '$T/v.o' '$R/driver/t41/tx_isp_t41_v4l2_sensor.c'" ) > "$T/cc.log" 2>&1 ||
	{ grep -m5 -B1 -A2 'error' "$T/cc.log"; echo "$F: FAIL (the unit does not compile for the 7.x kernel $(basename "$K"))"; exit 1; }
echo "$F: object built for $(sed -n 's/^VERSION = //p; s/^PATCHLEVEL = //p' "$K/Makefile" | paste -sd.) ($(wc -c < "$T/v.o") bytes)"
m=; [ "$1" = "--mutate" ] && m=--mutate
python3 "$H/t41_v4l2_k7_model.py" "$T/v.o" $m; rc=$?
[ $rc = 0 ] || { echo "$F: FAIL (model rc $rc)"; exit 1; }
echo "$F: oracle ok (tx_isp_t41_v4l2_sensor_get + inlined t41_v4l2_sensor_get_locked == model, 7.x object)"
