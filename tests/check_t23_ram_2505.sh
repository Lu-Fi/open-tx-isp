#!/bin/sh
# check_t23_ram_2505.sh [--mutate]: openimp #2505, T23 module RAM.  Source guard: the data that only functions without a
# caller use stays in sections of its own (the linker drops it with them), and the defog scratch pool holds the seven
# slab classes of one stock run (tx-isp-t23.ko 0x35b7c..0x35c28); the 12 KB flicker detector state exists only once a switch was
# set (both default to off).  With T23_KBUILD_CMD the object is built and every such
# object must be in its section.  The pool against stock: check_t23_deep_oracle_1491.sh; the loaded size: check_t23_ram_budget.sh.
H=$(cd "$(dirname "$0")" && pwd)
D=$H/../driver/t23
guard() {
	python3 "$H/plain_inline_regions.py" "$1/tx_isp_t23_core.c" || return 1	# a static inline is a plain static function
	python3 - "$1" <<'P' && host "$1/tx_isp_t23_ae_oem_glue.inc"
import re, sys
d = sys.argv[1] + '/'; bad = 0
rd = lambda n: open(d + n, encoding='latin-1').read()
def fail(m):
    global bad
    print('check_t23_ram_2505: ' + m); bad = 1
inc, core, glue, mode = rd('tx_isp_t23_dead_data.inc'), rd('tx_isp_t23_core.c'), rd('tx_isp_t23_adr_oem_glue.inc'), rd('tx_isp_t23_mode.c')
if core.count('\n#include "tx_isp_t23_dead_data.inc"\n') != 1: fail('tx_isp_t23_dead_data.inc is not included')
size = 0
for t, n, k, sec, m in re.findall(r'^static (unsigned char|uint32_t) (\w+)\[(\d+)\] T23_DEAD_(BSS|DATA)\((\w+)\);$', inc, re.M):
    if n != m: fail('%s is in the section of %s' % (n, m))
    size += int(k) * (4 if t == 'uint32_t' else 1)
    if not re.search(r'^static [^;=\n]*\b%s\[[^\]]*\]\s*[;=]' % n, core, re.M): fail(n + ' is no longer in the driver, take it off the list')
if size != 25484: fail('%d bytes in the list, 25484 expected' % size)
for k, sec in (('BSS', 'bss'), ('DATA', 'data'), ('RODATA', 'rodata')):
    if '\n#define T23_DEAD_%s(n) __attribute__((section(".%s.dead_" #n)))\n' % (k, sec) not in inc: fail('T23_DEAD_%s section' % k)
if '} t[] T23_DEAD_RODATA(af_params) = {' not in core: fail('the AF table keeps its targets')
if ' T23_DEAD_RODATA(adr_emu) = {\n\t\tLD_tiziano_adr_init' not in glue: fail('the emulator call table keeps the ADR / defog functions')
for f in 'adr_param_array_get adr_param_array_set adr_wdr_en g_adr_str_internal defog_param_array_get defog_param_array_set defog_wdr_en g_defog_str_internal'.split():
    if '&LD_tisp_%s)' % f in rd('tx_isp_t23_adr_oem.inc'): fail('LD_dispatch keeps LD_tisp_%s, no lifted call has it as target' % f)
if mode.count('[] T23_MODE_DEAD = {') != 1 or mode.count(' T23_MODE_DEAD = {') != 2 or '#define T23_MODE_DEAD __attribute__((section(".rodata.dead_mode")))' not in mode:
    fail('the mode profile table keeps the lifted refreshes')
m = re.search(r't23_adrlift_scratch_end\[7\] = \{([^}]*)\};\nstatic uint8_t t23_adrlift_scratch\[(\d+)\] __aligned\(32\);', glue)
if not m: fail('defog scratch pool not found')
else:
    e = [int(x) for x in m[1].split(',')]
    if [b - a for a, b in zip([0] + e, e)] != [128, 128, 256, 256, 512, 1024, 1024] or int(m[2]) != e[-1]: fail('defog scratch slots are not the stock classes')
if 't23_adrlift_scratch_end[i] - at >= need' not in glue: fail('a scratch slot smaller than its class can be handed out')
flk = rd('tx_isp_t23_ae_oem_glue.inc')
for x in ['static struct tx_isp_flicker *t23_flk_st OIMP_FLK_BSS;', 'module_param_cb(ae_flicker_detect, &t23_flk_switch_ops, &t23_ae_flicker_detect, 0644);',
          'module_param_cb(antiflicker_auto, &t23_flk_switch_ops, &t23_antiflicker_auto, 0644);', '\tvfree(t23_flk_st);\n'] + ['\tt23_flk.%s = st->%s;\n' % (f, f) for f in ('on', 'flag', 'figure', 'raised')]:
    if flk.count(x) != 1: fail('missing or changed: ' + x.strip())
if re.search(r'static struct tx_isp_flicker \w', flk): fail('static flicker state is back')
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
static struct tx_isp_flicker *t23_flk_st;
static int allocs, nomem;
static void *vzalloc(size_t n) { if (nomem) return NULL; allocs++; return n == 12312 ? calloc(1, n) : NULL; }
static int kstrtoint(const char *s, int b, int *v) { char *e; *v = strtol(s, &e, b); return e == s || *e ? -EINVAL : 0; }
static int param_set_int(const char *s, const struct kernel_param *kp) { return kstrtoint(s, 0, (int *)kp->arg); }
#define smp_wmb() __sync_synchronize()
#define ACCESS_ONCE(x) (*(volatile __typeof__(x) *)&(x))
C
	  sed -n '/^static int t23_flk_switch_set(/,/^}/p' "$1"
	  cat <<'C'
#define T(c) do { if (!(c)) { puts("flicker switch: " #c); return 1; } } while (0)
int main(void)
{
	int a = 0, b = 0; struct kernel_param pa = { &a }, pb = { &b };
	T(t23_flk_switch_set("0", &pa) == 0 && a == 0 && !allocs && !t23_flk_st);
	T(t23_flk_switch_set("x", &pa) == -EINVAL && a == 0 && !allocs);
	nomem = 1; T(t23_flk_switch_set("1", &pa) == -ENOMEM && a == 0 && !t23_flk_st);
	nomem = 0; T(t23_flk_switch_set("1", &pa) == 0 && a == 1 && allocs == 1 && t23_flk_st);
	T(t23_flk_switch_set("1", &pb) == 0 && b == 1 && allocs == 1);
	T(t23_flk_switch_set("0", &pa) == 0 && a == 0 && t23_flk_st);
	return 0;
}
C
	} > "$h/t.c"
	${CC:-gcc} -w -o "$h/t" "$h/t.c" && timeout 60 "$h/t"; rc=$?
	rm -rf "$h"
	return $rc
}
guard "$D" || { echo "check_t23_ram_2505: FAIL"; exit 1; }
if [ "${1:-}" = --mutate ]; then
	T=$(mktemp -d) || exit 1
	trap 'rm -rf "$T"' EXIT
	n=0
	while read -r f m; do
		[ -n "$f" ] || continue
		cp "$D/tx_isp_t23_dead_data.inc" "$D/tx_isp_t23_core.c" "$D/tx_isp_t23_adr_oem_glue.inc" "$D/tx_isp_t23_mode.c" "$D/tx_isp_t23_ae_oem_glue.inc" "$D/tx_isp_t23_adr_oem.inc" "$T/"
		sed -i "$m" "$T/$f"
		cmp -s "$D/$f" "$T/$f" && { echo "check_t23_ram_2505: mutant changes nothing: $m"; exit 1; }
		guard "$T" >/dev/null 2>&1 && { echo "check_t23_ram_2505: mutant survived: $m"; exit 1; }
		n=$((n + 1))
	done <<'M'
tx_isp_t23_core.c /tx_isp_t23_dead_data.inc/d
tx_isp_t23_core.c s/ T23_DEAD_RODATA(af_params)//
tx_isp_t23_dead_data.inc /T23_DEAD_BSS(awb_array_r)/d
tx_isp_t23_dead_data.inc s/T23_DEAD_BSS(adr_hist)/T23_DEAD_BSS(zone_rgbg)/
tx_isp_t23_dead_data.inc s/"\.bss\.dead_" #n/".bss.dead"/
tx_isp_t23_adr_oem_glue.inc s/ T23_DEAD_RODATA(adr_emu)//
tx_isp_t23_adr_oem.inc s/^\tif (func == (uint32_t)(uintptr_t)&LD_tisp_s_adr_str_internal) .*/&\n\tif (func == (uint32_t)(uintptr_t)\&LD_tisp_adr_wdr_en) return 0;/
tx_isp_t23_mode.c s/refresh_plan T23_MODE_DEAD/refresh_plan/
tx_isp_t23_adr_oem_glue.inc s/{ 128, 256, 512, 768, 1280, 2304, 3328 }/{ 128, 256, 384, 768, 1280, 2304, 3328 }/
tx_isp_t23_adr_oem_glue.inc s/scratch\[3328\]/scratch[3200]/
tx_isp_t23_adr_oem_glue.inc s/ - at >= need/ - at > 0/
tx_isp_t23_ae_oem_glue.inc s/if (v \&\& !t23_flk_st) {/if (!t23_flk_st) {/
tx_isp_t23_ae_oem_glue.inc s/if (v \&\& !t23_flk_st) {/if (v) {/
tx_isp_t23_ae_oem_glue.inc /^static int t23_flk_switch_set/,/^}/s/if (!st)/if (0)/
tx_isp_t23_ae_oem_glue.inc s/module_param_cb(antiflicker_auto, &t23_flk_switch_ops, &\(\w*\), 0644)/module_param_named(antiflicker_auto, \1, int, 0644)/
tx_isp_t23_ae_oem_glue.inc s/^\tvfree(t23_flk_st);//
tx_isp_t23_core.c \,^#include "../include/tx_isp/tx_isp_plain_inline.h",d
tx_isp_t23_core.c /^#include <linux.workqueue.h>/d;/^#pragma pop_macro/d
tx_isp_t23_core.c /^#include <linux.bitops.h>/d
M
	echo "check_t23_ram_2505: $n mutants killed"
fi
if [ -r "${T23_KBUILD_CMD:-}" ] && python3 -c "import elftools" 2>/dev/null; then
	O=$(mktemp -d) || exit 1
	sh "$H/t23_core_o.sh" "$O/core.o" && python3 - "$O/core.o" "$D/tx_isp_t23_dead_data.inc" <<'P'
import re, sys
from elftools.elf.elffile import ELFFile
e = ELFFile(open(sys.argv[1], 'rb')); have = {s.name for s in e.iter_sections()}
miss = [n for k, n in re.findall(r'T23_DEAD_(BSS|DATA)\((\w+)\);', open(sys.argv[2]).read()) if '.%s.dead_%s' % (k.lower(), n) not in have]
if len(have) < 500 or miss: sys.exit('check_t23_ram_2505: not in a section of its own: %s' % (miss or 'wrong object'))
P
	rc=$?
	rm -rf "$O"
	[ $rc = 0 ] || { echo "check_t23_ram_2505: FAIL (object)"; exit 1; }
else
	echo "check_t23_ram_2505: object part SKIP (T23_KBUILD_CMD / python3 pyelftools missing)"
	[ -z "${T40_ORACLE_STRICT:-}${T23_ORACLE_STRICT:-}" ] || exit 1	# openimp #2589
fi
echo "check_t23_ram_2505: ok"
