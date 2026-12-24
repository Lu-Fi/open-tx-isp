/* openimp #1956 (TV-3): T10/T20 apical_isp_hi_light_depress_s/g_ctrl (real text, FN_FILE) use v[2] of table
 * AE_BALANCED_LINEAR; a table with fewer than three elements must be refused (stock 0x619c writes / reads
 * behind the copy). kzalloc gives exactly "size" bytes followed by a canary. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>

#define EBUSY 16
#define ENODEV 19
#define EINVAL 22
#define ENOMEM 12
#define EIO 5
#define GFP_KERNEL 0
#define ISPCORE_MODULE_ENABLE 1
#define COMMAND_SET 1
#define COMMAND_GET 0
#define CALIBRATION_AE_BALANCED_LINEAR 7
#define _CALIBRATION_AE_BALANCED_LINEAR 3
#define printk(...) do { } while (0)
typedef int ISP_CORE_MODE_DN_E;
struct v4l2_control { int id, value; };
struct v4l2_ctrl { int val; };
struct video_device { void *drv; };
typedef struct { unsigned char *ptr; unsigned short rows, cols, width; } LookupTable;
typedef struct { LookupTable *calibrations[8]; } isp_param_t;
typedef struct { isp_param_t isp_param[2]; } TXispPrivParamManage;
struct image_tuning_ctrls { struct v4l2_ctrl *wdr; int daynight; };
typedef struct { struct image_tuning_ctrls ctrls; } image_tuning_vdrv_t;
struct tx_isp_core_device { struct video_device *tun; TXispPrivParamManage *param; };
static void *video_get_drvdata(struct video_device *v) { return v->drv; }

#define CANARY 0x5a
static unsigned char pool[64];
static unsigned int pool_size;
static int canary_broken, allocs;
static void *kzalloc(unsigned int n, int f) { (void)f; allocs++; pool_size = n; memset(pool, CANARY, sizeof(pool)); memset(pool, 0, n); return pool; }
static void kfree(void *p) { unsigned int i; (void)p; for (i = pool_size; i < sizeof(pool); i++) if (pool[i] != CANARY) canary_broken = 1; }
static unsigned char table_bytes[64];
static unsigned char apical_api_calibration(int id, int dir, void *d, unsigned int n, int *ret)
{
	(void)id; *ret = 0;
	if (dir == COMMAND_GET) memcpy(d, table_bytes, n); else memcpy(table_bytes, d, n);
	return 0;
}
#include FN_FILE

int main(void)
{
	static struct v4l2_ctrl wdr;
	static image_tuning_vdrv_t tun = { { &wdr, 0 } };
	static struct video_device vd = { &tun };
	static LookupTable lt;
	static TXispPrivParamManage par;
	static struct tx_isp_core_device core = { &vd, &par };
	struct v4l2_control c;
	int r, bad = 0, w, e;

	par.isp_param[0].calibrations[_CALIBRATION_AE_BALANCED_LINEAR] = &lt;
	lt.ptr = table_bytes;
	for (w = 1; w <= 4; w *= 2) {
		for (e = 1; e <= 4; e++) {			/* elements: rows = 1, cols = e */
			lt.rows = 1; lt.cols = e; lt.width = w;
			memset(table_bytes, 0, sizeof(table_bytes));
			canary_broken = 0;
			c.value = 0x33;
			r = apical_isp_hi_light_depress_s_ctrl(&core, &c);
			if (e < 3 && (r != -EINVAL || canary_broken)) { printf("FAIL: s_ctrl w%d e%d: %d canary %d\n", w, e, r, canary_broken); bad = 1; }
			if (e >= 3 && (r != 0 || canary_broken || table_bytes[2 * w] != 0x33)) { printf("FAIL: s_ctrl w%d e%d valid: %d\n", w, e, r); bad = 1; }
			c.value = -1;
			r = apical_isp_hi_light_depress_g_ctrl(&core, &c);
			if (e < 3 && r != -EINVAL) { printf("FAIL: g_ctrl w%d e%d: %d value 0x%x\n", w, e, r, c.value); bad = 1; }
			if (e >= 3 && (r != 0 || c.value != 0x33)) { printf("FAIL: g_ctrl w%d e%d valid: %d 0x%x\n", w, e, r, c.value); bad = 1; }
		}
	}
	if (!bad) printf("t20_hilight_count_1956: ok\n");
	return bad;
}
