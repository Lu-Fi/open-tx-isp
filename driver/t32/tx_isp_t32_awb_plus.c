// SPDX-License-Identifier: GPL-2.0
/* openimp #1341 oimp_awb_plus on T32 / T33: the parameter (own unit: no data of the lifted units moves); the hook is
 * t32_awb_plus_enter / _leave (tx_isp_t32_awb_plus.h) around the AWB frame work. */
#include <linux/module.h>
#include <linux/moduleparam.h>
#include "tx_isp_t32_awb_plus.h"

unsigned int awb_sat_weight;
#ifdef TX_ISP_T33
module_param(awb_sat_weight, uint, 0644);
MODULE_PARM_DESC(awb_sat_weight, "oimp_awb_plus: T33: AWB saturation weighting of the zones (0 = tuning bin = vendor, default; beyond vendor: 1 = min/max, 2 = min/mean on RAW colour, 3 = min/max, 4 = min/mean in white-balanced space)");
/* openimp #1649: the bin's own word 3438 (what OFF means on this sensor), as T32 */
unsigned int awb_sat_bin;
module_param(awb_sat_bin, uint, 0444);
MODULE_PARM_DESC(awb_sat_bin, "oimp_awb_plus: T33: read-only, the tuning bin's saturation weighting word (0 none, 1 min/max, 2 min/mean)");

/* openimp #1581: the T32 awb_recover rule (#1348, t32_awb_recover_step) on the T33 long algorithm (beyond vendor, default 0) */
unsigned int awb_recover, awb_recover_fired;
struct t32_awb_rec t33_awb_rec;
u32 t33_awb_ct_runs;
module_param(awb_recover, uint, 0644);
MODULE_PARM_DESC(awb_recover, "oimp_awb_plus: T33: 0 = vendor (default); N = restart the AWB history after N AWB frames held while the zone means moved (beyond vendor)");
module_param(awb_recover_fired, uint, 0444);
MODULE_PARM_DESC(awb_recover_fired, "oimp_awb_plus: T33: times awb_recover restarted the AWB history (read-only)");
#else
#include <linux/spinlock.h>
#include <linux/kernel.h>
#include <linux/slab.h>
module_param(awb_sat_weight, uint, 0644);
MODULE_PARM_DESC(awb_sat_weight, "oimp_awb_plus: T32: AWB saturation weighting of the zones (0 = tuning bin word = vendor, default, see awb_sat_bin; beyond vendor: 1 = min/max, 2 = min/mean on RAW colour, 3 = min/max, 4 = min/mean in white-balanced space, 5 = no weighting)");
/* the bin's own word 3438 (what OFF means on this sensor; PRJ007 gc4653: 2 = min/mean, so awb_sat_weight=2 is a no-op there) */
unsigned int awb_sat_bin;
module_param(awb_sat_bin, uint, 0444);
MODULE_PARM_DESC(awb_sat_bin, "oimp_awb_plus: T32: read-only, the tuning bin's saturation weighting word (0 none, 1 min/max, 2 min/mean)");

/* openimp #1348: restart the AWB history after a long hold while the scene colour moved (beyond vendor, default 0) */
unsigned int awb_recover, awb_recover_fired;
module_param(awb_recover, uint, 0644);
MODULE_PARM_DESC(awb_recover, "oimp_awb_plus: T32: 0 = vendor (default); N = restart the AWB history after N AWB frames held while the zone means moved (beyond vendor)");
module_param(awb_recover_fired, uint, 0444);
MODULE_PARM_DESC(awb_recover_fired, "oimp_awb_plus: T32: times awb_recover restarted the AWB history (read-only)");

/* openimp #1348: diagnostic ring of the AWB decision path (read-only for the AWB; default off) */
#define T32_AWB_DIAG_N 40
unsigned int awb_diag;
module_param(awb_diag, uint, 0644);
MODULE_PARM_DESC(awb_diag, "oimp_awb_plus: T32: AWB decision ring (awb_diag_ring): 0 = off (default), N = one record every N AWB frames");
static struct t32_awb_diagrec t32_awb_diag_ring[T32_AWB_DIAG_N];
static unsigned int t32_awb_diag_pos, t32_awb_diag_n;
static DEFINE_SPINLOCK(t32_awb_diag_lock);

void t32_awb_diag_push(const struct t32_awb_diagrec *r)
{
	unsigned long fl;

	spin_lock_irqsave(&t32_awb_diag_lock, fl);
	t32_awb_diag_ring[t32_awb_diag_pos] = *r;
	t32_awb_diag_pos = (t32_awb_diag_pos + 1) % T32_AWB_DIAG_N;
	if (t32_awb_diag_n < T32_AWB_DIAG_N)
		t32_awb_diag_n++;
	spin_unlock_irqrestore(&t32_awb_diag_lock, fl);
}

/* oldest first: frame rc path valid0 d gR gB | wb_r wb_b cnt have calm ringeq | avg_r avg_b ct gain_r gain_b */
static int t32_awb_diag_get(char *buf, const struct kernel_param *kp)
{
	unsigned long fl;
	unsigned int i, n, pos;
	int len = 0;
	struct t32_awb_diagrec *cp = kmalloc(sizeof(t32_awb_diag_ring), GFP_KERNEL);	/* each reader its own */

	(void)kp;
	if (!cp)
		return -ENOMEM;
	spin_lock_irqsave(&t32_awb_diag_lock, fl);
	n = t32_awb_diag_n;
	pos = t32_awb_diag_pos;
	memcpy(cp, t32_awb_diag_ring, sizeof(t32_awb_diag_ring));
	spin_unlock_irqrestore(&t32_awb_diag_lock, fl);
	for (i = 0; i < n && len < PAGE_SIZE - 100; i++) {
		const struct t32_awb_diagrec *r = &cp[(pos + T32_AWB_DIAG_N - n + i) % T32_AWB_DIAG_N];

		len += scnprintf(buf + len, PAGE_SIZE - len, "%u %d %d %u %u %u %u|%u %u %u %u %u %u|%u %u %u %u %u\n",
				 r->frame, r->rc, r->path, r->valid0, r->d, r->gr, r->gb, r->wb_r, r->wb_b, r->cnt, r->have,
				 r->calm, r->ringeq, r->avg_r, r->avg_b, r->ct, r->gain_r, r->gain_b);
	}
	kfree(cp);
	return len;
}

static const struct kernel_param_ops t32_awb_diag_ops = {
	.get = t32_awb_diag_get,
};
module_param_cb(awb_diag_ring, &t32_awb_diag_ops, NULL, 0444);
MODULE_PARM_DESC(awb_diag_ring, "oimp_awb_plus: T32: last AWB decisions (awb_diag > 0), oldest first: frame rc path valid0 d gR gB|wb_r wb_b cnt have calm ringeq|avg_r avg_b ct gain_r gain_b");
#endif
