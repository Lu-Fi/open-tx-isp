#!/usr/bin/env python3
# t30_sensor_register_2062_host.py   (Lu-Fi/openimp #2062, beyond vendor)
# Real text of T30 subdev_sensor_ops_ioctl, case 0x2000000: SBUS type 2 (no subdev) is -EINVAL instead of a NULL
# read (OEM 0x260c lw 216(s2)); after a failed g_chip_ident or a refused module reference the i2c client is unregistered
# once and the subdev, freed by the sensor driver's remove(), is not touched again (OEM 0x266c deinits it).
from t30_host_model import KSTUB, fn, main

SRC = KSTUB + r"""
struct mutex { int held; };
struct i2c_adapter { int id, refs; };
struct i2c_client { struct i2c_adapter *adapter; };
struct i2c_board_info { char type[20]; unsigned short addr; };
struct tx_isp_t30_subdev;
struct tx_isp_t30_subdev_core_ops { int (*g_chip_ident)(void *, void *); int (*s_register)(void *, void *, int), (*g_register)(void *, void *, int); };
struct tx_isp_t30_sensor_ops_view { int (*ioctl)(void *, unsigned, void *); };
struct tx_isp_t30_subdev_ops { void *core; void *sensor; };
struct tx_isp_t30_subdev { struct { void *parent; const char *name; } module; int chip; struct tx_isp_t30_subdev_ops *ops; void *dev_priv, *host_priv; };
struct t30_sensor_register_info { char name[32]; int cbus_type; char i2c_type[20]; u16 i2c_addr, pad; int i2c_adapter_id; u8 pad_40[16]; };
struct t30_sensor_device { struct tx_isp_t30_subdev sd; u32 index, type; struct list_head list; struct t30_sensor_register_info info; };
struct tx_isp_t30_vin_device { struct tx_isp_t30_subdev sd; struct tx_isp_t30_subdev *active; struct list_head sensors; struct mutex mlock; int state; };
typedef int (*t30_sensor_ioctl_fn)(void *, unsigned, void *);
typedef int (*t30_sensor_probe_fn)(void *, void *);
typedef int (*t30_sensor_register_fn)(void *, void *, int);
static const char *t30_pf_sbus, *t30_pf_register, *t30_pf_release;
static struct i2c_adapter adap; static struct i2c_client cl; static struct t30_sensor_device *sens;
static int unreg, deinit, late, ident_rc, ref_rc, freed;
#define isp_printf(...) 0
#define private_mutex_lock(m) ((m)->held++)
#define private_mutex_unlock(m) ((m)->held--)
static struct i2c_adapter *private_i2c_get_adapter(int id) { adap.refs++; return id == 9 ? NULL : &adap; }
static void private_i2c_put_adapter(void *a) { ((struct i2c_adapter *)a)->refs--; }
static int ident(void *sd, void *chip) { return ident_rc; }
static struct tx_isp_t30_subdev_core_ops core = { ident };
static struct tx_isp_t30_subdev_ops ops = { &core, NULL };
static struct tx_isp_t30_subdev *isp_i2c_new_subdev_board(struct i2c_adapter *a, struct i2c_board_info *b)
{ cl.adapter = a; memset(sens, 0, sizeof(*sens)); sens->sd.ops = &ops; sens->sd.dev_priv = &cl; sens->sd.host_priv = sens; freed = 0; return &sens->sd; }
static void private_i2c_unregister_device(struct i2c_client *c) { unreg++; freed = 1; }	/* remove(): deinit + kfree(sensor) */
static void tx_isp_subdev_deinit(void *sd) { deinit++; if (freed) late++; }
static int tx_isp_t30_sensor_ref_get(void *s, void *sd) { return ref_rc; }
static void tx_isp_t30_sensor_ref_put(void *s) {}
static int subdev_sensor_ops_enum_input(void *f, void *a) { return 0; }
static int subdev_sensor_ops_set_input(void *f, void *a) { return 0; }
@@
int main(void)
{
	static struct t30_sensor_device mem; struct tx_isp_t30_vin_device vin = { .state = 2 }; struct t30_sensor_register_info info = { "s", 1, "s", 0x30, 0, 0 };
	int r;
	sens = &mem; INIT_LIST_HEAD(&vin.sensors);
	r = subdev_sensor_ops_ioctl(&vin, 0x2000000, &info);
	CK(r == 0 && vin.sensors.next == &mem.list && !unreg && !deinit && adap.refs == 1, "good sensor is not registered (r %d)", r);
	INIT_LIST_HEAD(&vin.sensors); adap.refs = 0; ident_rc = -19;
	r = subdev_sensor_ops_ioctl(&vin, 0x2000000, &info);
	CK(r == -22 && list_empty(&vin.sensors), "failed chip ident: r %d", r);
	CK(unreg == 1 && adap.refs == 0, "failed chip ident: client / adapter not released (%d, %d)", unreg, adap.refs);
	CK(!late, "failed chip ident: freed subdev deinited again");
	ident_rc = 0; ref_rc = -16; unreg = late = 0;
	r = subdev_sensor_ops_ioctl(&vin, 0x2000000, &info);
	CK(r == -22 && unreg == 1 && !late && list_empty(&vin.sensors), "refused module reference (r %d unreg %d late %d)", r, unreg, late);
	info.cbus_type = 2; unreg = deinit = 0;
	r = subdev_sensor_ops_ioctl(&vin, 0x2000000, &info);
	CK(r == -22 && !unreg && !vin.mlock.held, "SBUS type 2: r %d", r);
	info.cbus_type = 7;
	CK(subdev_sensor_ops_ioctl(&vin, 0x2000000, &info) == -22, "unknown SBUS type");
	return !!bad;
}
"""
main("t30_sensor_register_2062_host", lambda t: SRC.replace("@@", t), fn("subdev_sensor_ops_ioctl"), [
	("NULL subdev used (OEM)", "if (!subdev)\n\t\t\t\treturn -22;", ""),
	("deinit after the unregister (OEM)", "} else {\n\t\t\t\t\ttx_isp_subdev_deinit(subdev);\n\t\t\t\t}", "}\n\t\t\t\ttx_isp_subdev_deinit(subdev);"),
	("client kept", "private_i2c_unregister_device(client);\n\t\t\t\t} else", "} else"),
	("SBUS 2 reported as success", "if (!subdev)\n\t\t\t\treturn -22;", "if (!subdev)\n\t\t\t\treturn 0;"),
])
