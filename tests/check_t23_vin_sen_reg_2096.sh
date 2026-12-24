#!/bin/sh
# check_t23_vin_sen_reg_2096.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2096)
# /proc/jz/isp/vin "r sen_reg" / "w sen_reg" go through the sensor's own register ops like stock video_input_cmd_set
# (tx-isp-t23.ko md5 8237acb1, .text 0x4128): {name = sensor sd + 0x8c, size, reg (u64), val (u64)} to core op
# g_register (+0x0c, 0x42c4-0x430c) resp. s_register (+0x18).  The open node did a raw I2C transfer with a 16-bit
# register address (a READ wrote register 0x00 on 8-bit-address sensors such as gc2053).
# Host model: the real body of regtrace_t23_sensor_dbg_register against a fake sensor subdev; source guard: both
# commands call it.  --mutate: every source mutant must make the model or the guard fail.
N=check_t23_vin_sen_reg_2096
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); D=${1:-$H/../driver/t23}; F=$D/tx_isp_t23_core.c
[ -r "$F" ] || { echo "$N: $F not readable"; exit 2; }
CC=${HOSTCC:-cc}
command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT

guard() {
	b=$(awk '/^video_input_cmd_set\(struct file \*file, const char __user \*buffer,$/{p=1} p{print} p&&/^}/{exit}' "$1")
	[ "$(printf '%s\n' "$b" | grep -c 'regtrace_t23_sensor_dbg_register(false, address, &dbg_value);')" = 1 ] &&
		[ "$(printf '%s\n' "$b" | grep -c 'regtrace_t23_sensor_dbg_register(true, address, &dbg_value);')" = 1 ] &&
		! printf '%s\n' "$b" | grep -q 'i2c_transfer\|sensor_read_u8\|sensor_write_u8'
}

model() {	# model <core.c>
	b=$(awk '/^static int regtrace_t23_sensor_dbg_register\(bool write, unsigned long long reg,$/{p=1} p{print} p&&/^}/{exit}' "$1")
	[ -n "$b" ] || { echo "regtrace_t23_sensor_dbg_register not found"; return 3; }
	{ cat <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#define ENODEV 19
#define ENOIOCTLCMD 515
#define REGTRACE_TX_ISP_SUBDEV_OPS_OFFSET 0xc4
static unsigned char sd_mem[0x200] __attribute__((aligned(8)));
static void *regtrace_t23_sensor_sd;
static bool regtrace_t23_valid_ptr(uintptr_t p) { return p >= 0x1000; }
struct dbg { char *name; unsigned int size; unsigned long long reg, val; };
static int calls, last_write; static struct dbg seen;
static int g_reg(uintptr_t sd, void *d) { (void)sd; calls++; last_write = 0; seen = *(struct dbg *)d; ((struct dbg *)d)->val = 0xa5; return 0; }
static int s_reg(uintptr_t sd, void *d) { (void)sd; calls++; last_write = 1; seen = *(struct dbg *)d; return 0; }
static uint32_t core_ops[8], ops[4];
EOF
	printf '%s\n' "$b"
	cat <<'EOF'
static int bad;
static void eq(const char *w, unsigned long long got, unsigned long long want) { if (got != want) { if (!bad) printf("%s = 0x%llx, want 0x%llx\n", w, got, want); bad = 1; } }
int main(void)
{
	unsigned long long v = 0;
	regtrace_t23_sensor_sd = sd_mem;
	*(uint32_t *)(sd_mem + REGTRACE_TX_ISP_SUBDEV_OPS_OFFSET) = (uint32_t)(uintptr_t)ops;
	ops[0] = (uint32_t)(uintptr_t)core_ops;
	core_ops[0x0c / 4] = (uint32_t)(uintptr_t)g_reg; core_ops[0x18 / 4] = (uint32_t)(uintptr_t)s_reg;
	eq("read rc", regtrace_t23_sensor_dbg_register(false, 0x12, &v), 0);
	eq("read used g_register", last_write, 0); eq("read reg", seen.reg, 0x12); eq("read value", v, 0xa5);
	eq("name = sd + 0x8c", (uintptr_t)seen.name, (uintptr_t)(sd_mem + 0x8c));
	v = 0x3c; eq("write rc", regtrace_t23_sensor_dbg_register(true, 0x3221, &v), 0);
	eq("write used s_register", last_write, 1); eq("write reg", seen.reg, 0x3221); eq("write value", seen.val, 0x3c);
	core_ops[0x0c / 4] = 0; v = 7;
	eq("no g_register", regtrace_t23_sensor_dbg_register(false, 0x12, &v), (unsigned long long)(long long)-ENOIOCTLCMD);
	eq("no g_register keeps value", v, 7);
	regtrace_t23_sensor_sd = NULL; eq("no sensor", regtrace_t23_sensor_dbg_register(false, 1, &v), (unsigned long long)(long long)-ENODEV);
	return bad;
}
EOF
	} > "$W/m.c"
	"$CC" -O1 -w -no-pie -o "$W/m" "$W/m.c" > "$W/cc.log" 2>&1 || { head -5 "$W/cc.log"; return 4; }
	"$W/m"
}

guard "$F" || { echo "$N: FAILED (video_input_cmd_set does not route r/w sen_reg through regtrace_t23_sensor_dbg_register)"; exit 1; }
out=$(model "$F"); rc=$?
[ $rc = 0 ] || { printf '%s\n' "$out"; echo "$N: FAILED (rc $rc)"; exit 1; }
echo "$N: ok (r/w sen_reg via the sensor g_register / s_register like stock)"
[ $mut = 1 ] || exit 0
k=0; n=0
S='/^static int regtrace_t23_sensor_dbg_register(bool write, unsigned long long reg,$/,/^}/'
while IFS='|' read -r lbl m; do
	[ -n "$lbl" ] || continue
	n=$((n + 1)); sed "$m" "$F" > "$W/mut.c"
	cmp -s "$W/mut.c" "$F" && { echo "$N: mutation $lbl does not apply"; exit 1; }
	if ! guard "$W/mut.c"; then k=$((k + 1)); echo "$N: mutation $lbl killed (guard)"; continue; fi
	o=$(model "$W/mut.c"); r=$?
	if [ $r = 1 ]; then k=$((k + 1)); echo "$N: mutation $lbl killed ($(printf '%s\n' "$o" | head -1))"
	else echo "$N: mutation $lbl survived (rc $r)"; fi
done <<MUT
swap_ops|${S}s/(write ? 0x18 : 0x0c)/(write ? 0x0c : 0x18)/
name_off|${S}s/(char \*)(sd + 0x8c)/(char *)(sd + 0x88)/
no_reg|${S}s/dbg.reg = reg;/dbg.reg = 0;/
no_wval|${S}s/dbg.val = write ? \*val : 0;/dbg.val = 0;/
no_rval|${S}s/\*val = dbg.val;/(void)0;/
read_unrouted|/^video_input_cmd_set(/,/^}/s/regtrace_t23_sensor_dbg_register(false, address, &dbg_value);/0;/
MUT
[ $k = $n ] && [ $n -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$n source mutations killed"
