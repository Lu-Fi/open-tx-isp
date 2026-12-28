#!/usr/bin/env python3
"""openimp #2108: the T23 VIN / VIC / core table bodies reach the handlers through sd->ops->core / ->sensor with the
sub-device as first argument (stock 0x39f4, 0x3ac0, 0x3c40, 0x3f28, 0x681a0).  Vendor oracle: tools/ko_emu/hand_t23/
vin_vic_ops_2108.spec, tx_isp_vin_slake_2108.spec.  usage: t23_ops_2108.py [--mutate]"""
import os, re, subprocess, sys, tempfile
CORE = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../driver/t23/tx_isp_t23_core.c')).read()


def fn(s, name):
    m = re.search(r'^(?:static )?\w+ \*?%s\([^;{]*\)\n\{' % name, s, re.M)
    return s[m.start():s.index('\n}\n', m.start()) + 3]


def st(s, name):
    i = s.index('\nstruct %s {' % name) + 1
    return s[i:s.index('\n};', i) + 4]


H = r'''
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stddef.h>
#define ENODEV 19
#define ENOIOCTLCMD 515
#define BUILD_BUG_ON(c) ((void)0)
#define TX_ISP_ABI_LEGACY_SUBDEV_OPS_OFFSET 0xc8
#define REGTRACE_TX_ISP_EVENT_SYNC_SENSOR_ATTR 0x01000001U
#define T23_VIC_EVENT_PIPO 0x0300000aU
#define T23_VIC_EVENT_SUBDEV_INIT 0x01000000U
struct file_operations; struct list_head { struct list_head *next, *prev; };
struct tx_isp_subdev; struct mutex;
static int bad, prints;
#define OK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); bad = 1; } } while (0)
#define isp_printf(...) (prints++)
#define list_empty(l) 1
static void private_mutex_lock(struct mutex *m) { (void)m; }
static void private_mutex_unlock(struct mutex *m) { (void)m; }
static int tx_isp_subdev_pipo(void *sd, void *a) { (void)sd; (void)a; return 0; }
static void vin_s_stream(struct tx_isp_subdev *s, int on) { (void)s; (void)on; }
static int unset; static int32_t subdev_sensor_ops_set_input(void *s, int32_t *v) { (void)s; unset = *v; return 0; }
static void subdev_sensor_ops_release_all_sensor(void *s) { (void)s; }
#define T23_VIN_RUNNING 4
#define T23_VIN_INIT 3
#define T23_VIN_ACTIVATE 2
#define T23_VIN_SLAKE 1
@S:t23_subdev_sensor_ops@
@S:t23_subdev_core_ops@
@S:t23_subdev_ops_table@
@S:t23_subdev_view@
@S:t23_vin_device@
struct t23_ispcore_device { void *subdev[16]; };
@F:vic_core_ops_ioctl@
@F:t23_vin_core_ops_ioctl@
@F:tx_isp_vin_init@
@F:tx_isp_vin_reset@
@F:tx_isp_vin_slake_subdev@
@F:ispcore_sensor_ops_release_all_sensor@
static void *g_sd; static int g_v, g_ret, n;
static int32_t f_init(void *sd, int32_t v) { g_sd = sd; g_v = v; return g_ret; }
static int32_t f_reset(void *sd, int32_t v) { g_sd = sd; g_v = v + 100; return g_ret; }
static int f_sync(void *sd, void *a) { g_sd = sd; g_v = *(int *)a + 1; return g_ret; }
static int32_t f_rel(void *sd) { g_sd = sd; n++; return g_ret; }
int main(void)
{
	struct t23_subdev_core_ops c = { 0, f_init, f_reset };
	struct t23_subdev_sensor_ops so = { f_rel, f_sync, 0 };
	struct t23_subdev_ops_table ops = { &c, 0, 0, &so }, none = { 0 };
	struct t23_subdev_view sd = { { 0 }, &ops }, sd0 = { { 0 }, &none };
	struct t23_vin_device vin; struct t23_ispcore_device core;
	int v = 7;

	memset(&vin, 0, sizeof(vin)); memset(&core, 0, sizeof(core));
	OK(vic_core_ops_ioctl((void *)&sd, 0x01000000U, &v) == 0 && g_sd == &sd && g_v == 7);
	OK(vic_core_ops_ioctl((void *)&sd, 0x01000001U, &v) == 0 && g_sd == &sd && g_v == 8);
	OK(vic_core_ops_ioctl((void *)&sd0, 0x01000000U, &v) == 0);
	OK(t23_vin_core_ops_ioctl(&vin, 0x01000000U, 1) == 0);
	OK(tx_isp_vin_init(&vin, 1) == -1 && vin.state == 3 && tx_isp_vin_reset(&vin, 1) == -1 && prints == 2);
	vin.active = &sd; g_sd = 0;
	OK(t23_vin_core_ops_ioctl(&vin, 0x01000000U, 3) == 0 && g_sd == &sd && g_v == 3);
	g_ret = 5; OK(tx_isp_vin_init(&vin, 0) == 5 && g_v == 0 && vin.state == 2);
	OK(tx_isp_vin_reset(&vin, 4) == 5 && g_v == 104);
	g_ret = -515; OK(tx_isp_vin_init(&vin, 1) == 0 && tx_isp_vin_reset(&vin, 4) == 0);
	vin.refcnt = 2; tx_isp_vin_slake_subdev((uintptr_t)&vin); OK(vin.refcnt == 1 && unset == 0);
	tx_isp_vin_slake_subdev((uintptr_t)&vin); OK(vin.refcnt == 0 && unset == -1 && vin.state == 1);
	core.subdev[0] = &sd; core.subdev[3] = &sd0; core.subdev[15] = &sd;
	g_ret = 0; OK(ispcore_sensor_ops_release_all_sensor(&core) == 0 && n == 2 && g_sd == &sd);
	g_ret = 9; OK(ispcore_sensor_ops_release_all_sensor(&core) == 9 && n == 3);
	return bad;
}
'''


def check(s):
    try:
        c = re.sub(r'@S:(\w+)@', lambda m: st(s, m.group(1)), H)
        c = re.sub(r'@F:(\w+)@', lambda m: fn(s, m.group(1)), c)
    except (AttributeError, ValueError):
        return 'function missing'
    with tempfile.TemporaryDirectory() as t:
        open(t + '/t.c', 'w').write(c)
        r = subprocess.run(['gcc', '-w', '-O1', '-o', t + '/t', t + '/t.c'], capture_output=True, text=True)
        if r.returncode:
            return 'host build: ' + r.stderr[:900]
        r = subprocess.run([t + '/t'], capture_output=True, text=True, timeout=60)
        return (r.stdout or 'crash') if r.returncode else ''


e = check(CORE)
if e:
    print('t23_ops_2108: ' + e); sys.exit(1)
if '--mutate' in sys.argv:
    M = [('ops->core->init(sd, *(int32_t *)arg)', 'ops->core->init(ops, *(int32_t *)arg)'), ('sync_sensor_attr(sd, arg)', 'sync_sensor_attr(arg, arg)'),
         ('ret = sensor->ops->core->init(sensor, enable);', 'ret = 0;'), ('ret = sensor->ops->core->reset(sensor, on);', 'ret = 0;'),
         ('        vin->refcnt--;', '        vin->refcnt -= 4;'), ('        subdev_sensor_ops_set_input(vin, &none);', ''),
         ('release_all_sensor(sd);\n\t\tif (ret &&', 'release_all_sensor(sd);\n\t\tif (0 && ret &&')]
    for a, b in M:
        assert a in CORE, a
        if not check(CORE.replace(a, b)):
            print('mutant survived: ' + a); sys.exit(1)
    print('t23_ops_2108: %d mutants die' % len(M))
ko, obj = os.environ.get('T23_OEM_KO', ''), os.environ.get('T23_CORE_O', '')
if os.path.isfile(ko) and os.path.isfile(obj):
    emu = os.path.join(os.path.dirname(os.path.abspath(__file__)), '../tools/ko_emu')
    for spec in ('vin_vic_ops_2108', 'tx_isp_vin_slake_2108'):
        r = subprocess.run([sys.executable, emu + '/t33_binoracle.py', ko, obj, emu + '/hand_t23/' + spec + '.spec', '--n', '300'],
                           capture_output=True, text=True)
        if r.returncode or ' 0 mismatches' not in r.stdout.strip().split('\n')[-1]:
            print('t23_ops_2108: oracle ' + spec + ' red'); sys.exit(1)
print('t23_ops_2108: ok')
