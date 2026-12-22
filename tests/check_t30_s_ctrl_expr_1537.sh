#!/bin/sh
# check_t30_s_ctrl_expr_1537.sh [--mutate] [driver/t30]   (openimp #1537)
# Host guard for the T30 apical_isp_core_ops_s_ctrl EXPR_ATTR arm (vendor tx-isp-t30.ko 0x7f04..0x8004):
# one 12-byte user struct { u32 mode; u32 unit; u16 time; }, manual flag = mode != 0, us -> lines with the
# u16 line time at attr+0x80, mode 0 stops after the flag; unit != 1 sends the time (beyond vendor, #1446).
# Text part: the arm must call t30_s_ctrl_expr and no 12-byte copy into a scalar local may remain (old lift).
mut=0; [ "$1" = "--mutate" ] && { mut=1; shift; }
D=${1:-../driver/t30}; H=$D/tx_isp_t30_s_ctrl_expr.h; F=$D/tx_isp_t30_recovered.c
T=$(mktemp -d); trap 'rm -rf $T' EXIT
run() { h=$1
  cp "$h" $T/expr.h
  cat > $T/t.c <<'EOT'
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define __user
static uintptr_t gp_limit;
#define T30_GP_ADDR_LIMIT() (gp_limit)
static void __might_sleep(const char *f, int l, int o) { (void)f; (void)l; (void)o; }
static unsigned long copied;
static unsigned long copy_from_user(void *d, const void *s, unsigned long n) { memcpy(d, s, n); copied = n; return 0; }
static int printk(const char *f, ...) { (void)f; return 0; }
static int ncalls, fail_at; static uint32_t cid[4], cval[4];
static int apical_command(int t, int id, uint32_t v, int d, uint32_t *r) {
	(void)d; *r = 0; if (t != 1 || ncalls >= 4) return 9; cid[ncalls] = id; cval[ncalls] = v; return ++ncalls == fail_at ? 1 : 0; }
#include "expr.h"
_Static_assert(sizeof(struct t30_s_ctrl_expr) == 12, "user struct is 12 bytes like the vendor");
int main(void) {
	uint8_t attr[0x100]; struct t30_s_ctrl_expr u; int bad = 0, r;
#define CK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); bad = 1; } } while (0)
#define GO(m, un, tm, line, f) (memset(attr, 0x5a, sizeof(attr)), *(uint16_t *)(attr + 0x80) = (line), \
	u.mode = (m), u.unit = (un), u.time = (tm), ncalls = 0, fail_at = (f), copied = 0, t30_s_ctrl_expr(attr, (uintptr_t)&u))
	gp_limit = 0;
	r = GO(1, 1, 1000, 10, 0); CK(r == 0 && copied == 12 && ncalls == 2);
	CK(cid[0] == 0xf && cval[0] == 1 && cid[1] == 0x22 && cval[1] == 100);
	r = GO(5, 1, 0xffff, 0x101, 0); CK(r == 0 && ncalls == 2 && cval[0] == 1 && cval[1] == 0xffff / 0x101);
	r = GO(0, 1, 1000, 10, 0); CK(r == 0 && ncalls == 1 && cid[0] == 0xf && cval[0] == 0);
	r = GO(1, 2, 77, 10, 0); CK(r == 0 && ncalls == 2 && cval[1] == 77);	/* beyond vendor: unit != 1 */
	r = GO(1, 1, 1000, 0, 0); CK(r == -1 && ncalls == 0);
	r = GO(1, 1, 1000, 10, 1); CK(r == -1 && ncalls == 1);
	r = GO(1, 1, 1000, 10, 2); CK(r == -1 && ncalls == 2);
	*(uint32_t *)(attr + 0x80) = 0x00010000; *(uint16_t *)(attr + 0x80) = 0;	/* u16 read: upper half must not count */
	u.mode = 1; u.unit = 1; u.time = 9; ncalls = 0; fail_at = 0; r = t30_s_ctrl_expr(attr, (uintptr_t)&u); CK(r == -1 && ncalls == 0);
	gp_limit = ~(uintptr_t)0;	/* access check fails: nothing copied, auto mode */
	r = GO(1, 1, 1000, 10, 0); CK(copied == 0 && r == 0 && ncalls == 1 && cval[0] == 0);
	return bad;
}
EOT
  gcc -w -I$T -o $T/t $T/t.c 2>$T/err || { head -5 $T/err; return 1; }
  $T/t; }
b=$(awk '/^int32_t apical_isp_core_ops_s_ctrl\(void \*\*(arg1|tuning)[^;]*$/{p=1} p{print} p&&/^}/{exit}' "$F")
[ -n "$b" ] || { echo "apical_isp_core_ops_s_ctrl not found"; exit 1; }
echo "$b" | grep -q "return t30_s_ctrl_expr(" || { echo "EXPR arm does not call t30_s_ctrl_expr"; exit 1; }
echo "$b" | grep -qE "copy_from_user\(&(var_50|reason)" && { echo "12-byte copy into a scalar local still present (old lift)"; exit 1; }
run "$H" || exit 1
if [ $mut = 1 ]; then
  stale() { cmp -s "$H" "$1" && { echo "mutant pattern stale: $1"; exit 1; }; return 0; }
  sed 's/apical_command(1, 0xf, e.mode != 0,/apical_command(1, 0xf, e.mode == 0,/' "$H" > $T/m1.h; stale $T/m1.h; run $T/m1.h >/dev/null && { echo "mutant 1 survived"; exit 1; }
  sed 's/line_us = \*(uint16_t \*)((char \*)attr + 0x80);/line_us = *(uint32_t *)((char *)attr + 0x80);/; s/	uint16_t line_us;/	uint32_t line_us;/' "$H" > $T/m2.h; stale $T/m2.h; run $T/m2.h >/dev/null && { echo "mutant 2 survived"; exit 1; }
  sed 's/	if (e.mode == 0)/	if (0)/' "$H" > $T/m3.h; stale $T/m3.h; run $T/m3.h >/dev/null && { echo "mutant 3 survived"; exit 1; }
  sed 's/	it = e.time;/	it = 0;/' "$H" > $T/m4.h; stale $T/m4.h; run $T/m4.h >/dev/null && { echo "mutant 4 survived"; exit 1; }
  sed 's/copy_from_user(&e, (const void __user \*)uptr, sizeof(e));/copy_from_user(\&e, (const void __user *)uptr, 4);/' "$H" > $T/m5.h; stale $T/m5.h; run $T/m5.h >/dev/null && { echo "mutant 5 survived"; exit 1; }
fi
echo "t30_s_ctrl_expr_1537: ok"
