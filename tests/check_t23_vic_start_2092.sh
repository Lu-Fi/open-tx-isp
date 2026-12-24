#!/bin/sh
# check_t23_vic_start_2092.sh [--mutate] [driver/t23]   (Lu-Fi/openimp#2092)
# Host model: the real body of regtrace_t23_vic_start_repaired (driver/t23/tx_isp_t23_core.c) runs against stubs
# (writel/readl on a register bank, sensor/CSI helpers return 0) for MIPI attrs with random mipi_sc words, every
# frame mode 0/1/2/5 and OTHER_MIPI / SONY_MIPI.  Expected values from stock tx_isp_vic_start (tx-isp-t23.ko md5
# 8237acb1, .text 0x290; vic+184 = register base, vic+272 = sensor attr):
#   0x2d8-0x2e0  SONY_MIPI (attr+0x18 == 1): 0x10 = 0x20000           (OTHER_MIPI: 0x10 not written by stock)
#   0x424-0x43c  0x110 = attr+0x30 << 16 | u16 attr+0x50
#   0x440-0x46c  0x114 / 0x118 / 0x11c = u16 attr+0x54 / +0x58 / +0x5c
#   0x470-0x4c8  frame mode attr+0x78: 0 -> 0x4440, 1 -> 0x4140, 2 -> 0x4240 into 0x1ac and 0x1a8, else logged, not written
#   0x520-0x550  after the idle poll: 0x104 = u16 +0x56 << 16 | u16 +0x52, 0x108 = u16 +0x5e << 16 | u16 +0x5a
# Open delta kept (device-tested, driver/t23/docs/START_STOP_SEQUENCE_STOCK_VS_OPEN.md): OTHER_MIPI 0x10 = 1.
# --mutate: every source mutant must make the model fail.
N=check_t23_vic_start_2092
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
H=$(cd "$(dirname "$0")" && pwd); D=${1:-$H/../driver/t23}; F=$D/tx_isp_t23_core.c
[ -r "$F" ] || { echo "$N: $F not readable"; exit 2; }
CC=${HOSTCC:-cc}
command -v "$CC" > /dev/null 2>&1 || { echo "$N: SKIP (no host cc)"; exit 0; }
W=$(mktemp -d) || exit 2; trap 'rm -rf "$W"' EXIT

model() {	# model <core.c>
	b=$(awk '/^static int regtrace_t23_vic_start_repaired\(unsigned char \*vic,$/{p=1} p{print} p&&/^}/{exit}' "$1")
	v=$(awk '/^struct t23_subdev_stream_view \{$/{p=1} p{print} p&&/^};/{exit}' "$1")
	d=$(grep -E '^#define REGTRACE_T23_(ATTR_MIPI_[A-Z0-9_]+|ATTR_DBUS_TYPE|VIC_WIDTH_OFFSET|VIC_HEIGHT_OFFSET) ' "$1")
	[ -n "$b" ] && [ -n "$v" ] && [ -n "$d" ] || { echo "regtrace_t23_vic_start_repaired / view / defines not found"; return 3; }
	{ cat <<'EOF'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#define __iomem
#define KERN_ERR ""
#define KERN_WARNING ""
#define EINVAL 22
#define ENODEV 19
#define ENOIOCTLCMD 515
#define printk(...) ((void)0)
#define wmb() ((void)0)
#define REGTRACE_TX_SENSOR_DATA_INTERFACE_MIPI 1U
struct tx_isp_subdev { int x; };
static uint32_t reg[0x80], wrote[0x80];
static unsigned char bank[0x200];
#define BASE ((void *)bank)
static void wr(uint32_t v, void *a) { size_t o = (unsigned char *)a - bank; reg[o / 4] = v; wrote[o / 4]++; }
static uint32_t rd(void *a) { return reg[((unsigned char *)a - bank) / 4]; }
#define writel(v, a) wr((uint32_t)(v), (void *)(a))
#define readl(a) rd((void *)(a))
static bool regtrace_t23_source_sensor_stream = true, regtrace_t23_source_csi_stream = false;
static unsigned char *regtrace_t23_csi_sd;
static int vic_start_ok; static bool regtrace_t23_vic_streaming;
static unsigned char attr[0x100];
static bool regtrace_t23_valid_ptr(uintptr_t p) { return p != 0; }
static int regtrace_t23_call_sensor_core_init(const char *r) { (void)r; return 0; }
static void regtrace_t23_seed_sensor_caches(const char *r) { (void)r; }
static unsigned char *regtrace_t23_resolve_sensor_attr(unsigned char *d, const char *r) { (void)d; (void)r; return attr; }
static uint32_t regtrace_t23_get_le32(const unsigned char *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static uint16_t regtrace_t23_get_le16(const unsigned char *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static uint32_t tx_isp_sensor_csi_bits_per_pixel(uint32_t f) { (void)f; return 10; }
static int regtrace_t23_csi_core_ops_init_repaired(struct tx_isp_subdev *s, int e, const char *r) { (void)s; (void)e; (void)r; return 0; }
static int regtrace_t23_call_sensor_stream(int e, const char *r) { (void)e; (void)r; return 0; }
static int regtrace_t23_wait_vic_idle(void *b, const char *r) { (void)b; (void)r; return 0; }
static void regtrace_t23_program_vic_irq_regs(void *b, const char *r) { (void)b; (void)r; }
EOF
	printf '%s\n%s\n%s\n' "$d" "$v" "$b"
	cat <<'EOF'
static int bad;
static void eq(const char *w, int c, uint32_t got, uint32_t want)
{ if (got != want) { if (!bad) printf("case %d: %s = 0x%x, stock 0x%x\n", c, w, got, want); bad = 1; } }
static uint16_t u16(int o) { return regtrace_t23_get_le16(attr + o); }
int main(void)
{
	static unsigned char vic[0x200];
	struct t23_subdev_stream_view *vs = (struct t23_subdev_stream_view *)(void *)vic;
	int c, i;
	srand(2092);
	for (c = 0; c < 400; c++) {
		uint32_t fm = (uint32_t[]){ 0, 1, 2, 5 }[c & 3], sony = (c >> 2) & 1, iw = 640 + 8 * (rand() % 200), ih = 360 + 8 * (rand() % 100);
		for (i = 0; i < (int)sizeof(attr); i++) attr[i] = (unsigned char)rand();
		memset(vic, 0, sizeof(vic)); memset(reg, 0, sizeof(reg)); memset(wrote, 0, sizeof(wrote));
		vs->base = BASE;
		memcpy(attr + REGTRACE_T23_ATTR_DBUS_TYPE, &(uint32_t){ 1 }, 4);
		memcpy(attr + REGTRACE_T23_ATTR_MIPI_MODE, &sony, 4);
		memcpy(attr + REGTRACE_T23_ATTR_MIPI_IMAGE_WIDTH, &iw, 4);
		memcpy(attr + REGTRACE_T23_ATTR_MIPI_IMAGE_HEIGHT, &ih, 4);
		memcpy(attr + REGTRACE_T23_ATTR_MIPI_FRAME_MODE, &fm, 4);
		if (regtrace_t23_vic_start_repaired(vic, "t")) { printf("case %d: start failed\n", c); return 1; }
		eq("0x110", c, reg[0x110 / 4], iw << 16 | u16(0x50));
		eq("0x114", c, reg[0x114 / 4], u16(0x54));
		eq("0x118", c, reg[0x118 / 4], u16(0x58));
		eq("0x11c", c, reg[0x11c / 4], u16(0x5c));
		eq("0x104", c, reg[0x104 / 4], (uint32_t)u16(0x56) << 16 | u16(0x52));
		eq("0x108", c, reg[0x108 / 4], (uint32_t)u16(0x5e) << 16 | u16(0x5a));
		if (fm <= 2) {
			uint32_t want = fm == 0 ? 0x4440 : fm == 1 ? 0x4140 : 0x4240;
			eq("0x1ac", c, reg[0x1ac / 4], want); eq("0x1a8", c, reg[0x1a8 / 4], want);
		} else {
			eq("0x1ac written (invalid frame mode)", c, wrote[0x1ac / 4], 0);
			eq("0x1a8 written (invalid frame mode)", c, wrote[0x1a8 / 4], 0);
		}
		eq("0x10", c, reg[0x10 / 4], sony ? 0x20000 : 1);	/* OTHER_MIPI: documented open delta 1 */
		eq("0x1b0", c, reg[0x1b0 / 4], 0x10);
	}
	return bad;
}
EOF
	} > "$W/m.c"
	"$CC" -O1 -w -o "$W/m" "$W/m.c" > "$W/cc.log" 2>&1 || { head -5 "$W/cc.log"; return 4; }
	"$W/m"
}

out=$(model "$F"); rc=$?
[ $rc = 0 ] || { printf '%s\n' "$out"; echo "$N: FAILED (rc $rc)"; exit 1; }
echo "$N: ok (VIC 0x110/0x114/0x118/0x11c/0x104/0x108 from the mipi_sc words, frame-mode table, SONY 0x10 kept; 400 cases)"
[ $mut = 1 ] || exit 0
k=0; n=0
S='/^static int regtrace_t23_vic_start_repaired(unsigned char \*vic,$/,/^}/'
while IFS='|' read -r lbl m; do
	[ -n "$lbl" ] || continue
	n=$((n + 1)); sed "$S$m" "$F" > "$W/mut.c"
	cmp -s "$W/mut.c" "$F" && { echo "$N: mutation $lbl does not apply"; exit 1; }
	o=$(model "$W/mut.c"); r=$?
	if [ $r = 1 ]; then k=$((k + 1)); echo "$N: mutation $lbl killed ($(printf '%s\n' "$o" | head -1))"
	else echo "$N: mutation $lbl survived (rc $r)"; fi
done <<'MUT'
old_110_hcrop|s/regtrace_t23_get_le16(attr + REGTRACE_T23_ATTR_MIPI_SC_50),/regtrace_t23_get_le32(attr + REGTRACE_T23_ATTR_MIPI_HCROP_DIFF),/
old_114_zero|s/writel(regtrace_t23_get_le16(attr + REGTRACE_T23_ATTR_MIPI_SC_54), base + 0x114);/writel(0, base + 0x114);/
sc58_swap|s/writel(regtrace_t23_get_le16(attr + REGTRACE_T23_ATTR_MIPI_SC_58), base + 0x118);/writel(regtrace_t23_get_le16(attr + REGTRACE_T23_ATTR_MIPI_SC_5A), base + 0x118);/
old_11c_zero|s/writel(regtrace_t23_get_le16(attr + REGTRACE_T23_ATTR_MIPI_SC_5C), base + 0x11c);/writel(0, base + 0x11c);/
r104_half|s/regtrace_t23_get_le16(attr + REGTRACE_T23_ATTR_MIPI_SC_52), base + 0x104);/0, base + 0x104);/
r104_hi|s/writel((regtrace_t23_get_le16(attr + REGTRACE_T23_ATTR_MIPI_SC_56) << 16) |/writel((regtrace_t23_get_le16(attr + REGTRACE_T23_ATTR_MIPI_SC_54) << 16) |/
r108_hi|s/writel((regtrace_t23_get_le16(attr + REGTRACE_T23_ATTR_MIPI_SC_5E) << 16) |/writel((regtrace_t23_get_le16(attr + REGTRACE_T23_ATTR_MIPI_SC_5C) << 16) |/
r108_lo|s/regtrace_t23_get_le16(attr + REGTRACE_T23_ATTR_MIPI_SC_5A), base + 0x108);/regtrace_t23_get_le16(attr + REGTRACE_T23_ATTR_MIPI_SC_58), base + 0x108);/
old_invalid_fm|s/^        frame_mode_reg = 0;$/        frame_mode_reg = 0x4440;/
fm0|s/^        frame_mode_reg = 0x4440;$/        frame_mode_reg = 0x4140;/
old_sony_overwrite|s/if (regtrace_t23_get_le32(attr + REGTRACE_T23_ATTR_MIPI_MODE) != 1)$/if (1)/
MUT
[ $k = $n ] && [ $n -gt 0 ] || { echo "$N --mutate: FAILED ($k of $n mutations killed)"; exit 1; }
echo "$N --mutate: $k/$n source mutations killed"
