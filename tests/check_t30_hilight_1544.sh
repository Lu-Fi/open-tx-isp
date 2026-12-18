#!/bin/sh
# check_t30_hilight_1544.sh [--mutate] [driver/t30]   (openimp #1544)
# T30 HILIGHT_DEPRESS set (0x0800002a), vendor tx-isp-t30.ko apical_isp_core_ops_s_ctrl 0x82fc..0x8444:
# table = struct { void *ptr; u16 rows; u16 cols; u16 width; } (lhu 4/6/8), size = rows*cols*width,
# memcpy(buf, table->ptr, size), entry 2 = value by width (sb 2 / sh 4 / sw 8), calibration 0x88.
# Ours: tx_isp_t30_tuning_ctl_set serves the id with tctl_hilight (host-tested here with stubs);
# the shadowed lifted arm in apical_isp_core_ops_s_ctrl (u32 reads at +4/+6/+8, copy from the descriptor) is gone.
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
D=${1:-../driver/t30}; F=$D/tx_isp_t30_recovered.c; C=$D/tx_isp_t30_tuning_ctl.h
T=$(mktemp -d); trap 'rm -rf $T' EXIT
fn() { awk -v s="$2" 'index($0, s) == 1 && $0 !~ /;$/ {p=1} p{print} p&&/^}/{exit}' "$1"; }
run() { src=$1 ctl=$2
  { awk '/^struct tx_isp_t30_lookup_table \{/{p=1} p{print} p&&/^\};/{exit}' "$src"; fn "$ctl" "static int tctl_hilight("; } > $T/fn.h
  cat > $T/t.c <<'EOT'
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
#include <stdbool.h>
enum { GFP_KERNEL };
struct v4l2_control { u32 id; int32_t value; };
#define TCTL_OFF_WDR 0x0ee4
#define TCTL_U32(t, off) (*(u32 *)((u8 *)(t) + (off)))
#define TCTL_TBL_AE_BALANCED_LINEAR 0x92
#define TCTL_CAL_AE_BALANCED_LINEAR 0x88
#define pr_err(...) 0
static void *kzalloc(size_t n, int f) { (void)f; return calloc(1, n); }
static void kfree(void *p) { free(p); }
struct tx_isp_t30_lookup_table;
static struct tx_isp_t30_lookup_table *g_tab;
static struct tx_isp_t30_lookup_table *tctl_table(void *t, void *c, u32 i) { (void)t; (void)c; return i == 0x92 ? g_tab : NULL; }
static u8 sent[64]; static u32 sent_id, sent_dir, sent_size, cal_status;
static int apical_api_calibration(u32 id, u32 dir, uintptr_t buf, u32 size, uintptr_t st) {
	sent_id = id; sent_dir = dir; sent_size = size; if (size <= sizeof(sent)) memcpy(sent, (void *)buf, size);
	*(u32 *)st = cal_status; return 0; }
#include "fn.h"
int main(void) {
	static u8 tuning[0x1000]; u8 data[64]; struct tx_isp_t30_lookup_table tab; struct v4l2_control c; int bad = 0, r, i;
#define CK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); bad = 1; } } while (0)
	_Static_assert(sizeof(tab.rows) == 2 && sizeof(tab.cols) == 2 && sizeof(tab.width) == 2, "u16 fields like vendor lhu 4/6/8");
	CK(offsetof(struct tx_isp_t30_lookup_table, width) == sizeof(void *) + 4);
	for (i = 0; i < 64; i++) data[i] = 0x40 + i;
	g_tab = &tab; tab.ptr = data; c.id = 0x0800002a;
	tab.rows = 2; tab.cols = 3; tab.width = 2; c.value = 0x1234; cal_status = 0; memset(sent, 0, sizeof(sent));
	r = tctl_hilight(tuning, 0, &c, true);
	CK(r == 0 && sent_id == 0x88 && sent_dir == 0 && sent_size == 12);
	CK(sent[4] == 0x34 && sent[5] == 0x12 && sent[0] == 0x40 && sent[3] == 0x43 && sent[6] == 0x46 && sent[11] == 0x4b);
	tab.rows = 1; tab.cols = 4; tab.width = 1; c.value = 0x77; memset(sent, 0, sizeof(sent));
	r = tctl_hilight(tuning, 0, &c, true); CK(r == 0 && sent_size == 4 && sent[2] == 0x77 && sent[1] == 0x41 && sent[3] == 0x43);
	tab.rows = 1; tab.cols = 3; tab.width = 4; c.value = 0x01020304; memset(sent, 0, sizeof(sent));
	r = tctl_hilight(tuning, 0, &c, true); CK(r == 0 && sent_size == 12 && sent[8] == 4 && sent[11] == 1 && sent[0] == 0x40);
	tab.width = 3; r = tctl_hilight(tuning, 0, &c, true); CK(r == -1);
	tab.width = 2; cal_status = 5; r = tctl_hilight(tuning, 0, &c, true); CK(r == -1); cal_status = 0;
	TCTL_U32(tuning, TCTL_OFF_WDR) = 1; sent_size = 0; r = tctl_hilight(tuning, 0, &c, true); CK(r == -1 && sent_size == 0);
	TCTL_U32(tuning, TCTL_OFF_WDR) = 0; tab.ptr = 0; r = tctl_hilight(tuning, 0, &c, true); CK(r == -1);
	return bad;
}
EOT
  gcc -w -include stddef.h -I$T -o $T/t $T/t.c 2>$T/err || { head -5 $T/err; return 1; }
  $T/t; }
b=$(fn "$F" "int32_t apical_isp_core_ops_s_ctrl(")
[ -n "$b" ] || { echo "apical_isp_core_ops_s_ctrl not found"; exit 1; }
echo "$b" | grep -q "case 0x800002a:" && { echo "shadowed lifted HILIGHT arm still in apical_isp_core_ops_s_ctrl (old lift)"; exit 1; }
grep -A1 "case 0x0800002a:" "$C" | grep -q "return tctl_hilight(tuning, core, c, true);" || { echo "tuning_ctl_set does not serve 0x0800002a"; exit 1; }
run "$F" "$C" || exit 1
if [ $mut = 1 ]; then
  stale() { cmp -s "$1" "$2" && { echo "mutant pattern stale: $2"; exit 1; }; return 0; }
  m() { n=$1; f=$2; e=$3; case $f in "$F") sed "$e" "$F" > $T/m.c; stale "$F" $T/m.c; run $T/m.c "$C" >/dev/null && { echo "mutant $n survived"; exit 1; };;
    *) sed "$e" "$C" > $T/m.h; stale "$C" $T/m.h; run "$F" $T/m.h >/dev/null && { echo "mutant $n survived"; exit 1; };; esac; return 0; }
  m 1 "$C" 's/memcpy(data, t->ptr, size);/memcpy(data, t, size);/'
  m 2 "$C" 's/((u16 \*)data)\[2\] = c->value;/((u16 *)data)[1] = c->value;/'
  m 3 "$C" 's/size = t->rows \* t->cols \* t->width;/size = t->rows * t->cols;/'
  m 4 "$C" 's/apical_api_calibration(TCTL_CAL_AE_BALANCED_LINEAR, 0,/apical_api_calibration(TCTL_CAL_AE_BALANCED_LINEAR, 1,/'
  m 5 "$C" 's/	if (ret) {/	if (0) {/'
  m 6 "$F" '/^struct tx_isp_t30_lookup_table {/,/^};/s/	u16 width;/	u32 width;/'
fi
echo "t30_hilight_1544: ok"
