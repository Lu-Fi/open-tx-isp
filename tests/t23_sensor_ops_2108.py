#!/usr/bin/env python3
"""openimp #2108: T23 sensor / slake leftovers.  A sync without an attribute clears the copy (stock 0x1604, 0x56c4), the VIC
slake takes the device mutex (0x1a08), the sensor list is walked under its mutex (0x4978), a built-in sensor driver is
accepted (0x48a8).  Vendor oracle: tools/ko_emu/hand_t23/sensor_ops_2108.spec.  usage: t23_sensor_ops_2108.py [--mutate]"""
import os, re, subprocess, sys, tempfile
HERE = os.path.dirname(os.path.abspath(__file__))
CORE = open(os.path.join(HERE, '../driver/t23/tx_isp_t23_core.c')).read()


def fn(s, name):
    m = re.search(r'^(?:static )?\w+ \*?%s\([^;{]*\)\n\{' % name, s, re.M)
    return s[m.start():s.index('\n}\n', m.start()) + 3]


def st(s, name):
    i = s.index('\nstruct %s {' % name) + 1
    return s[i:s.index('\n};', i) + 4]


H = r'''
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stddef.h>
#define EINVAL 22
#define ENODEV 19
#define KERN_INFO
#define printk(...) ((void)0)
#define isp_printf(...) ((void)0)
#define BUILD_BUG_ON(c) ((void)0)
#define TX_ISP_ABI_LEGACY_SUBDEV_PRIVATE0 0xd4
#define REGTRACE_TX_ISP_MODULE_SELF_OFFSET 0xd4
#define REGTRACE_T23_ATTR_DBUS_TYPE 0x14
struct list_head { struct list_head *next, *prev; };
#define container_of(p, t, m) ((t *)((char *)(p) - offsetof(t, m)))
#define list_for_each_entry(p, h, m) for (p = container_of((h)->next, __typeof__(*p), m); &p->m != (h); p = container_of(p->m.next, __typeof__(*p), m))
struct mutex { int x; }; struct module { int x; }; struct tx_isp_subdev;
struct i2c_board_info; struct i2c_adapter; struct i2c_client { char b[64]; };
static int bad, held, locks, unreg, tries, puts_, seeds, *watch, watch_v;
#define OK(c) do { if (!(c)) { printf("line %d: %s\n", __LINE__, #c); bad = 1; } } while (0)
static void private_mutex_lock(struct mutex *m) { (void)m; held++; locks++; if (watch) watch_v = *watch; }
static void private_mutex_unlock(struct mutex *m) { (void)m; held--; if (watch && *watch != watch_v) watch_v = -1; }
static bool regtrace_t23_valid_ptr(uintptr_t p) { return p != 0; }
static uint32_t regtrace_t23_source_sensor_width = 1920, regtrace_t23_source_sensor_height = 1080, regtrace_t23_source_sensor_mbus_code;
static int no_mbus; static int regtrace_t23_sensor_mbus(uint32_t *w, uint32_t *h, uint32_t *c) { (void)w; (void)h; (void)c; return no_mbus; }
static void regtrace_t23_seed_sensor_caches(const char *r) { (void)r; seeds++; }
static uint32_t regtrace_t23_get_le32(const unsigned char *p) { uint32_t v; memcpy(&v, p, 4); return v; }
static void vic_core_s_stream(struct tx_isp_subdev *s, int on);
static void vic_core_ops_init(struct tx_isp_subdev *s, int on);
static struct i2c_client client; static void *cdata; static int pin_ok = 1, regtrace_t23_sensor_pins;
static int private_request_module(int w, const char *f, ...) { (void)w; (void)f; return 0; }
static struct i2c_client *private_i2c_new_device(struct i2c_adapter *a, const struct i2c_board_info *b) { (void)a; (void)b; return &client; }
static bool private_try_module_get(struct module *m) { (void)m; tries++; return 1; }
static void private_module_put(struct module *m) { (void)m; puts_++; }
static void *private_i2c_get_clientdata(const struct i2c_client *c) { (void)c; return cdata; }
static void private_i2c_unregister_device(struct i2c_client *c) { (void)c; unreg++; }
static bool tx_isp_sensor_pin(int *p, struct module *m) { (void)p; (void)m; return pin_ok; }
#define T23_SENSOR_ATTR_COPY 0xdc
#define T23_SENSOR_ATTR_COPY_SIZE 0x50
@S:t23_vic_sensor_attr_view@
@S:t23_vic_slake_device_view@
struct t23_vic_slake_subdev_view { uint8_t pad_0[0xd4]; struct t23_vic_slake_device_view *dev_priv; } __attribute__((packed));
@S:t23_csi_sync_view@
@S:t23_registered_sensor@
@S:t23_sensor_subdev@
@F:vic_sensor_ops_sync_sensor_attr@
@F:csi_sensor_ops_sync_sensor_attr@
@F:tx_isp_vic_slake_subdev@
@F:isp_i2c_new_subdev_board@
@F:subdev_sensor_ops_enum_input@
static struct t23_vic_slake_device_view vicd; static struct t23_vic_slake_subdev_view vsd = { { 0 }, &vicd };
static void vic_core_s_stream(struct tx_isp_subdev *s, int on) { OK((void *)s == &vsd && !on && !held); vicd.state = 3; }
static void vic_core_ops_init(struct tx_isp_subdev *s, int on) { OK((void *)s == &vsd && !on && !held); vicd.state = 2; }
static int all(const uint8_t *p, int n, int v) { while (n--) if (p[n] != v) return 0; return 1; }
static uint8_t dev[512], sd[512], attr[512], board[64], drv[64]; static struct module mod;
int main(void)
{
	static struct t23_sensor_subdev vin; static struct t23_registered_sensor a, b; int32_t in[16]; void *p = dev; int i;

	/* sync without an attribute */
	memcpy(sd + 0xd4, &p, sizeof(p));
	memset(dev, 0xa5, sizeof(dev));
	OK(vic_sensor_ops_sync_sensor_attr(sd, NULL, NULL) == 0);
	OK(all(dev, 0xdc, 0xa5) && all(dev + 0xdc, 0x50, 0) && all(dev + 0x12c, 512 - 0x12c, 0xa5) && !seeds);
	memset(dev, 0xa5, sizeof(dev));
	OK(csi_sensor_ops_sync_sensor_attr((uint32_t)(uintptr_t)dev, 0) == 0);
	OK(all(dev, 0xdc, 0xa5) && all(dev + 0xdc, 0x50, 0) && all(dev + 0x12c, 512 - 0x12c, 0xa5) && !seeds);
	OK(vic_sensor_ops_sync_sensor_attr(sd, attr, NULL) == 0 && *(uint32_t *)(dev + 0xdc) == 1920 && *(uint32_t *)(dev + 0xe0) == 1080 && seeds == 1);
	no_mbus = 1; OK(vic_sensor_ops_sync_sensor_attr(sd, attr, NULL) == -ENODEV);
	/* VIC slake: 2 -> 1 inside the mutex, from any running state */
	watch = &vicd.state;
	for (i = 0; i < 5; i++) {
		vicd.state = i; locks = 0;
		OK(tx_isp_vic_slake_subdev((void *)&vsd) == 0 && locks == 1 && held == 0);
		OK(vicd.state == (i < 2 ? i : 1) && watch_v == (i < 2 ? i : -1));
	}
	watch = NULL;
	/* sensor client */
	p = drv; memcpy(client.b + 28, &p, sizeof(p)); p = NULL; cdata = sd;
	OK(isp_i2c_new_subdev_board(0, (uintptr_t)board, 0) == 0 && !tries);
	board[22] = 0x30;
	OK(isp_i2c_new_subdev_board(0, (uintptr_t)board, 0) == (int32_t)(uintptr_t)sd && !unreg && tries == 1 && puts_ == 1);	/* built in */
	p = &mod; memcpy(drv + 44, &p, sizeof(p));
	OK(isp_i2c_new_subdev_board(0, (uintptr_t)board, 0) == (int32_t)(uintptr_t)sd && !unreg && puts_ == 2);
	pin_ok = 0; OK(isp_i2c_new_subdev_board(0, (uintptr_t)board, 0) == 0 && unreg == 1 && puts_ == 3);
	pin_ok = 1; cdata = NULL; OK(isp_i2c_new_subdev_board(0, (uintptr_t)board, 0) == 0 && unreg == 2 && puts_ == 4);
	/* enum input */
	vin.sensors.next = &a.list; a.list.next = &b.list; b.list.next = &vin.sensors; a.index = b.index = 9; a.type = 1; b.type = 2;
	strcpy(a.name, "gc2053"); memset(b.name, 'x', sizeof(b.name)); locks = 0;
	memset(in, 0x55, sizeof(in)); in[0] = 0;
	OK(subdev_sensor_ops_enum_input(&vin, in) == 0 && !strcmp((char *)&in[1], "gc2053") && in[9] == 1 && in[10] == 0x55555555 && a.index == 0);
	memset(in, 0x55, sizeof(in)); in[0] = 1;
	OK(subdev_sensor_ops_enum_input(&vin, in) == 0 && all((uint8_t *)&in[1], 32, 'x') && in[9] == 2 && b.index == 1);
	in[0] = 2; OK(subdev_sensor_ops_enum_input(&vin, in) == -EINVAL);
	vin.sensors.next = &vin.sensors; in[0] = 0; OK(subdev_sensor_ops_enum_input(&vin, in) == -EINVAL);
	OK(locks == 4 && held == 0 && subdev_sensor_ops_enum_input(NULL, in) == -EINVAL && subdev_sensor_ops_enum_input(&vin, NULL) == -EINVAL);
	return bad;
}
'''


def check(s):
    if 'debug_ops = &regtrace_t23_isp_m0_proc_fops;' not in s or 'sd + 52) = (uint32_t)(uintptr_t)&regtrace_t23_ivdc_proc_fops;' not in s:
        return 'the node operations of the core or IVDC sub-device (+0x34) are not its /proc operations'
    try:
        c = re.sub(r'@S:(\w+)@', lambda m: st(s, m.group(1)), H)
        c = re.sub(r'@F:(\w+)@', lambda m: fn(s, m.group(1)), c)
    except (AttributeError, ValueError):
        return 'function missing'
    with tempfile.TemporaryDirectory() as t:
        open(t + '/t.c', 'w').write(c)
        r = subprocess.run(['gcc', '-w', '-O1', '-no-pie', '-fno-pie', '-o', t + '/t', t + '/t.c'], capture_output=True, text=True)
        if r.returncode:
            return 'host build: ' + r.stderr[:900]
        try:
            r = subprocess.run([t + '/t'], capture_output=True, text=True, timeout=20)
        except subprocess.TimeoutExpired:
            return 'timeout'
        return (r.stdout or 'crash') if r.returncode else ''


e = check(CORE)
if e:
    print('t23_sensor_ops_2108: ' + e); sys.exit(1)
if '--mutate' in sys.argv:
    M = [('debug_ops = &regtrace_t23_isp_m0_proc_fops;', 'debug_ops = (const struct file_operations *)&sclk_name;'),
         ('sd + 52) = (uint32_t)(uintptr_t)&regtrace_t23_ivdc_proc_fops;', 'sd + 52) = (uint32_t)(uintptr_t)&sclk_name;'),
         ('memset((char *)vic + T23_SENSOR_ATTR_COPY, 0, T23_SENSOR_ATTR_COPY_SIZE);', ''),
         ('memset((char *)csi + T23_SENSOR_ATTR_COPY, 0, T23_SENSOR_ATTR_COPY_SIZE);', ''),
         ('memset((char *)vic + T23_SENSOR_ATTR_COPY, 0, T23_SENSOR_ATTR_COPY_SIZE);\n\t\treturn 0;', 'return -ENODEV;'),
         ('        private_mutex_lock((struct mutex *)vic->mlock);\n', ''), ('        private_mutex_unlock((struct mutex *)vic->mlock);\n', ''),
         ('if (private_try_module_get(owner)) {', 'if (owner && private_try_module_get(owner)) {'),
         ('    if (subdev == NULL)\n        private_i2c_unregister_device(client);', ''),
         ('    private_mutex_lock((struct mutex *)sd->lock);\n    list_for', '    list_for'),
         ('        value[9] = sensor->type;', '        value[8] = sensor->type;'),
         ('if (count++ != (uint32_t)value[0])', 'if (++count != (uint32_t)value[0])')]
    for a, b in M:
        assert CORE.count(a) == 1, a
        if not check(CORE.replace(a, b)):
            print('mutant survived: ' + a); sys.exit(1)
    print('t23_sensor_ops_2108: %d mutants die' % len(M))
ko, obj = os.environ.get('T23_OEM_KO', ''), os.environ.get('T23_CORE_O', '')
if os.path.isfile(ko) and os.path.isfile(obj):
    emu = os.path.join(HERE, '../tools/ko_emu')
    r = subprocess.run([sys.executable, emu + '/t33_binoracle.py', ko, obj, emu + '/hand_t23/sensor_ops_2108.spec', '--n', '300'],
                       capture_output=True, text=True)
    if r.returncode or ' 0 mismatches' not in r.stdout.strip().split('\n')[-1]:
        print('t23_sensor_ops_2108: oracle red\n' + r.stdout[-600:]); sys.exit(1)
print('t23_sensor_ops_2108: ok')
