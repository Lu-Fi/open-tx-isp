#!/usr/bin/env python3
# t30_param_reload_2056_host.py   (Lu-Fi/openimp #2056)
# T30 calibration loader, real function texts on the host with a crafted bin: every core init restores the live tables from the
# file (OEM load_tx_isp_parameters 0xf6a4), a replaced file or another sensor is taken over, a short customer block or a bad
# file never touches the live tables, a file that is gone keeps the last good one; ispcore_core_ops_init goes on without one.
import sys
from t30_host_model import KSTUB, fn, main

NAMES = ("tx_isp_t30_param_crc32", "tx_isp_t30_param_range_valid", "tx_isp_t30_free_parameters", "tx_isp_t30_discard_param_manager",
	"tx_isp_t30_install_parameters", "tx_isp_t30_read_parameters", "tx_isp_t30_load_parameters")
SRC = KSTUB + r"""
#define TX_ISP_T30_CALIBRATION_COUNT 277
typedef long loff_t; typedef int mm_segment_t;
struct tx_isp_t30_param_header { char flag[8]; u32 size, crc; };
struct tx_isp_t30_lookup_table { void *ptr; u16 rows, cols, width, pad; };
struct tx_isp_t30_calibrations { struct tx_isp_t30_lookup_table *table[277]; };
struct tx_isp_t30_param_manager { char version[8]; struct tx_isp_t30_param_header headers[2]; void *data; u32 data_size; void *fw_data; struct tx_isp_t30_calibrations isp_param[2];
	struct tx_isp_t30_lookup_table param_table[277 * 2]; void *base_buf, *customer, *customer_buf; };
static struct tx_isp_t30_param_manager *tx_isp_t30_param_manager;
static char tmp_isp_param[sizeof(struct tx_isp_t30_calibrations)];
static const u32 tx_isp_t30_param_crc_table[8] = { 0x00000000, 0x77073096, 0xee0e612c, 0x990951ba, 0x076dc419, 0x706af48f, 0xe963a535, 0x9e6495a3 };
static int live, opens; static unsigned customer;
static void tctl_ratio_reset(void) {}	/* openimp #2546 */
static void *kmalloc(size_t n, int g) { live++; return malloc(n); }
static void *kzalloc(size_t n, int g) { live++; return calloc(1, n); }
static void kfree(void *p) { if (p) { live--; free(p); } }
#define strlcpy k_strlcpy
static size_t strlcpy(char *d, const char *s, size_t n) { snprintf(d, n, "%s", s); return strlen(s); }
struct inode_ { long i_size; }; struct dentry_ { struct inode_ *d_inode; }; struct file { struct dentry_ *f_dentry; };
static struct inode_ ino; static struct dentry_ den = { &ino }; static struct file fil = { &den };
static unsigned char bin[4096]; static int bin_len; static char bin_name[64];
#define O_RDONLY 0
static struct file *filp_open(const char *n, int f, int m) { if (!bin_len || strcmp(n, bin_name)) return (void *)-2L; ino.i_size = bin_len; opens++; return &fil; }
static void filp_close(struct file *f, void *x) { opens--; }
static long vfs_read(struct file *f, void *b, size_t n, loff_t *p) { memcpy(b, bin, n); return n; }
#define get_fs() 0
#define set_fs(x) ((void)0)
#define KERNEL_DS 0
static u16 b0[4] = { 1, 2, 3, 4 }, b5[2] = { 9, 9 };
static struct tx_isp_t30_lookup_table t0 = { b0, 1, 4, 2 }, t5 = { b5, 1, 2, 2 };
static void get_dynamic_calibrations(void *p) { ((struct tx_isp_t30_calibrations *)p)->table[0] = &t0; }
static void get_static_calibrations(void *p) { ((struct tx_isp_t30_calibrations *)p)->table[5] = &t5; }
static int init_tx_isp_customer_parameter(u32 c) { customer = c; return 0; }
@@
static void put(unsigned char **p, int cols, int first) { struct tx_isp_t30_lookup_table t = { 0, 1, cols, 2 }; memcpy(*p, &t, sizeof(t)); *p += sizeof(t); for (int i = 0; i < cols; i++) { u16 v = first + i; memcpy(*p, &v, 2); *p += 2; } }
static void mkbin(const char *sensor, int base, int cust)
{
	unsigned char *p = bin + 8 + 16, *h = bin + 8; struct tx_isp_t30_param_header hd = { "header0" };
	memset(bin, 0, sizeof(bin)); strcpy((char *)bin, "1.38");
	put(&p, 4, base); put(&p, 4, base + 100); put(&p, 2, base + 10); put(&p, 2, base + 110);
	hd.size = p - h - 16; hd.crc = tx_isp_t30_param_crc32((u32 *)(h + 16), hd.size / 4); memcpy(h, &hd, 16);
	h = p; p += 16; memset(p, 0x40 + base % 16, cust); memset(&hd, 0, 16); strcpy(hd.flag, "header1"); hd.size = cust; hd.crc = tx_isp_t30_param_crc32((u32 *)p, cust / 4); memcpy(h, &hd, 16);
	bin_len = p + cust - bin; snprintf(bin_name, sizeof(bin_name), "/etc/sensor/%s.bin", sensor);
}
#define L0(i) (((u16 *)t0.ptr)[i])
int main(void)
{
	const char *sa[1] = { "sc4236" }, *sb[1] = { "gc4653" }; struct tx_isp_t30_param_manager *m = (void *)1, *first;
	tx_isp_t30_load_parameters(sa, &m); CK(!m && t0.ptr == b0 && !live, "no file: not on the built-in tables");
	mkbin("sc4236", 500, 4); tx_isp_t30_load_parameters(sa, &m); CK(!m && t0.ptr == b0 && !live && !opens, "customer block of 4 bytes accepted / live tables touched");
	mkbin("sc4236", 500, 416); bin[60] ^= 1; tx_isp_t30_load_parameters(sa, &m); CK(!m && t0.ptr == b0 && !live, "bad CRC accepted");
	mkbin("sc4236", 500, 416); tx_isp_t30_load_parameters(sa, &m); first = m;
	CK(m && L0(0) == 500 && L0(3) == 503 && ((u16 *)t5.ptr)[1] == 511 && t0.cols == 4, "first load");
	CK(((u16 *)m->isp_param[1].table[0]->ptr)[0] == 600 && customer == (u32)(uintptr_t)m->customer && customer, "night table / customer block");
	L0(0) = 7; t0.cols = 3; ((u16 *)t5.ptr)[1] = 8; tx_isp_t30_load_parameters(sa, &m);
	CK(m == first && L0(0) == 500 && t0.cols == 4 && ((u16 *)t5.ptr)[1] == 511, "runtime edits survive a new core init (%d)", L0(0));
	mkbin("sc4236", 700, 416); tx_isp_t30_load_parameters(sa, &m); CK(m && L0(0) == 700 && live == 3 && tx_isp_t30_param_manager == m, "replaced file not taken over (%d, %d blocks)", L0(0), live);
	bin_len = 0; L0(0) = 3; first = m; tx_isp_t30_load_parameters(sa, &m); CK(m == first && L0(0) == 700, "file gone: last good one lost");
	tx_isp_t30_load_parameters(sb, &m); CK(!m && live == 3, "other sensor without a file takes the old calibration");
	mkbin("gc4653", 800, 416); tx_isp_t30_load_parameters(sb, &m); CK(m && L0(0) == 800 && live == 3, "other sensor: file not loaded (%d)", L0(0));
	bin_len = 0; tx_isp_t30_load_parameters(sb, &m); CK(m && L0(0) == 800, "other sensor: last good one lost");
	tx_isp_t30_load_parameters(sa, &m); CK(!m, "first sensor gets the calibration of the second");
	mkbin("gc4653", 800, 0); tx_isp_t30_load_parameters(sb, &m); CK(m && !m->customer && !customer, "empty customer block");
	tx_isp_t30_discard_param_manager(); CK(!live && !opens && !tx_isp_t30_param_manager, "leak: %d blocks, %d files", live, opens);
	return !!bad;
}
"""
N = "t30_param_reload_2056_host"
init = fn("ispcore_core_ops_init")
if "&tuning->param);\n\t\tif (!tuning->param)\n\t\t\tpr_err(" not in init or "return -EINVAL;\n\t\t}\n\t\tapical_init();" in init:
	sys.exit(N + ": FAIL (core init without a calibration file)")
main(N, lambda t: SRC.replace("@@", t), "\n".join(fn(x) for x in NAMES), [
	("cached manager (old code)", "param = tx_isp_t30_read_parameters(sensor_name);", "param = old; if (old) { *slot = old; return; } param = tx_isp_t30_read_parameters(sensor_name);"),
	("short customer block", "if (disk_header->size < 2 * 0xd0)\n\t\t\tgoto err_tables;", ""),
	("old manager leaked", "tx_isp_t30_free_parameters(old);", ""),
	("other sensor keeps the tables", "!strncmp(sensor_name, loaded_sensor, sizeof(loaded_sensor) - 1)", "1"),
	("file gone = no calibration", "param = old;\n\t}\n\tif (!param)", "}\n\tif (!param)"),
	("table size not restored", "live->table[index]->cols = day->cols;", ""),
	("tables not restored", "memcpy(live->table[index]->ptr, day->ptr, bytes);", "if (!old_) { old_ = 1; memcpy(live->table[index]->ptr, day->ptr, bytes); }".replace("old_", "param->headers[0].flag[7]")),
	("new image dropped", "!memcmp(param->data, old->data, old->data_size)", "1"),
	("night tables live", "day = param->isp_param[0].table[index];\n\t\tif (!live", "day = param->isp_param[1].table[index];\n\t\tif (!live"),
])
