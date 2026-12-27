#!/bin/sh
# check_t23_sensor_unbind_2088.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2088)
# Host model: the real bodies of tx_isp_t23_sinfo_sensor_unbound, regtrace_t23_release_sensor_client,
# regtrace_t23_drop_sensor_caches, regtrace_t23_sensor_owned_attr and regtrace_t23_resolve_sensor_attr are cut out
# of driver/t23/tx_isp_t23_core.c and run against small stubs.  After a sensor unbind (sensor remove()) or a client
# release (driver_del) the resolved-config flag and the three attr pointers cached in CSI+0x110 / VIC+0x110 /
# core+0x120 (they point into the sensor module) must be gone, so the next STREAMON resolves no attr (-ENODEV)
# instead of reading freed module memory.  Stock drops its attr pointer in subdev_sensor_ops_release_sensor.
# --mutate: every source mutant must make the model fail.
N=check_t23_sensor_unbind_2088
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); D=${1:-$H/../driver/t23}; F=$D/tx_isp_t23_core.c
[ -r "$F" ] || { echo "$N: $F not readable"; exit 2; }
CC=${HOSTCC:-cc}
command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT

cut_fn() {	# cut_fn <source> <regex of the definition line>: the definition (a match whose next line ends in ';' is a prototype)
	awk -v re="$2" '$0 ~ re {p=1; b=""; n=0} p {b=b $0 "\n"; n++; if (n == 2 && $0 ~ /;$/) p=0} p && /^}/ {printf "%s", b; exit}' "$1"
}

model() {	# model <source> -> rc 0 when the model passes
	src=$1; o=$W/m.c
	cat > "$o" <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <sys/mman.h>
#define KERN_INFO ""
#define KERN_ERR ""
#define printk(...) ((void)0)
struct i2c_driver { int x; };
struct i2c_client { int x; };
struct module { int x; };
struct tx_isp_subdev { int x; };
#define REGTRACE_T23_SENSOR_VIDEO_ATTR_OFFSET 0x270U
#define REGTRACE_T23_ATTR_CHIP_ID 0x04U
#define REGTRACE_T23_CSI_ATTR_PTR_OFFSET     0x110
#define REGTRACE_T23_VIC_ATTR_PTR_OFFSET     0x110
#define REGTRACE_T23_CORE_ATTR_PTR_OFFSET    0x120
static struct tx_isp_subdev *regtrace_t23_sensor_sd;
static struct i2c_client *regtrace_t23_sensor_client;
static struct i2c_driver *regtrace_t23_sensor_driver;
static bool regtrace_t23_sensor_identified, regtrace_t23_sensor_initialized, regtrace_t23_sensor_streaming;
static bool regtrace_t23_source_sensor_configured;
static uint32_t t23_aelift_last[2];
static unsigned char *regtrace_t23_csi_sd, *regtrace_t23_vic_sd, *regtrace_t23_core_sd;
static int seeded;
static void regtrace_t23_set_sensor_owner(struct module *o) { (void)o; }
static void i2c_unregister_device(struct i2c_client *c) { (void)c; }
static bool regtrace_t23_valid_ptr(uintptr_t p) { return p >= 0x1000; }
static uint32_t regtrace_t23_get_le32(const unsigned char *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static void regtrace_t23_seed_sensor_caches(const char *r) { (void)r; seeded++; }
static void regtrace_t23_drop_sensor_caches(void);
EOF
	for re in '^static void regtrace_t23_drop_sensor_caches[(]void[)]$' \
		'^static unsigned char [*]regtrace_t23_sensor_owned_attr[(]void[)]$' \
		'^static unsigned char [*]regtrace_t23_resolve_sensor_attr[(]unsigned char [*]dev,$' \
		'^static void regtrace_t23_release_sensor_client[(]struct i2c_driver [*]drv,$' \
		'^void tx_isp_t23_sinfo_sensor_unbound[(]void [*]subdev, struct module [*]owner[)]$'; do
		b=$(cut_fn "$src" "$re"); [ -n "$b" ] || { echo "$N: function not found: $re"; return 3; }
		printf '%s\n' "$b" >> "$o"
	done
	cat >> "$o" <<'EOF'
static unsigned char *mem;
static struct i2c_client cl; static struct i2c_driver dr;
static void bind(void)
{
	memset(mem, 0, 0x4000);
	regtrace_t23_sensor_sd = (struct tx_isp_subdev *)(mem + 0x1000);
	regtrace_t23_csi_sd = mem + 0x2000; regtrace_t23_vic_sd = mem + 0x2400; regtrace_t23_core_sd = mem + 0x2800;
	unsigned char *attr = mem + 0x3000;
	uint32_t a = (uint32_t)(uintptr_t)attr, chip = 0x2053;
	memcpy(attr + REGTRACE_T23_ATTR_CHIP_ID, &chip, 4);
	memcpy(mem + 0x1000 + REGTRACE_T23_SENSOR_VIDEO_ATTR_OFFSET, &a, 4);
	memcpy(regtrace_t23_csi_sd + 0x110, &a, 4); memcpy(regtrace_t23_vic_sd + 0x110, &a, 4);
	memcpy(regtrace_t23_core_sd + 0x120, &a, 4);
	regtrace_t23_source_sensor_configured = true;
	regtrace_t23_sensor_client = &cl; regtrace_t23_sensor_driver = &dr;
}
static int gone(const char *how)
{
	uint32_t v; int bad = 0;
	if (regtrace_t23_source_sensor_configured) { printf("%s: configured flag kept\n", how); bad = 1; }
	memcpy(&v, regtrace_t23_csi_sd + 0x110, 4); if (v) { printf("%s: CSI+0x110 kept\n", how); bad = 1; }
	memcpy(&v, regtrace_t23_vic_sd + 0x110, 4); if (v) { printf("%s: VIC+0x110 kept\n", how); bad = 1; }
	memcpy(&v, regtrace_t23_core_sd + 0x120, 4); if (v) { printf("%s: core+0x120 kept\n", how); bad = 1; }
	/* the sensor module is gone: poison its attr like freed memory */
	memset(mem + 0x3000, 0x6b, 0x100);
	if (regtrace_t23_resolve_sensor_attr(regtrace_t23_csi_sd, "t")) { printf("%s: CSI resolves a freed attr\n", how); bad = 1; }
	if (regtrace_t23_resolve_sensor_attr(regtrace_t23_vic_sd, "t")) { printf("%s: VIC resolves a freed attr\n", how); bad = 1; }
	return bad;
}
int main(void)
{
	int bad = 0;
	mem = mmap((void *)0x10000000, 0x4000, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	if (mem == MAP_FAILED || (uintptr_t)mem > 0xffff0000u) { printf("no low mapping\n"); return 3; }
	/* bound sensor resolves its attr */
	bind(); if (!regtrace_t23_resolve_sensor_attr(regtrace_t23_csi_sd, "t")) { printf("bound: no attr\n"); bad = 1; }
	/* a foreign subdev unbinding must not drop the bound sensor */
	bind(); tx_isp_t23_sinfo_sensor_unbound(mem + 0x1800, NULL);
	if (!regtrace_t23_source_sensor_configured || !regtrace_t23_resolve_sensor_attr(regtrace_t23_vic_sd, "t")) { printf("foreign unbind dropped the sensor\n"); bad = 1; }
	bind(); tx_isp_t23_sinfo_sensor_unbound(regtrace_t23_sensor_sd, NULL); bad |= gone("unbind");
	bind(); regtrace_t23_release_sensor_client(&dr, "t"); bad |= gone("client release");
	/* another driver's release leaves ours alone */
	{ struct i2c_driver o; bind(); regtrace_t23_release_sensor_client(&o, "t");
	  if (!regtrace_t23_source_sensor_configured) { printf("foreign release dropped the sensor\n"); bad = 1; } }
	return bad;
}
EOF
	"$CC" -O1 -w -o "$W/m" "$o" > "$W/cc.log" 2>&1 || { head -5 "$W/cc.log"; return 4; }
	"$W/m"
}

out=$(model "$F"); rc=$?
[ $rc = 0 ] || { printf '%s\n' "$out"; echo "$N: FAILED (rc $rc)"; exit 1; }
echo "$N: ok (unbind + client release drop the configured flag and the CSI/VIC/core attr pointers)"
[ $mut = 1 ] || exit 0
k=0; n=0
while IFS='|' read -r lbl m; do
	[ -n "$lbl" ] || continue
	n=$((n + 1)); sed "$m" "$F" > "$W/mut.c"
	cmp -s "$W/mut.c" "$F" && { echo "$N: mutation $lbl does not apply"; exit 1; }
	o=$(model "$W/mut.c"); r=$?
	if [ $r = 1 ]; then k=$((k + 1)); echo "$N: mutation $lbl killed ($(printf '%s\n' "$o" | head -1))"
	else echo "$N: mutation $lbl survived (rc $r)"; fi
done <<'MUT'
no_drop_unbind|/^void tx_isp_t23_sinfo_sensor_unbound(void \*subdev, struct module \*owner)$/,/^}/{/regtrace_t23_drop_sensor_caches();/d}
no_drop_release|/^static void regtrace_t23_release_sensor_client(struct i2c_driver \*drv,$/,/^}/{/regtrace_t23_drop_sensor_caches();/d}
keep_flag|/^static void regtrace_t23_drop_sensor_caches(void)$/,/^}/{/regtrace_t23_source_sensor_configured = false;/d}
keep_csi|/^static void regtrace_t23_drop_sensor_caches(void)$/,/^}/s/REGTRACE_T23_CSI_ATTR_PTR_OFFSET) = 0;/REGTRACE_T23_CSI_ATTR_PTR_OFFSET + 4) = 0;/
keep_vic|/^static void regtrace_t23_drop_sensor_caches(void)$/,/^}/s/REGTRACE_T23_VIC_ATTR_PTR_OFFSET) = 0;/REGTRACE_T23_VIC_ATTR_PTR_OFFSET + 4) = 0;/
keep_core|/^static void regtrace_t23_drop_sensor_caches(void)$/,/^}/s/REGTRACE_T23_CORE_ATTR_PTR_OFFSET) = 0;/REGTRACE_T23_CORE_ATTR_PTR_OFFSET + 4) = 0;/
drop_any_unbind|/^void tx_isp_t23_sinfo_sensor_unbound(void \*subdev, struct module \*owner)$/,/^}/s/if (regtrace_t23_sensor_sd == sd) {/if (1) {/
MUT
[ $k = $n ] && [ $n -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$n source mutations killed"
