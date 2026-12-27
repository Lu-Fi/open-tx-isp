#!/bin/sh
# check_t21_ram_2505.sh [--mutate]: openimp #2505, T21 module RAM: the translation scratch of the lift goes with lift_xlate
# (sections of its own), the 12 KB flicker detector state exists only once a switch was set (both switches default to off).
# The loaded size: check_t21_ram_budget.sh.
H=$(cd "$(dirname "$0")" && pwd)
D=${D:-$H/../driver/t21}
guard() {
	python3 - "$1" <<'P' && host "$1/tx_isp_t21_recovered.c"
import re, sys
d = sys.argv[1] + '/'; bad = 0
rd = lambda n: open(d + n, encoding='latin-1').read()
def need(s, x, n=1):
    global bad
    if s.count(x) != n: print('check_t21_ram_2505: missing or changed: ' + x.strip()); bad = 1
lift, rec = rd('tx_isp_t21_adr_oem.inc'), rd('tx_isp_t21_recovered.c')
need(lift, 'static uint16_t lift_xlate_cache[64] __attribute__((section(".bss.dead_lift_xlate")));')
need(lift, 'static uint8_t lift_xlate_scratch[4096] __aligned(8) __attribute__((section(".bss.dead_lift_xlate")));')
need(rec, 'static struct tx_isp_flicker *t21_flk_st OIMP_FLK_BSS;')
if re.search(r'static struct tx_isp_flicker \w', rec): print('check_t21_ram_2505: static flicker state is back'); bad = 1
need(rec, 'module_param_cb(ae_flicker_detect, &t21_flk_switch_ops, &t21_ae_flicker_detect, 0644);')
need(rec, 'module_param_cb(antiflicker_auto, &t21_flk_switch_ops, &t21_antiflicker_auto, 0644);')
for f in ('on', 'flag', 'figure', 'raised'): need(rec, '\tt21_flk.%s = st->%s;\n' % (f, f))
need(rec, '\tvfree(t21_flk_st);\n}')
sys.exit(bad)
P
}
# the switch setter on the host: memory only when a switch goes on, once, and no switch without it
host() {
	h=$(mktemp -d) || return 1
	{ cat <<'C'
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
struct tx_isp_flicker { uint32_t w[3078]; };
struct kernel_param { void *arg; };
static struct tx_isp_flicker *t21_flk_st;
static int allocs, nomem;
static void *vzalloc(size_t n) { if (nomem) return NULL; allocs++; return n == 12312 ? calloc(1, n) : NULL; }
static int kstrtoint(const char *s, int b, int *v) { char *e; *v = strtol(s, &e, b); return e == s || *e ? -EINVAL : 0; }
static int param_set_int(const char *s, const struct kernel_param *kp) { return kstrtoint(s, 0, (int *)kp->arg); }
#define smp_wmb() __sync_synchronize()
#define ACCESS_ONCE(x) (*(volatile __typeof__(x) *)&(x))
C
	  sed -n '/^static int t21_flk_switch_set(/,/^}/p' "$1"
	  cat <<'C'
#define T(c) do { if (!(c)) { puts("flicker switch: " #c); return 1; } } while (0)
int main(void)
{
	int a = 0, b = 0; struct kernel_param pa = { &a }, pb = { &b };
	T(t21_flk_switch_set("0", &pa) == 0 && a == 0 && !allocs && !t21_flk_st);
	T(t21_flk_switch_set("x", &pa) == -EINVAL && a == 0 && !allocs);
	nomem = 1; T(t21_flk_switch_set("1", &pa) == -ENOMEM && a == 0 && !t21_flk_st);
	nomem = 0; T(t21_flk_switch_set("1", &pa) == 0 && a == 1 && allocs == 1 && t21_flk_st);
	T(t21_flk_switch_set("1", &pb) == 0 && b == 1 && allocs == 1);
	T(t21_flk_switch_set("0", &pa) == 0 && a == 0 && t21_flk_st);
	return 0;
}
C
	} > "$h/t.c"
	${CC:-gcc} -w -o "$h/t" "$h/t.c" && timeout 60 "$h/t"; rc=$?
	rm -rf "$h"
	return $rc
}
guard "$D" || { echo "check_t21_ram_2505: FAIL"; exit 1; }
if [ "${1:-}" = --mutate ]; then
	T=$(mktemp -d) || exit 1
	trap 'rm -rf "$T"' EXIT
	n=0
	while read -r f m; do
		[ -n "$f" ] || continue
		cp "$D/tx_isp_t21_adr_oem.inc" "$D/tx_isp_t21_recovered.c" "$T/"
		sed -i "$m" "$T/$f"
		cmp -s "$D/$f" "$T/$f" && { echo "check_t21_ram_2505: mutant changes nothing: $m"; exit 1; }
		guard "$T" >/dev/null 2>&1 && { echo "check_t21_ram_2505: mutant survived: $m"; exit 1; }
		n=$((n + 1))
	done <<'M'
tx_isp_t21_adr_oem.inc s/^\(static uint8_t lift_xlate_scratch\[4096\] __aligned(8)\).*/\1;/
tx_isp_t21_recovered.c s/if (v \&\& !t21_flk_st) {/if (!t21_flk_st) {/
tx_isp_t21_recovered.c s/if (v \&\& !t21_flk_st) {/if (v) {/
tx_isp_t21_recovered.c /^static int t21_flk_switch_set/,/^}/s/if (!st)/if (0)/
tx_isp_t21_recovered.c s/module_param_cb(antiflicker_auto, &t21_flk_switch_ops, &\(\w*\), 0644)/module_param_named(antiflicker_auto, \1, int, 0644)/
tx_isp_t21_recovered.c s/^\tt21_flk\.on = st->on;//
tx_isp_t21_recovered.c s/^\tvfree(t21_flk_st);//
M
	echo "check_t21_ram_2505: $n mutants killed"
fi
echo "check_t21_ram_2505: ok"
