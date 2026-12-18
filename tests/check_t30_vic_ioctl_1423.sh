#!/bin/sh
# check_t30_vic_ioctl_1423.sh [--mutate] [driver/t30]   (openimp #1423)
# Host oracle for T30 vin_vic_core_ops_ioctl (vendor vic_core_ops_ioctl 0x10 in tx-isp-t30.ko) and
# a text guard for sensor_set_mode (vendor 0x10b54): the lifted tx_isp_release_device stub call
# must be gone; cmd 0x01000000 calls core->init(sd, *arg), 0x01000001 calls sensor->[4](sd, arg),
# -ENOIOCTLCMD (-515) becomes 0, NULL sd = -19, other cmds 0.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
D=${1:-../driver/t30}; F=$D/tx_isp_t30_recovered.c
T=$(mktemp -d); trap 'rm -rf $T' EXIT
run() { f=$1
  awk '/^struct vin_vic_cb_ops_view \{/{p=1} p{print} p&&/^int64_t vin_vic_core_ops_ioctl/{q=1} q&&/^}/{exit}' "$f" > $T/fn.c
  [ -s $T/fn.c ] || { echo "vin_vic_core_ops_ioctl not found"; return 1; }
  cat > $T/t.c <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <stddef.h>
#include <string.h>
#include "fn.c"
static int calls, ret_val; static void *got_sd; static long got_a1;
static int cb(void *sd, long a) { calls++; got_sd = sd; got_a1 = a; return ret_val; }
static int which;
static int cb_s(void *sd, long a) { which = 1; return cb(sd, a); }
int main(void) {
	struct vin_vic_cb_ops_view core = { 0, cb }, sens = { 0, cb_s }, none = { 0, 0 };
	struct vin_vic_subdev_ops_view ops = { &core, 0, 0, &sens };
	struct vin_vic_subdev_view sd; int v = 7, bad = 0;
	memset(&sd, 0, sizeof(sd)); sd.ops = &ops;
#define CK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); bad = 1; } } while (0)
	ret_val = 5; CK(vin_vic_core_ops_ioctl((uintptr_t)&sd, 0x01000000, &v) == 5);
	CK(calls == 1 && got_sd == &sd && got_a1 == 7);
	calls = 0; ret_val = -515; CK(vin_vic_core_ops_ioctl((uintptr_t)&sd, 0x01000001, &v) == 0);
	CK(calls == 1 && got_a1 == (long)(uintptr_t)&v && which == 1);
	calls = 0; CK(vin_vic_core_ops_ioctl((uintptr_t)&sd, 0x02000000, &v) == 0 && calls == 0);
	CK(vin_vic_core_ops_ioctl(0, 0x01000000, &v) == -19 && vin_vic_core_ops_ioctl(0, 0x01000001, &v) == -19);
	ops.core = &none; CK(vin_vic_core_ops_ioctl((uintptr_t)&sd, 0x01000000, &v) == 0);
	ops.core = 0; CK(vin_vic_core_ops_ioctl((uintptr_t)&sd, 0x01000000, &v) == 0);
	return bad;
}
EOF
  gcc -w -I$T -o $T/t $T/t.c 2>$T/err || { cat $T/err | head -5; return 1; }
  $T/t || return 1
  b=$(awk '/^uint32_t sensor_set_mode\([^;]*$/{p=1} p{print} p&&/^}/{exit}' "$f")
  echo "$b" | grep -q tx_isp_release_device && { echo "sensor_set_mode still calls the lift stub"; return 1; }
  echo "$b" | grep -q "0x200000b" || { echo "sensor_set_mode lost the RESIZE event"; return 1; }
  grep -v "^[[:space:]]*[/*]" "$f" | grep -q "tx_isp_release_device" && { echo "stub tx_isp_release_device still present"; return 1; }
  return 0; }
run "$F" || exit 1
if [ $mut = 1 ]; then
  # a mutant whose pattern no longer matches would "survive" as an identical copy (rename 4fc016047): refuse it
  stale() { cmp -s "$F" "$1" && { echo "mutant pattern stale: $1"; exit 1; }; return 0; }
  sed 's/return ret == -515 ? 0 : ret;/return ret;/' "$F" > $T/m1.c; stale $T/m1.c; run $T/m1.c >/dev/null && { echo "mutant 1 survived"; exit 1; }
  sed 's/cb_arg = \*(int \*)arg;/cb_arg = 0;/' "$F" > $T/m2.c; stale $T/m2.c; run $T/m2.c >/dev/null && { echo "mutant 2 survived"; exit 1; }
  sed 's/ops = sd->ops->sensor;/ops = sd->ops->core;/' "$F" > $T/m3.c; stale $T/m3.c; run $T/m3.c >/dev/null && { echo "mutant 3 survived"; exit 1; }
  sed 's/notify((void \*)core, 0x200000b/tx_isp_release_device((void *)core, 0x200000b/' "$F" > $T/m4.c; stale $T/m4.c; run $T/m4.c >/dev/null && { echo "mutant 4 survived"; exit 1; }
fi
echo "t30_vic_ioctl_1423: ok"
