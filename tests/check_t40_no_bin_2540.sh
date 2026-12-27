#!/bin/sh
# check_t40_no_bin_2540.sh [--mutate] [driver/t40]: openimp #2540, S_INPUT refuses a sensor without a usable tuning bin
# (stock tisp_main_init 0x1e494..0x1e4d0 -> ispcore_core_ops_init 0x7a514 returns -1).  Host run of the driver's functions.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
mut=0
[ "${1:-}" = --mutate ] && { mut=1; shift; }
exec python3 - "${1:-$here/../driver/t40}" "$mut" <<'PY'
import os, re, subprocess, sys, tempfile
s = open(sys.argv[1] + '/tx_isp_t40_recovered.c', encoding='utf-8', errors='surrogateescape').read()
def func(s, name):
    m = re.search(r'^static [^\n;]*\b%s\([^;{]*\)\n\{.*?^\}\n' % name, s, re.M | re.S)
    if not m:
        print('check_t40_no_bin_2540: FAIL %s not found' % name); sys.exit(1)
    return m.group(0)
C = r'''
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/types.h>
#define REGTRACE_TISP_BIN_HEADER_BYTES 64
#define REGTRACE_TISP_PARAM_BYTES 1000
#define REGTRACE_TISP_BIN_MAX_BYTES 4096
#define __user
#define KERN_INFO ""
#define printk(...) 0
#define ENOIOCTLCMD 515
#define REGTRACE_TX_ISP_EVENT_SENSOR_SET_INPUT 0x02000004U
struct regtrace_tx_isp_initarg { int enable, vinum; };
static int live, calls, noload, nomem, regtrace_active_sensor_input; static char msg[300];
static uint8_t file[4096]; static ssize_t flen;
static bool regtrace_enable_tiziano_param_load = true; static void *regtrace_sensor_subdev = &live;
static const char *regtrace_t40_resolve_bin_path(void) { return "/etc/sensor/x-t40.bin"; }
static void *vzalloc(size_t n) { if (nomem) return NULL; live++; return calloc(1, n); }
static void t40_vfree(void *p) { if (p) live--; free(p); }
static int isp_printf(int l, const char *f, const char *p, int n) { (void)l; return snprintf(msg, sizeof(msg), f, p, n); }
static uint32_t regtrace_get_u32_unaligned(const void *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static ssize_t regtrace_tiziano_read_file(const char *path, void *b, size_t n) { (void)path; if (flen < 0) return flen; n = (size_t)flen < n ? (size_t)flen : n; memcpy(b, file, n); return n; }
static int copy_from_user(void *d, const void *s, size_t n) { memcpy(d, s, n); return 0; }
static int copy_to_user(void *d, const void *s, size_t n) { memcpy(d, s, n); return 0; }
static int regtrace_sensor_call_sensor_ioctl(uint32_t e, void *a) { (void)a; calls += e == REGTRACE_TX_ISP_EVENT_SENSOR_SET_INPUT; return 0; }
@CODE@
#define OK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); bad = 1; } } while (0)
static long go(void) { struct regtrace_tx_isp_initarg a = { 0, 0 }; calls = 0; msg[0] = 0; return regtrace_tx_isp_set_input_ioctl((unsigned long)(uintptr_t)&a); }
static void mk(uint32_t len, ssize_t n) { memset(file, 0, sizeof(file)); memcpy(file, "4.01", 4); memcpy(file + 8, "header0", 7); memcpy(file + 16, &len, 4); flen = n; }
#define REFUSED (go() < 0 && !calls && !live && strstr(msg, "/etc/sensor/x-t40.bin"))
int main(void)
{
	int bad = 0;
	mk(2000, 2064); OK(go() == 0 && calls == 1 && !live && !msg[0]);
	mk(2100, 2164); OK(go() == 0 && calls == 1);
	flen = -ENOENT; OK(REFUSED);
	flen = 0; OK(REFUSED);
	mk(2000, 2063); OK(REFUSED);
	mk(2000, 30); OK(REFUSED);
	mk(1999, 2064); OK(REFUSED);
	mk(2100, 2163); OK(REFUSED);
	mk(2000, 2064); file[0] = '5'; OK(REFUSED);
	mk(2000, 2064); file[8] = 'x'; OK(REFUSED);
	mk(2000, 2064); nomem = 1; OK(go() == -ENOMEM && !calls); nomem = 0;
	flen = -ENOENT; regtrace_enable_tiziano_param_load = false; OK(go() == 0 && calls == 1);
	return bad;
}
'''
names = ('t40_tuning_bin_valid', 't40_tuning_bin_check', 'regtrace_tx_isp_set_input_ioctl')
def run(s):
    if 'if (!t40_tuning_bin_valid(bin, nread)) {' not in func(s, 'regtrace_tiziano_load_parameters_safe'):
        return 'the loader does not use the same check'
    with tempfile.TemporaryDirectory() as t:
        open(t + '/a.c', 'w').write(C.replace('@CODE@', '\n'.join(func(s, n) for n in names)))
        r = subprocess.run([os.environ.get('CC', 'gcc'), '-w', '-o', t + '/a', t + '/a.c'], capture_output=True, text=True)
        if r.returncode:
            return 'compile: ' + r.stderr[:1000]
        r = subprocess.run([t + '/a'], capture_output=True, text=True, timeout=30)
        return None if r.returncode == 0 else r.stdout or 'rc %d' % r.returncode
e = run(s)
if e:
    print('check_t40_no_bin_2540: FAIL', e); sys.exit(1)
if sys.argv[2] == '1':
    M = [('    ret = t40_tuning_bin_check();   /* #2540 */\n', '    ret = 0;\n'), ('        ret = -1;\n    }\n    t40_vfree(bin);', '    }\n    t40_vfree(bin);'), ('    }\n    t40_vfree(bin);\n    return ret;', '    }\n    return ret;'),
         ('no usable tuning bin file %s (%d)\\n", path', 'no usable tuning bin file %s (%d)\\n", ""'), ('    if (nread < (ssize_t)(REGTRACE_TISP_BIN_HEADER_BYTES + REGTRACE_TISP_PARAM_BYTES * 2U))\n        return false;\n    len', '    len'),
         ('!strncmp((const char *)bin, "4.01", 4) && ', ''), ('!strncmp((const char *)bin + 8, "header0", 7) &&\n', ''), ('len >= REGTRACE_TISP_PARAM_BYTES * 2U && (size_t)nread', '(size_t)nread'),
         (' && (size_t)nread - REGTRACE_TISP_BIN_HEADER_BYTES >= len;', ';'), ('    if (!regtrace_enable_tiziano_param_load)\n        return 0;\n    bin', '    bin')]
    for a, b in M:
        if s.count(a) != 1:
            print('check_t40_no_bin_2540: mutant applies %d times: %s' % (s.count(a), a[:70])); sys.exit(1)
        e = run(s.replace(a, b))
        if not e or e.startswith('compile'):
            print('check_t40_no_bin_2540: mutant %s: %s' % (e or 'survived', a[:70])); sys.exit(1)
    print('check_t40_no_bin_2540: %d mutants killed' % len(M))
print('check_t40_no_bin_2540: ok')
PY
