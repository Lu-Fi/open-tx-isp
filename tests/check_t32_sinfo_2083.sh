#!/bin/sh
# check_t32_sinfo_2083.sh [driver dir]   (Lu-Fi/openimp #2083)
# /proc/jz/sensor of the T32 like the vendor sinfo_show (tx-isp-t32.ko 0x1208): min_fps / max_fps exist (words 0x384 / 0x388
# of the sensor object) and a size or rate word of 0 prints nothing.  The real key function on the host, mutants must fail.
D=${1:-$(dirname "$0")/../driver}; N=t32_sinfo_2083; CC=${CC:-cc}
[ -f "$D/t32/tx_isp_t32_sinfo.c" ] || { echo "usage: $0 [driver dir]" >&2; exit 2; }
T=$(mktemp -d) || exit 1
trap 'rm -rf "$T"' EXIT
run() { # <common sinfo.c> <t32 sinfo.c> <tag>
	{ cat <<'H'
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <stddef.h>
#include "tx_isp/tx_isp_sinfo.h"
#define T32_SD_KADJ 0
struct tx_isp_sinfo_slot { void *subdev; };
struct i2c_adapter { char head[0x1f0]; int nr; };	/* stand-in for <linux/i2c.h> (openimp #2082) */
static unsigned int tx_isp_sinfo_u32_at(const void *p, unsigned int o) { return *(const unsigned int *)((const char *)p + o); }
H
	grep -E '^#define T32_(SD_|SENSOR_|VIDEO_)' "$D/t32/tx_isp_t32_abi.h" | grep -v '^#define T32_SD_KADJ'
	awk '/^static const struct tx_isp_sinfo_config tx_isp_sinfo_config = \{/ {on = 1} on {print} on && /^};/ {exit}' "$2"
	awk '/^enum tx_isp_sinfo_key \{/ {on = 1} on {print} on && /^};/ {exit}' "$1"
	sed -n '/^static const struct tx_isp_sinfo_config/,/^};/p' "$2" | sed 's/tx_isp_sinfo_config = {/fixed_config = {/; s/^	.flags = .*/	.flags = 0,/'	# T41: the flag comes from its macro
	for v in tx_isp_sinfo_config:zero_word:tx_isp_sinfo_config.flags fixed_config:zero_fixed:TX_ISP_SINFO_STATIC_METADATA; do
		f=${v##*:}; v=${v%:*}
		awk '/^static bool tx_isp_sinfo_zero_word\(/ {on = 1} on {print} on && /^}/ {exit}' "$1" | sed "s/&tx_isp_sinfo_config/\&${v%:*}/; s/tx_isp_sinfo_zero_word/tx_isp_sinfo_${v#*:}/; s/TX_ISP_SINFO_CONFIG_FLAGS/$f/"
	done
	cat <<'H'
/* the per-sensor directories (openimp #2083, C-11) */
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
struct proc_dir_entry { int n; };
struct drv { struct { const char *name; } driver; };
struct pslot { bool used; void *dir; struct drv *drv; };
struct tx_isp_sinfo_vendor_state { int flat_owner; char alias[4][16]; };
static struct tx_isp_sinfo_vendor_state vst, *tx_isp_sinfo_vendor_state_ptr = &vst;
static struct proc_dir_entry root, *tx_isp_sinfo_root = &root; static int dirs, sets;
#define strlcpy put_name
static size_t strlcpy(char *d, const char *s, size_t n) { snprintf(d, n, "%s", s); return 0; }
static struct proc_dir_entry *proc_mkdir(const char *n, struct proc_dir_entry *p) { dirs++; return &root; }
static void tx_isp_sinfo_vendor_files_create(struct proc_dir_entry *d, struct pslot *s, int i) { sets++; }
H
	awk '/^static void tx_isp_sinfo_vendor_publish\(/ {on = 1} on {print} on && /^}/ {exit}' "$1" | sed 's/struct tx_isp_sinfo_slot/struct pslot/'
	cat <<'H'
int main(void)
{
	static const enum tx_isp_sinfo_key k[5] = { TX_ISP_SINFO_WIDTH, TX_ISP_SINFO_HEIGHT, TX_ISP_SINFO_FPS, TX_ISP_SINFO_MIN_FPS, TX_ISP_SINFO_MAX_FPS };
	static const unsigned int off[5] = { 828, 832, 896, 900, 904 };	/* vendor lw offsets */
	static unsigned int sd[512]; struct tx_isp_sinfo_slot s = { sd }, none = { NULL }; int i, j, bad = 0;

	for (i = 0; i < 5; i++) {
		memset(sd, 0, sizeof(sd)); bad += !tx_isp_sinfo_zero_word(&s, k[i]); bad += tx_isp_sinfo_zero_word(&none, k[i]);
		sd[off[i] / 4] = 25 << 16 | 1;
		for (j = 0; j < 5; j++) bad += tx_isp_sinfo_zero_word(&s, k[j]) != (i != j);
	}
	bad += tx_isp_sinfo_zero_word(&s, TX_ISP_SINFO_STATUS);
	memset(sd, 0, sizeof(sd)); for (i = 0; i < 5; i++) bad += tx_isp_sinfo_zero_fixed(&s, k[i]);	/* T41: constants */
	{
		struct drv a = { { "sc2336" } }, b = { { "a_sensor_with_a_long_name" } }; struct pslot p[3] = { { 1, &root, &a }, { 1, &root, &a }, { 1, &root, &b } };

		for (i = 0; i < 6; i++) tx_isp_sinfo_vendor_publish(&p[i % 3], i % 3);
		tx_isp_sinfo_vendor_publish(&p[2], 3);
		bad += dirs != 2 || sets != 3 || vst.flat_owner != 1 || vst.alias[1][0] || vst.alias[3][0];
	}
	bad += tx_isp_sinfo_config.flags != (TX_ISP_SINFO_REGINFO_WIRING | TX_ISP_SINFO_FPS_RANGE);
	bad += tx_isp_sinfo_config_check(&tx_isp_sinfo_config, tx_isp_sinfo_config.flags) != TX_ISP_SINFO_CONFIG_OK;
	bad += tx_isp_sinfo_config.adapter_nr_offset != offsetof(struct i2c_adapter, nr);
	printf("%d bad\n", bad); return !!bad;
}
H
	} >"$T/$3.c"
	$CC -O1 -w -I"$D/include" -I"$D/t32" "$T/$3.c" -o "$T/$3" 2>"$T/$3.err" || return 2
	timeout 10 "$T/$3" >"$T/$3.log" 2>&1 || return 1
	awk '/^static void tx_isp_sinfo_show_key\(/ {on = 1} on && /if \(tx_isp_sinfo_zero_word\(slot, selected_key\)\)/ {f = 1} on && /^}/ {exit !f}' "$1" || return 1
	! awk '/^static void tx_isp_sinfo_vendor_files_create\(/ {on = 1} on {print} on && /^}/ {exit}' "$1" | grep -q remove_proc
}
c=$D/common/tx_isp_sinfo.c; t=$D/t32/tx_isp_t32_sinfo.c
run "$c" "$t" ok || { echo "$N: FAIL"; head -6 "$T/ok.log" "$T/ok.err" 2>/dev/null; exit 1; }
n=0
mut() { # <name> <c|t> <sed>
	n=$((n + 1)); cp "$c" "$T/mc.c"; cp "$t" "$T/mt.c"; sed -i "$3" "$T/m$2.c"
	cmp -s "$c" "$T/mc.c" && cmp -s "$t" "$T/mt.c" && { echo "$N: mutant $1 did not apply"; exit 1; }
	run "$T/mc.c" "$T/mt.c" "m$n"; r=$?
	[ $r = 1 ] || { echo "$N: mutant $1 survived or does not build (rc $r)"; exit 1; }
}
mut no-range t 's/ | TX_ISP_SINFO_FPS_RANGE//'
mut min-word t 's/T32_SENSOR_VIDEO + 0x48/T32_SENSOR_VIDEO + 0x44/'
mut max-word t 's/T32_SENSOR_VIDEO + 0x4c/T32_SENSOR_VIDEO + 0x48/'
mut unbound c 's/return slot->subdev && !tx/return !slot->subdev || !tx/'
mut fixed-words c '/^	if (config_flags & TX_ISP_SINFO_STATIC_METADATA)$/{N;d}'
mut fixed-flag c 's/^	unsigned int config_flags = TX_ISP_SINFO_CONFIG_FLAGS;	.*/	unsigned int config_flags = c->flags;/'
mut dir-twice c 's/^			if (!strncmp(vs->alias\[i\], name,$/			if (0 \&\& !strncmp(vs->alias[i], name,/'
mut long-name c 's/^				     sizeof(vs->alias\[i\]) - 1))/				     99))/'
mut locked-remove c 's/^		proc_create_data(tx_isp_sinfo_vendor_files\[n\].name, 0444, dir,/		remove_proc_subtree("x", dir); &/'
mut not-used c 's/^	if (tx_isp_sinfo_zero_word(slot, selected_key))/	if (0)/'
echo "$N: PASS ($n mutants killed)"
