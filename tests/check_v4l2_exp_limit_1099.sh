#!/bin/sh
# check_v4l2_exp_limit_1099.sh [driver] [--mutate]   (openimp #1099)
# Mainline (kernel 7.x) V4L2 sensor bridges, T31 and T41: the AE integration limit must come from the sensor
# driver's own V4L2_CID_EXPOSURE clamp (exposure->maximum), not from a bridge-wide constant; set_fps must round
# the VTS and publish the VBLANK the driver applied (v4l2_ctrl_g_ctrl), not the requested one. T41 keeps the
# 0x3fff VTS cap (attr total_height is a u16).
# --mutate: run on copies with the old constant offset / requested VTS and expect a FAIL.
d=${1:-$(dirname "$0")/../driver}
n=check_v4l2_exp_limit_1099
if [ "$2" = --mutate ]; then
	rc=0
	for mut in 's/s32 max = s->exposure->maximum;/s32 max = s->vts - 4;/' \
		   's/vblank = v4l2_ctrl_g_ctrl(s->vblank);/vblank = vts - s->height;/' \
		   's/vts = DIV_ROUND_CLOSEST_ULL((u64)s->pixel_rate_hz \* den,/vts = div_u64((u64)s->pixel_rate_hz * den,/' \
		   's/vts > 0x3fff ||//' \
		   's/if ((u64)s->vts == vts)/if (0)/' \
		   's/s->vts > 8 ? s->vts - 8/s->vts - 1/' \
		   's/define T41_SD_NOTIFY_OFF\([[:space:]]*\)128/define T41_SD_NOTIFY_OFF\1124/' \
		   's/return -ENODEV;$/return -ENOIOCTLCMD;/'; do
		m=$(mktemp -d); mkdir -p "$m/t31" "$m/t41"
		cp "$d/t31/tx_isp_v4l2_sensor.c" "$m/t31/"; cp "$d/t41/tx_isp_t41_v4l2_sensor.c" "$m/t41/"
		sed -i "$mut" "$m/t31/tx_isp_v4l2_sensor.c" "$m/t41/tx_isp_t41_v4l2_sensor.c"
		if sh "$0" "$m" >/dev/null 2>&1; then echo "$n: mutant not caught: $mut"; rc=1; fi
		rm -rf "$m"
	done
	[ $rc = 0 ] && echo "$n: 8 mutants caught"; exit $rc
fi
fail() { echo "$n: $1"; exit 1; }
for f in "$d/t31/tx_isp_v4l2_sensor.c" "$d/t41/tx_isp_t41_v4l2_sensor.c"; do
	[ -f "$f" ] || { echo "usage: $0 [driver] [--mutate]" >&2; exit 2; }
	b=$(basename "$f")
	grep -q 'EXPOSURE_OFFSET' "$f" && fail "$b still uses a bridge-wide exposure offset"
	grep -q 's32 max = s->exposure->maximum;' "$f" || fail "$b: limit not taken from exposure->maximum"
	grep -Eq 'max_integration_time = s->vts - ' "$f" && fail "$b: max_integration_time from vts minus a constant"
	sf=$(awk '/^static int [a-z0-9_]*_sensor_set_fps\(.*, int fps\)$/{on=1} on{print} on&&/^}/{exit}' "$f")
	[ -n "$sf" ] || fail "$b: set_fps not found"
	echo "$sf" | grep -q 'vts = DIV_ROUND_CLOSEST_ULL((u64)s->pixel_rate_hz \* den,' || fail "$b: set_fps VTS not rounded"
	echo "$sf" | grep -q 'vblank = v4l2_ctrl_g_ctrl(s->vblank);' || fail "$b: set_fps does not read back the applied VBLANK"
	echo "$sf" | grep -q 's->vts = s->height + vblank;' || fail "$b: set_fps stores the requested VTS"
	echo "$sf" | grep -q 'sync_limits(s);' || fail "$b: set_fps does not refresh the limits"
done
# openimp #1252: T41 keeps the requested fps unless VBLANK was clamped; fallback keeps the old margin
f41="$d/t41/tx_isp_t41_v4l2_sensor.c"
grep -q 'if ((u64)s->vts == vts)' "$f41" && grep -q 's->sensor.video.fps = fps;' "$f41" || fail "T41 set_fps does not keep the requested fps"
grep -q 'max = s->vts > 8 ? s->vts - 8' "$f41" || fail "T41 fallback margin below the old vts - 8"
grep -q 'max = s->vts > 4 ? s->vts - 4' "$d/t31/tx_isp_v4l2_sensor.c" || fail "T31 fallback margin below the old vts - 4"
grep -q 'vts > 0x3fff ||' "$d/t41/tx_isp_t41_v4l2_sensor.c" || fail "T41 lost the 0x3fff VTS cap (u16 total_height)"
# the sync event goes through sd->notify: the offset where tx_isp_module_init stores tx_isp_notify (vendor
# sensor_sc5336_t41.ko: lw v0,128(s0)); a missing callback must not be -ENOIOCTLCMD, which the core answers with 0
rec="$d/t41/tx_isp_t41_recovered.c"; [ -f "$rec" ] || rec="$(dirname "$0")/../driver/t41/tx_isp_t41_recovered.c"
core=$(sed -n 's/.*(module + \([0-9]*\)) = tx_isp_notify;.*/\1/p' "$rec")
bridge=$(sed -n 's/^#define T41_SD_NOTIFY_OFF[[:space:]]*\([0-9]*\).*/\1/p' "$f41")
[ -n "$core" ] && [ "$core" = "$bridge" ] || fail "T41 notify offset '$bridge', the core stores the callback at '$core'"
nf=$(awk '/^static int t41_v4l2_sensor_notify\(/{on=1} on{print} on&&/^}/{exit}' "$f41")
echo "$nf" | grep -q 's + T41_SD_NOTIFY_OFF);' || fail "T41 notify does not use T41_SD_NOTIFY_OFF"
echo "$nf" | grep -q 'return -ENOIOCTLCMD;' && fail "T41 notify: a missing callback is masked as success by the core"
echo "$n: OK"
