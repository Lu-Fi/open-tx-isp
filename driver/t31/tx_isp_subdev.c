#include <linux/module.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/clk.h>
#include <linux/interrupt.h>
#include <linux/irq.h>
#include "include/tx_isp.h"
#include "include/tx_isp_csi.h"
#include "include/tx_isp_vin.h"
#include "include/tx_isp_core.h"
#include "include/tx_isp_core_device.h"
#include "include/tx_isp_subdev_helpers.h"
#include "include/tx_isp_vic.h"
#include "include/tx_isp_sysfs.h"
#include "../include/tx_isp/tx_isp_frame_channel.h"
#include "../include/tx_isp/tx_isp_subdev.h"
#include "include/tx_isp_debug.h"
/* Keep the named T31 subdevice model pinned to the recovered legacy ABI. */
#if LINUX_VERSION_CODE < KERNEL_VERSION(5, 0, 0)
TX_ISP_ABI_ASSERT(t31_subdev_name,
    __builtin_offsetof(struct tx_isp_subdev, module.name) ==
    TX_ISP_ABI_SUBDEV_NAME_OFFSET);
TX_ISP_ABI_ASSERT(t31_subdev_irqdev,
    __builtin_offsetof(struct tx_isp_subdev, irqdev) ==
    TX_ISP_ABI_LEGACY_SUBDEV_IRQDEV_OFFSET);
TX_ISP_ABI_ASSERT(t31_subdev_clocks,
    __builtin_offsetof(struct tx_isp_subdev, clks) ==
    TX_ISP_ABI_LEGACY_SUBDEV_CLOCKS_OFFSET);
TX_ISP_ABI_ASSERT(t31_subdev_clk_num,
    __builtin_offsetof(struct tx_isp_subdev, clk_num) ==
    TX_ISP_ABI_LEGACY_SUBDEV_CLK_NUM_OFFSET);
TX_ISP_ABI_ASSERT(t31_subdev_ops,
    __builtin_offsetof(struct tx_isp_subdev, ops) ==
    TX_ISP_ABI_LEGACY_SUBDEV_OPS_OFFSET);
TX_ISP_ABI_ASSERT(t31_subdev_num_outpads,
    __builtin_offsetof(struct tx_isp_subdev, num_outpads) ==
    TX_ISP_ABI_LEGACY_SUBDEV_PAD_COUNT0);
TX_ISP_ABI_ASSERT(t31_subdev_num_inpads,
    __builtin_offsetof(struct tx_isp_subdev, num_inpads) ==
    TX_ISP_ABI_LEGACY_SUBDEV_PAD_COUNT1);
TX_ISP_ABI_ASSERT(t31_subdev_outpads,
    __builtin_offsetof(struct tx_isp_subdev, outpads) ==
    TX_ISP_ABI_LEGACY_SUBDEV_PAD_PTR0);
TX_ISP_ABI_ASSERT(t31_subdev_inpads,
    __builtin_offsetof(struct tx_isp_subdev, inpads) ==
    TX_ISP_ABI_LEGACY_SUBDEV_PAD_PTR1);
TX_ISP_ABI_ASSERT(t31_subdev_dev_priv,
    __builtin_offsetof(struct tx_isp_subdev, dev_priv) ==
    TX_ISP_ABI_LEGACY_SUBDEV_PRIVATE0);
TX_ISP_ABI_ASSERT(t31_subdev_host_priv,
    __builtin_offsetof(struct tx_isp_subdev, host_priv) ==
    TX_ISP_ABI_LEGACY_SUBDEV_PRIVATE1);
TX_ISP_ABI_ASSERT(t31_subdev_size,
    sizeof(struct tx_isp_subdev) == TX_ISP_ABI_LEGACY_SUBDEV_SIZE);
#endif

/* T31 uses the same complete 0x24-byte pad wire layout as the recovered
 * T23/T40/T41 implementations and the vendor SDK declarations. */
TX_ISP_ABI_ASSERT(t31_pad_owner,
    __builtin_offsetof(struct tx_isp_subdev_pad, sd) ==
    TX_ISP_ABI_PAD_OWNER_OFFSET);
TX_ISP_ABI_ASSERT(t31_pad_index,
    __builtin_offsetof(struct tx_isp_subdev_pad, index) ==
    TX_ISP_ABI_PAD_INDEX_OFFSET);
TX_ISP_ABI_ASSERT(t31_pad_type,
    __builtin_offsetof(struct tx_isp_subdev_pad, type) ==
    TX_ISP_ABI_PAD_TYPE_OFFSET);
TX_ISP_ABI_ASSERT(t31_pad_links_type,
    __builtin_offsetof(struct tx_isp_subdev_pad, links_type) ==
    TX_ISP_ABI_PAD_LINKS_TYPE_OFFSET);
TX_ISP_ABI_ASSERT(t31_pad_state,
    __builtin_offsetof(struct tx_isp_subdev_pad, state) ==
    TX_ISP_ABI_PAD_STATE_OFFSET);
TX_ISP_ABI_ASSERT(t31_pad_link,
    __builtin_offsetof(struct tx_isp_subdev_pad, link) ==
    TX_ISP_ABI_PAD_LINK_OFFSET);
TX_ISP_ABI_ASSERT(t31_pad_event,
    __builtin_offsetof(struct tx_isp_subdev_pad, event) ==
    TX_ISP_ABI_PAD_EVENT_OFFSET);
TX_ISP_ABI_ASSERT(t31_pad_private,
    __builtin_offsetof(struct tx_isp_subdev_pad, priv) ==
    TX_ISP_ABI_PAD_PRIVATE_OFFSET);
TX_ISP_ABI_ASSERT(t31_pad_size,
    sizeof(struct tx_isp_subdev_pad) == TX_ISP_ABI_PAD_STRIDE);

/* External reference to global ISP device */
extern struct tx_isp_dev *ourISPdev;

/* External sensor registration structures from tx_isp_module.c */
struct registered_sensor {
    char name[32];
    int index;
    struct tx_isp_subdev *subdev;
    struct i2c_client *client;
    struct list_head list;
};
extern struct list_head sensor_list;
extern struct mutex sensor_list_mutex;
extern int sensor_count;

/* Function declarations for Binary Ninja compatibility */
int isp_subdev_init_clks(struct tx_isp_subdev *sd, int clk_num);
int tx_isp_module_init(struct platform_device *pdev, struct tx_isp_subdev *sd);
void tx_isp_vic_quiesce_irq(struct tx_isp_vic_device *vic_dev);
int tx_isp_request_irq(struct platform_device *pdev, struct tx_isp_irq_info *irq_info);
void tx_isp_free_irq(struct tx_isp_irq_info *irq_info);
void tx_isp_disable_irq(void *arg1);
int ispcore_core_ops_init(struct tx_isp_subdev *sd, int on);
#line 108
void tx_isp_module_deinit(struct tx_isp_subdev *sd);
int isp_subdev_release_clks(struct tx_isp_subdev *sd);
int vic_core_ops_ioctl(struct tx_isp_subdev *sd, unsigned int cmd, void *arg);
int vic_event_handler(void *subdev, int event_type, void *data);
int tx_isp_module_notify_handler(struct tx_isp_module *module, unsigned int cmd, void *arg);

/*
 * Disable-depth gate.  The T31 stream path is not paired one to one: libimp
 * issues TX_ISP_VIDEO_LINK_STREAM_ON and STREAMON, each reaching
 * ispcore_video_s_stream(1) and so tx_isp_enable_irq(), while the line was
 * left at disable depth 1 by tx_isp_request_irq().  Linux 3.10 tolerated the
 * extra enable; newer kernels WARN "Unbalanced enable for IRQ".  Track per
 * IRQ whether this driver currently holds a disable and only issue the
 * matching enable_irq()/disable_irq() on a transition, so the depth never
 * leaves 0..1.  Observable result is the same as before: unmasked while
 * streaming, masked otherwise.
 */
void t31_irq_gate_enable(int irq);
void t31_irq_gate_disable(int irq);
#define T31_IRQ_GATES 4
static struct {
	int irq;
	int holders;	/* requests of this driver on the line (shared line) */
	atomic_t masked;
} t31_irq_gate[T31_IRQ_GATES];
static DEFINE_SPINLOCK(t31_irq_gate_lock);

static atomic_t *t31_irq_gate_get(int irq)
{
	unsigned long flags;
	atomic_t *ret = NULL;
	int i;

	spin_lock_irqsave(&t31_irq_gate_lock, flags);
	for (i = 0; i < T31_IRQ_GATES; i++) {
		if (t31_irq_gate[i].irq == irq) {
			ret = &t31_irq_gate[i].masked;
			goto out;
		}
	}
	for (i = 0; i < T31_IRQ_GATES; i++) {
		if (!t31_irq_gate[i].irq) {
			t31_irq_gate[i].irq = irq;
			atomic_set(&t31_irq_gate[i].masked, 0);
			ret = &t31_irq_gate[i].masked;
			break;
		}
	}
out:
	spin_unlock_irqrestore(&t31_irq_gate_lock, flags);
	return ret;
}

/* openimp #2035 A13: state and line change in one step under the gate lock, so two callers cannot leave them different.
 * _nosync: the VIC caller holds vic->lock (stock 0x11a10 calls disable_irq() there).  One CPU, and the lines have no
 * thread function: no handler can run while this code does, there is nothing to wait for. */
static void t31_irq_gate_set(int irq, int mask)
{
	unsigned long flags;
	atomic_t *m;

	if (irq <= 0)
		return;
	m = t31_irq_gate_get(irq);
	spin_lock_irqsave(&t31_irq_gate_lock, flags);
	if (!m || atomic_xchg(m, mask) != mask) {	/* !m: table full, legacy behaviour */
		if (mask)
			disable_irq_nosync(irq);
		else
			enable_irq(irq);
	}
	spin_unlock_irqrestore(&t31_irq_gate_lock, flags);
}

void t31_irq_gate_disable(int irq)
{
	t31_irq_gate_set(irq, 1);
}

void t31_irq_gate_enable(int irq)
{
	t31_irq_gate_set(irq, 0);
}

/* openimp #1812: the line was requested with IRQ_NOAUTOEN (kernel depth 1):
 * record the held disable without a second disable_irq(). */
static void t31_irq_gate_adopt_masked(int irq)
{
	atomic_t *m;

	if (irq <= 0)
		return;
	m = t31_irq_gate_get(irq);
	if (m)
		atomic_set(m, 1);
}

/* openimp #1902: count this driver's requests per line.  The gate state
 * mirrors the kernel disable depth, which outlives the free of one holder
 * of a shared line (irq_has_action() is not exported on 3.10). */
static void t31_irq_gate_hold(int irq)
{
	unsigned long flags;
	int i;

	if (irq <= 0 || !t31_irq_gate_get(irq))
		return;
	spin_lock_irqsave(&t31_irq_gate_lock, flags);
	for (i = 0; i < T31_IRQ_GATES; i++) {
		if (t31_irq_gate[i].irq == irq) {
			t31_irq_gate[i].holders++;
			break;
		}
	}
	spin_unlock_irqrestore(&t31_irq_gate_lock, flags);
}

/* Drop one holder; forget the line only with the last one (the next first
 * request sets the kernel depth anew). */
static void t31_irq_gate_release(int irq)
{
	unsigned long flags;
	int i;

	spin_lock_irqsave(&t31_irq_gate_lock, flags);
	for (i = 0; i < T31_IRQ_GATES; i++) {
		if (t31_irq_gate[i].irq != irq)
			continue;
		if (t31_irq_gate[i].holders > 0)
			t31_irq_gate[i].holders--;
		if (!t31_irq_gate[i].holders) {
			t31_irq_gate[i].irq = 0;
			atomic_set(&t31_irq_gate[i].masked, 0);
		}
	}
	spin_unlock_irqrestore(&t31_irq_gate_lock, flags);
}

static void tx_isp_irq_info_enable(struct tx_isp_irq_info *irq_info)
{
	if (!irq_info || irq_info->irq <= 0)
		return;

	t31_irq_gate_enable(irq_info->irq);
}

static void tx_isp_irq_info_disable(struct tx_isp_irq_info *irq_info)
{
	if (!irq_info || irq_info->irq <= 0)
		return;

	t31_irq_gate_disable(irq_info->irq);
}

/* Binary Ninja interrupt handlers - EXACT reference implementation */
irqreturn_t isp_irq_handle(int irq, void *dev_id);

/* Platform data structure moved to tx_isp.h for global access */

/* IRQ info structure - defined in tx_isp_device.h */

/* Frame channel states */
#define FRAME_CHAN_INIT    2
#define FRAME_CHAN_OPENED  3
#define FRAME_CHAN_STREAM  4

/* Properly prototype the vb2 helper functions */
static void __vb2_queue_free(void *queue, void *alloc_ctx);

/* frame_channel_open and forward declarations */
int frame_channel_open(struct inode *inode, struct file *file);
int frame_channel_release(struct inode *inode, struct file *file);
long frame_channel_unlocked_ioctl(struct file *file, unsigned int cmd, unsigned long arg);


#line 288
/* Frame buffer structure */
struct frame_channel_buffer {
    struct list_head list;      // For queue management
    struct v4l2_buffer v4l2_buf;  // V4L2 buffer info
    void *data;                   // Buffer data
    int state;                    // Buffer state
    dma_addr_t dma_addr;         // DMA address
};

/* Optional registration API (no-op if never used) */
/*
 * Event callback lookup: use VIC wrapper's event_callback_struct when the
 * subdev belongs to VIC, otherwise fall through.  This replaces the old
 * sd->event_callback_struct field that was removed for ABI compatibility.
 */
static void *sd_event_callback(struct tx_isp_subdev *sd)
{
    u32 i;

    if (!sd)
        return NULL;

    /* VIC subdev stores vic_dev in dev_priv; vic_dev has event_callback_struct */
    if (ourISPdev && ourISPdev->vic_dev &&
        sd == &ourISPdev->vic_dev->sd) {
        return ourISPdev->vic_dev->event_callback_struct;
    }

    if (ourISPdev) {
        for (i = 0; i < ISP_MAX_CHAN; i++) {
            if (sd == &ourISPdev->channels[i].subdev)
                return ourISPdev->channels[i].event_hdlr;
        }
    }

    return NULL;
}

static int tx_isp_dispatch_event_callback(struct tx_isp_subdev *sd,
                                          unsigned int event,
                                          void *data)
{
    struct tx_isp_channel_config *dispatch;

    if (!sd)
        return -EINVAL;

    dispatch = (struct tx_isp_channel_config *)sd_event_callback(sd);
    if (!dispatch || !dispatch->event_handler)
        return -ENOIOCTLCMD;

    return dispatch->event_handler(dispatch, event, data);
}

/* OEM-style tx_isp_send_event_to_remote: table jump first, compatibility fallbacks second */
int tx_isp_send_event_to_remote(struct tx_isp_subdev *sd, unsigned int event, void *data)
{
    int ret;

    pr_debug("*** tx_isp_send_event_to_remote: sd=%p, event=0x%x ***\n", sd, event);

    if (!sd)
        return -EINVAL;

    ret = tx_isp_dispatch_event_callback(sd, event, data);
    if (ret != -ENOIOCTLCMD)
        return ret;

    if (sd->ops && sd->ops->sensor && sd->ops->sensor->ioctl) {
        ret = sd->ops->sensor->ioctl(sd, event, data);
        if (ret != -ENOIOCTLCMD)
            return ret;
    }

    if (sd->ops && sd->ops->core && sd->ops->core->ioctl) {
        ret = sd->ops->core->ioctl(sd, event, data);
        if (ret != -ENOIOCTLCMD)
            return ret;
    }

    if (sd->ops && sd->ops->video && sd->ops->video->s_stream) {
        if (event == TX_ISP_FRAME_EVENT_STREAM_ON)
            return sd->ops->video->s_stream(sd, 1);
        else if (event == TX_ISP_FRAME_EVENT_STREAM_OFF)
            return sd->ops->video->s_stream(sd, 0);
    }

    return -ENOIOCTLCMD;
}




#line 451

extern struct tx_isp_dev *ourISPdev;

/* No external function dependencies needed - using safe direct implementation */

/* Subdevice initialization */
#define TX_ISP_LINKFLAG_DYNAMIC 0x1
#define TX_ISP_PADLINK_VIC     0x1
#define TX_ISP_PADLINK_DDR     0x2
#define TX_ISP_PADLINK_ISP     0x4

static int tx_isp_subdev_init_pads(struct tx_isp_subdev *sd,
                                   struct tx_isp_subdev_platform_data *pdata)
{
    struct tx_isp_subdev_pad *inpads = NULL;
    struct tx_isp_subdev_pad *outpads = NULL;
    int i;
    int input_count = 0;
    int output_count = 0;

    if (!sd || !pdata || !pdata->pads || pdata->pads_num <= 0)
        return 0;

    /* Only trust the OEM raw pad slots here.
     * The drifted named struct members can alias unrelated per-subdev state
     * before pad init runs (CSI is especially sensitive), which causes us to
     * skip pad allocation even though the OEM pad slots are still empty.
     */
    if (tx_isp_subdev_raw_inpads_get(sd) || tx_isp_subdev_raw_outpads_get(sd) ||
        tx_isp_subdev_raw_num_inpads_get(sd) || tx_isp_subdev_raw_num_outpads_get(sd))
        return 0;

    for (i = 0; i < pdata->pads_num; i++) {
        if (pdata->pads[i].type == TX_ISP_PADTYPE_INPUT)
            input_count++;
        else if (pdata->pads[i].type == TX_ISP_PADTYPE_OUTPUT)
            output_count++;
    }

    tx_isp_subdev_raw_num_inpads_set(sd, input_count);
    tx_isp_subdev_raw_num_outpads_set(sd, output_count);

    if (input_count > 0) {
        inpads = kzalloc(TX_ISP_OEM_SUBDEV_PAD_STRIDE * input_count, GFP_KERNEL);
        if (!inpads) {
            pr_err("Failed to malloc %s's inpads\n", sd->module.name ? sd->module.name : dev_name(sd->module.dev));
            tx_isp_subdev_raw_num_inpads_set(sd, 0);
            tx_isp_subdev_raw_num_outpads_set(sd, 0);
            return -ENOMEM;
        }
    }

    if (output_count > 0) {
        outpads = kzalloc(TX_ISP_OEM_SUBDEV_PAD_STRIDE * output_count, GFP_KERNEL);
        if (!outpads) {
            pr_err("Failed to malloc %s's outpads\n", sd->module.name ? sd->module.name : dev_name(sd->module.dev));
            kfree(inpads);
            tx_isp_subdev_raw_num_inpads_set(sd, 0);
            tx_isp_subdev_raw_num_outpads_set(sd, 0);
            return -ENOMEM;
        }
    }

    input_count = 0;
    output_count = 0;
    for (i = 0; i < pdata->pads_num; i++) {
        struct tx_isp_pad_descriptor *desc = &pdata->pads[i];
        struct tx_isp_subdev_pad *pad;

        if (desc->type == TX_ISP_PADTYPE_INPUT) {
            pad = tx_isp_subdev_raw_pad_at(inpads, input_count++);
        } else if (desc->type == TX_ISP_PADTYPE_OUTPUT) {
            pad = tx_isp_subdev_raw_pad_at(outpads, output_count++);
        } else {
            continue;
        }

        pad->sd = sd;
        pad->index = (desc->type == TX_ISP_PADTYPE_INPUT) ? (input_count - 1) : (output_count - 1);
        pad->type = desc->type;
        pad->links_type = desc->links_type;
        pad->state = TX_ISP_PADSTATE_FREE;
        tx_isp_subdev_init_link_record(pad);
        pad->event = NULL;
        pad->priv = NULL;
    }

    tx_isp_subdev_raw_inpads_set(sd, inpads);
    tx_isp_subdev_raw_outpads_set(sd, outpads);

    pr_info("tx_isp_subdev_init_pads: %s inpads=%u outpads=%u\n",
            sd->module.name ? sd->module.name : dev_name(sd->module.dev),
            tx_isp_subdev_raw_num_inpads_get(sd),
            tx_isp_subdev_raw_num_outpads_get(sd));
    return 0;
}

/* isp_subdev_init_clks - DEPRECATED: Use tx_isp_configure_clocks instead
 *
 * This function is overly complex and tries to initialize clocks per-subdev.
 * The correct approach is to call tx_isp_configure_clocks() once in
 * ispcore_core_ops_init, which initializes all 3 clocks (cgu_isp, isp, csi)
 * in the correct order and stores them in isp_dev.
 */
int isp_subdev_init_clks(struct tx_isp_subdev *sd, int clk_count)
{
    struct clk **clk_array = NULL;
    struct tx_isp_subdev_platform_data *pdata;
    struct tx_isp_device_clk *clk_configs;
    int i = 0;
    int error = 0;

    /* Binary Ninja: int32_t $s5 = *(arg1 + 0xc0) */
    /* Binary Ninja: int32_t $s1 = $s5 << 2 */
    int clk_array_size = clk_count << 2;

    pr_info("isp_subdev_init_clks: EXACT Binary Ninja MCP - Initializing %d clocks\n", clk_count);

    /* Get platform data for clock configuration */
    if (sd->module.dev && sd->module.dev->platform_data) {
        pdata = (struct tx_isp_subdev_platform_data *)sd->module.dev->platform_data;
        /* CRITICAL: Use platform data clock arrays - Binary Ninja: *($s1_1 + 8) */
        clk_configs = pdata->clks;
        pr_info("isp_subdev_init_clks: Using platform data clock arrays: %p\n", clk_configs);
    } else {
        pdata = NULL;
        clk_configs = NULL;
        pr_warn("isp_subdev_init_clks: No platform data - using fallback clocks\n");
    }

    /* Binary Ninja: if ($s5 != 0) */
    if (clk_count != 0) {
        clk_array = private_kmalloc(clk_array_size, GFP_KERNEL);

        /* Binary Ninja: if ($v0_1 == 0) */
        if (clk_array == NULL) {
            /* stock tx-isp-t31.ko (md5 66be5653) 0xd54c..0xd56c: $LC1, "isp_subdev_init_clks", 1715 (openimp #1129;
             * the decompiler had paired the call with the wrong format) */
            isp_printf(2, "%s[%d] Failed to allocate core's clks\n", "isp_subdev_init_clks", 1715);
            return 0xfffffff4;  /* Binary Ninja: return 0xfffffff4 */
        }

        /* Binary Ninja: memset($v0_1, 0, $s1) */
        memset(clk_array, 0, clk_array_size);

        /* Binary Ninja EXACT: Clock initialization using platform data arrays */
        /* int32_t* $s6_1 = arg2; int32_t* $s4_1 = $v0_1; int32_t $s0_2 = 0; */

        /* CRITICAL: Use platform data clock arrays - Binary Ninja: *($s1_1 + 8) */
        if (clk_configs) {
            pr_info("isp_subdev_init_clks: Using platform data clock configs\n");
        } else {
            /* Fallback to hardcoded arrays if no platform data */
            pr_warn("isp_subdev_init_clks: No platform data clock configs - using fallback\n");
        }

        /* Binary Ninja EXACT: Clock initialization using platform data arrays */
        i = 0;
        while (i < clk_count) {
            const char *clk_name;
            unsigned long clk_rate;

            /* CRITICAL: Get clock name and rate from platform data - Binary Ninja: *$s6_1 */
            struct clk *clk;
            if (clk_configs && i < clk_count) {
                clk_name = clk_configs[i].name;
                clk_rate = clk_configs[i].rate;
                pr_info("Platform data clock[%d]: name=%s, rate=%lu\n", i, clk_name, clk_rate);
            } else {
                /* Fallback to hardcoded values if no platform data */
                static const char *fallback_names[] = {"cgu_isp", "isp", "csi"};
                static unsigned long fallback_rates[] = {100000000, 0xffff, 0xffff};
                if (i < 3) {
                    clk_name = fallback_names[i];
                    clk_rate = fallback_rates[i];
                    pr_warn("Using fallback clock[%d]: name=%s, rate=%lu\n", i, clk_name, clk_rate);
                } else {
                    break; /* No more fallback clocks */
                }
            }

            /* Binary Ninja: int32_t $v0_3 = private_clk_get(*(arg1 + 4), *$s6_1) */
            clk = tx_isp_clk_get(sd->module.dev, clk_name);
            clk_array[i] = clk;

            /* Binary Ninja: if ($v0_3 u< 0xfffff001) */
            if (!IS_ERR_OR_NULL(clk)) {
                /* Binary Ninja: int32_t $a1_1 = $s6_1[1] */
                int result = 0;

                /* Binary Ninja: if ($a1_1 != 0xffff) */
                if (clk_rate != 0xffff) {
                    /* Binary Ninja: result_1 = private_clk_set_rate($v0_3, $a1_1) */
                    result = tx_isp_clk_set_rate(clk, clk_rate);
                    pr_info("Clock %s: set rate %lu Hz, result=%d\n", clk_name, clk_rate, result);
                }

                /* Binary Ninja: if ($a1_1 == 0xffff || result_1 == 0) */
                if (clk_rate == 0xffff || result == 0) {
                    i++;
                    /* Binary Ninja: continue to next clock */
                    continue;
                } else {
                    /* Binary Ninja: isp_printf(2, "sensor type is BT1120!\n", *$s6_1) */
                    pr_warn("[CLK] Subdev: Failed to set rate for clock '%s'\n", clk_name);
                    /* Binary Ninja: $s0_3 = $s0_2 << 2 - goto cleanup */
                    error = result;
                    goto cleanup_clocks;
                }
            } else {
                /* Binary Ninja: isp_printf(2, "Can not support this frame mode!!!\n", *$s6_1) */
                pr_warn("Failed to get clock %s\n", clk_name);
                /* Binary Ninja: result = *$s4_1; $s0_3 = $s0_2 << 2 - goto cleanup */
                error = IS_ERR(clk) ? PTR_ERR(clk) : -ENODEV;
                goto cleanup_clocks;
            }
        }

        /* Binary Ninja: *(arg1 + 0xbc) = $v0_1 */
        sd->clks = clk_array;
        pr_info("isp_subdev_init_clks: Successfully initialized %d clocks\n", clk_count);
    } else {
        /* Binary Ninja: *(arg1 + 0xbc) = 0 */
        sd->clks = NULL;
    }

    /* Binary Ninja: return 0 */
    return 0;

cleanup_clocks:
    /* Binary Ninja: Clock cleanup loop */
    for (int j = 0; j < i; j++) {
        if (clk_array[j] && !IS_ERR(clk_array[j])) {
            clk_put(clk_array[j]);
        }
    }

    /* Binary Ninja: private_kfree($v0_1) */
    private_kfree(clk_array);
    return error ? error : -EFAULT;
}


int tx_isp_notify(struct tx_isp_module *module, unsigned int notification, void *data)
{
	unsigned int notify_group = NOTIFICATION_TYPE_OPS(notification);
	int result = -ENOIOCTLCMD;
	int i;

	(void)module;

	if (!ourISPdev)
		return 0;

	if (notification == TX_ISP_EVENT_SYNC_SENSOR_ATTR) {
		struct tx_isp_video_in *video = (struct tx_isp_video_in *)data;

		if (!video || !video->attr)
			return -EINVAL;

		return tx_isp_sync_sensor_attr(ourISPdev, video->attr);
	}

	for (i = 0; i < ISP_MAX_SUBDEVS; i++) {
		struct tx_isp_subdev *sd = ourISPdev->subdevs[i];
		int call_result = -ENOIOCTLCMD;

		if (!sd || (uintptr_t)sd >= 0xfffff001 || !sd->ops)
			continue;

		switch (notify_group) {
		case NOTIFICATION_TYPE_CORE_OPS:
			if (sd->ops->core && sd->ops->core->ioctl)
				call_result = sd->ops->core->ioctl(sd, notification, data);
			break;
		case NOTIFICATION_TYPE_SENSOR_OPS:
			if (sd->ops->sensor && sd->ops->sensor->ioctl)
				call_result = sd->ops->sensor->ioctl(sd, notification, data);
			break;
		default:
			return 0;
		}

		if (call_result == -ENOIOCTLCMD)
			continue;
		if (call_result != 0)
			return call_result;

		result = 0;
	}

	return (result == -ENOIOCTLCMD) ? 0 : result;
}

int tx_isp_module_init(struct platform_device *pdev, struct tx_isp_subdev *sd)
{
	if (!pdev || !sd) {
		pr_err("tx_isp_module_init: Invalid parameters\n");
		return -EINVAL;
	}

	sd->module.dev = &pdev->dev;
	sd->module.name = pdev->name;
	sd->module.ops = NULL;
	sd->module.debug_ops = NULL;
	sd->module.parent = NULL;
	sd->module.notify = tx_isp_notify;

	return 0;
}

int tx_isp_request_irq(struct platform_device *pdev, struct tx_isp_irq_info *irq_info)
{
	int irq_num;
	struct irq_data *idata;
	bool line_busy;
	int ret;

	if (!pdev || !irq_info) {
		isp_printf(2, "tx_isp_request_irq: Invalid parameters\n");
		return -EINVAL;
	}

	irq_num = platform_get_irq(pdev, 0);
	if (irq_num < 0) {
		irq_info->irq = 0;
		irq_info->handler = NULL;
		irq_info->data = NULL;
		return 0;
	}

	/*
	 * openimp #1812: request the line disabled (depth 1, what the disable
	 * below used to leave).  tx_isp_subdev_init maps the registers only
	 * after this; a status latched by the previous load otherwise fires at
	 * once (stock 0xa2a4 request, 0xa300 disable).  NOAUTOEN only acts on
	 * the first action of a line: a shared line that is already live stays
	 * enabled and keeps the disable below (irq_to_desc / irq_has_action
	 * are not exported on 3.10 without SPARSE_IRQ, so test the line state).
	 */
	irq_set_status_flags(irq_num, IRQ_NOAUTOEN);
	ret = request_threaded_irq(irq_num,
					   isp_irq_handle,
					   NULL,
					   IRQF_SHARED,
					   dev_name(&pdev->dev),
					   irq_info);
	irq_clear_status_flags(irq_num, IRQ_NOAUTOEN);
	if (ret != 0) {
		pr_err("tx_isp_request_irq: failed for %s irq=%d ret=%d\n",
		       dev_name(&pdev->dev), irq_num, ret);
		irq_info->irq = 0;
		irq_info->handler = NULL;
		irq_info->data = NULL;
		return -4;	/* stock 0xa2e4 */
	}

	irq_info->irq = irq_num;
	irq_info->handler = (void *)tx_isp_irq_info_enable;
	irq_info->data = (void *)tx_isp_irq_info_disable;
	t31_irq_gate_hold(irq_num);
	idata = irq_get_irq_data(irq_num);
	line_busy = !idata || !irqd_irq_disabled(idata);
	if (line_busy)	/* shared line already live: NOAUTOEN had no effect */
		tx_isp_irq_info_disable(irq_info);
	else
		t31_irq_gate_adopt_masked(irq_num);
	pr_info("tx_isp_request_irq: registered irq %d for %s (dev_id=%p, left disabled)\n",
		irq_num, dev_name(&pdev->dev), irq_info);

	return 0;
}


/* tx_isp_free_irq - EXACT Binary Ninja reference implementation */
void tx_isp_free_irq(struct tx_isp_irq_info *irq_info)
{
    if (!irq_info || irq_info->irq <= 0) {
        pr_err("tx_isp_free_irq: Invalid IRQ info\n");
        return;
    }

	free_irq(irq_info->irq, irq_info);
    t31_irq_gate_release(irq_info->irq);
    irq_info->irq = 0;
    irq_info->handler = NULL;
    irq_info->data = NULL;

    pr_info("tx_isp_free_irq: IRQ freed\n");
}

/* A probe that fails frees its object: take back what tx_isp_subdev_init()
 * published (openimp #2009).  The VIC object stays, tx_isp_exit() owns it. */
void tx_isp_subdev_unpublish(struct tx_isp_subdev *sd)
{
	int i;

	if (!ourISPdev || !sd)
		return;
	for (i = 0; i < ISP_MAX_SUBDEVS; i++)
		if (ourISPdev->subdevs[i] == sd)
			ourISPdev->subdevs[i] = NULL;
	if (ourISPdev->vin_dev &&
	    sd == &((struct tx_isp_vin_device *)ourISPdev->vin_dev)->sd)
		ourISPdev->vin_dev = NULL;
}

/* tx_isp_subdev_init - EXACT Binary Ninja reference with safe struct member access */
int tx_isp_subdev_init(struct platform_device *pdev, struct tx_isp_subdev *sd,
                      struct tx_isp_subdev_ops *ops)
{
    struct resource *res;
    struct resource *mem_res = NULL;
    const char *dev_name_str;
    struct tx_isp_subdev_platform_data *pdata;
    struct tx_isp_irq_info *irq_owner = NULL;	/* dev_id of the IRQ we requested */
    void __iomem *regs;
    int ret;
    int i;

    pr_info("*** tx_isp_subdev_init: CALLED for device '%s' ***\n", pdev ? pdev->name : "NULL");
    pr_info("*** tx_isp_subdev_init: pdev=%p, sd=%p, ops=%p ***\n", pdev, sd, ops);
    pr_info("*** tx_isp_subdev_init: ourISPdev=%p ***\n", ourISPdev);

    /* Binary Ninja: if (arg1 == 0 || arg2 == 0) */
    if (pdev == NULL || sd == NULL) {
        /* Binary Ninja: isp_printf(2, tiziano_wdr_gamma_refresh, "tx_isp_subdev_init") */
        isp_printf(2, "tiziano_wdr_gamma_refresh", "tx_isp_subdev_init");
        return 0xffffffea;  /* Binary Ninja: return 0xffffffea */
    }

    /* Binary Ninja: *(arg2 + 0xc4) = arg3 */
    /* SAFE: Use struct member access instead of offset */
    sd->ops = ops;

	ret = tx_isp_module_init(pdev, sd);
	if (ret != 0) {
		isp_printf(2, "&vsd->snap_mlock", pdev->name);
		return 0xfffffff4;
	}

    /* DEBUG: Check what ops structure we're getting */
    pr_info("*** tx_isp_subdev_init: ops=%p, ops->core=%p ***\n", ops, ops ? ops->core : NULL);
    if (ops && ops->core && ops->core->init) {
        pr_info("*** tx_isp_subdev_init: ops->core->init=%p ***\n", ops->core->init);
    } else {
        pr_info("*** tx_isp_subdev_init: WARNING - ops->core->init is NULL! ***\n");
    }

    /* module.dev is already set by tx_isp_module_init above */
    pr_info("*** tx_isp_subdev_init: sd->module.dev=%p ***\n", sd->module.dev);

	if (ourISPdev && pdev->name &&
	    (strcmp(pdev->name, "isp-w02") == 0 ||
	     strcmp(pdev->name, "isp-w01") == 0 ||
	     strcmp(pdev->name, "isp-w00") == 0 ||
	     strcmp(pdev->name, "isp-m0") == 0 ||
	     strcmp(pdev->name, "isp-fs") == 0)) {
		int slot;

		if (strcmp(pdev->name, "isp-w02") == 0) {
			struct tx_isp_vic_device *vic_dev = container_of(sd, struct tx_isp_vic_device, sd);
			ourISPdev->vic_dev = vic_dev;
		} else if (strcmp(pdev->name, "isp-w00") == 0) {
			/* Keep one VIN object, as in the OEM graph.  Publishing the probed
			 * platform VIN here also prevents core probe from allocating a
			 * disconnected compatibility VIN later. */
			ourISPdev->vin_dev = container_of(sd, struct tx_isp_vin_device, sd);
		}

		slot = tx_isp_register_subdev_by_name(ourISPdev, sd);
		if (slot >= 0) {
			pr_info("*** tx_isp_subdev_init: published '%s' at subdev slot %d ***\n",
				pdev->name, slot);
		} else {
			pr_warn("*** tx_isp_subdev_init: failed to publish '%s' into subdev array ***\n",
				pdev->name);
		}
	}

    dev_name_str = dev_name(&pdev->dev);

    /* VIC interrupt registration moved to auto-linking function where registers are actually mapped */
    pr_info("*** tx_isp_subdev_init: VIC interrupt registration will happen in auto-linking function ***\n");

    /* Binary Ninja: char* $s1_1 = arg1[0x16] */
    /* SAFE: Get platform data using proper kernel API */
    pdata = dev_get_platdata(&pdev->dev);
    if (pdata != NULL) {
        /* CRITICAL: Skip IRQ request for devices that don't have IRQ resources */
        /* Only VIC (isp-w02) and Core (isp-m0) have IRQ resources */
        const char *dev_name_str = dev_name(&pdev->dev);
        const char *dev_name_check;
        if (strcmp(dev_name_str, "isp-w00") != 0 &&  /* VIN - no IRQ */
            strcmp(dev_name_str, "isp-w01") != 0 &&  /* CSI - no IRQ */
            strcmp(dev_name_str, "isp-fs") != 0) {   /* FS - no IRQ */
			{
				/* Use the persistent sd_irq_info from the wrapper struct
				 * as the dev_id for request_threaded_irq, so the IRQ
				 * handler can match it against known device pointers. */
				struct tx_isp_irq_info *irq_dst = NULL;
				if (strcmp(dev_name_str, "isp-m0") == 0 && ourISPdev) {
					irq_dst = &ourISPdev->sd_irq_info;
				} else if (strcmp(dev_name_str, "isp-w02") == 0 && ourISPdev && ourISPdev->vic_dev) {
					irq_dst = &ourISPdev->vic_dev->sd_irq_info;
				}
				if (irq_dst) {
					if (irq_dst == &ourISPdev->vic_dev->sd_irq_info)
						tx_isp_vic_quiesce_irq(ourISPdev->vic_dev);
					ret = tx_isp_request_irq(pdev, irq_dst);
					if (ret != 0)
						goto cleanup_irq;
					irq_owner = irq_dst;
					sd->irqdev.irq = irq_dst->irq;
				} else if (platform_get_irq(pdev, 0) >= 0) {
					/* no object that lives as long as the IRQ: a dev_id on
					 * the stack would dangle (openimp #2009) */
					pr_err("tx_isp_subdev_init: %s has an IRQ but no owner\n",
					       dev_name_str);
					ret = -EINVAL;
					goto cleanup_irq;
				} else {
					sd->irqdev.irq = 0;
				}
			}
        } else {
            pr_info("*** %s: Skipping IRQ request - device has no IRQ resource ***\n", dev_name_str);
        }

	        /* OEM BN: walk memory resources and prefer the one named
	         * "isp-device"; fall back to resource 0 if the synthetic platform
	         * device only exposes a single unnamed window.
	         */
	        mem_res = NULL;
	        for (i = 0; ; i++) {
	            struct resource *candidate;

	            candidate = platform_get_resource(pdev, IORESOURCE_MEM, i);
	            if (!candidate)
	                break;

	            if (candidate->name && !strcmp(candidate->name, "isp-device")) {
	                mem_res = candidate;
	                pr_info("tx_isp_subdev_init: selected named isp-device resource[%d] for %s\n",
	                        i, dev_name(&pdev->dev));
	                break;
	            }

	            if (!mem_res)
	                mem_res = candidate;
	        }
	        pr_info("tx_isp_subdev_init: platform_get_resource returned %p for device %s\n", mem_res, dev_name(&pdev->dev));
        if (mem_res) {
            pr_info("tx_isp_subdev_init: Memory resource found: start=0x%08x, end=0x%08x, size=0x%08x\n",
                    (u32)mem_res->start, (u32)mem_res->end, (u32)resource_size(mem_res));
        } else {
            /* CRITICAL FIX: Memory resources are optional for logical devices like VIN */
            pr_info("tx_isp_subdev_init: No memory resource for device %s (logical device - OK)\n", dev_name(&pdev->dev));
        }

        if (mem_res) {
            /* Binary Ninja: private_request_mem_region($a0_18, $v0_2[1] + 1 - $a0_18, $a2_11) */
            /* SAFE: Use struct member access for memory region */
            sd->res = request_mem_region(mem_res->start,
                                        resource_size(mem_res),
                                        pdev->name);
            if (!sd->res) {
                if (strcmp(dev_name(&pdev->dev), "isp-m0") != 0) {
                    /* Binary Ninja: isp_printf(2, "The parameter is invalid!\n", "tx_isp_subdev_init") */
                    pr_err("tx_isp_subdev_init: request_mem_region failed for %s (0x%08x-0x%08x)\n",
                           dev_name(&pdev->dev), (u32)mem_res->start, (u32)mem_res->end);
                    isp_printf(2, "The parameter is invalid!\n", "tx_isp_subdev_init");
                    ret = 0xfffffff0;
                    goto cleanup_irq;
                }

                pr_warn("tx_isp_subdev_init: isp-m0 mem_region busy for 0x%08x-0x%08x, continuing with shared ioremap\n",
                        (u32)mem_res->start, (u32)mem_res->end);
            }

            /* Binary Ninja: private_ioremap($a0_19, $v0_22[1] + 1 - $a0_19) */
            /* SAFE: Use struct member access for register mapping */
            regs = ioremap(mem_res->start, resource_size(mem_res));
            sd->base = regs;
            if (!regs) {
                /* Binary Ninja: isp_printf(2, "vic_done_gpio%d", "tx_isp_subdev_init") */
                isp_printf(2, "vic_done_gpio%d", "tx_isp_subdev_init");
                ret = 0xfffffffa;
                goto cleanup_mem;
            }
        }

        /* Binary Ninja: Clock initialization based on platform data */
        /* Binary Ninja: uint32_t $v0_5 = zx.d(*$s1_1) */
        /* CRITICAL FIX: Only check interface_type for devices that have tx_isp_subdev_platform_data */
        /* FS device has custom fs_platform_data, so skip this check for it */
        dev_name_check = dev_name(&pdev->dev);
        if (strcmp(dev_name_check, "isp-fs") != 0) {
            /* Only process interface_type for non-FS devices */
            if (pdata->interface_type == 1 || pdata->interface_type == 2) {
                /* Binary Ninja: *(arg2 + 0xc0) = zx.d($s1_1[4]) */
                /* SAFE: Use struct member access for clock count */
                sd->clk_num = pdata->clk_num;

                /* Binary Ninja: Call isp_subdev_init_clks to initialize clocks */
                ret = isp_subdev_init_clks(sd, pdata->clk_num);
                if (ret != 0) {
                    pr_err("*** tx_isp_subdev_init: Clock initialization failed: %d ***\n", ret);
                    goto cleanup_regs;
                }
                pr_info("*** tx_isp_subdev_init: Clock initialization complete ***\n");

                ret = tx_isp_subdev_init_pads(sd, pdata);
                if (ret != 0) {
                    pr_err("*** tx_isp_subdev_init: Pad initialization failed: %d ***\n", ret);
                    isp_subdev_release_clks(sd);
                    goto cleanup_regs;
                }
            } else {
                /* Binary Ninja: isp_printf(0, tiziano_wdr_params_refresh, result_4) */
                isp_printf(0, "tiziano_wdr_params_refresh", ret);
                return 0;
            }
        } else {
            pr_info("*** tx_isp_subdev_init: FS device - skipping interface_type check ***\n");
        }
    }

    /* Binary Ninja: return 0 */
    return 0;

cleanup_regs:
    if (sd->base) {
        iounmap(sd->base);
        sd->base = NULL;
    }

cleanup_mem:
    if (sd->res) {
        release_mem_region(sd->res->start, resource_size(sd->res));
        sd->res = NULL;
    }

cleanup_irq:
    /* Clock/pad failures used to return straight out of here, leaving the
     * IRQ installed after the module was gone.  Free it with the dev_id it
     * was requested with (irq_dst), not &sd->irqdev: free_irq() with the wrong
     * dev_id only WARNs and frees nothing. */
    if (irq_owner && irq_owner->irq > 0)
        tx_isp_free_irq(irq_owner);
    sd->irqdev.irq = 0;
    tx_isp_subdev_unpublish(sd);
    tx_isp_module_deinit(sd);
    return ret;
}
EXPORT_SYMBOL(tx_isp_subdev_init);

/* Subdevice deinitialization */
void tx_isp_sensor_subdev_deinit(struct tx_isp_subdev *sd);

void tx_isp_subdev_deinit(struct tx_isp_subdev *sd)
{
    struct tx_isp_subdev_pad *inpads;
    struct tx_isp_subdev_pad *outpads;

    if (!sd)
        return;

    /* OEM tx_isp_subdev_deinit (0xfc68) starts with isp_subdev_release_clks:
     * the array isp_subdev_init_clks() allocated and its clk_get() handles
     * (each a kzalloc on the vendor kernel) leaked for isp-m0 and isp-w01
     * on every unload. */
    isp_subdev_release_clks(sd);

    /* A sensor going away must not stay attached to the ISP. */
    tx_isp_sensor_subdev_deinit(sd);

    /* tx_isp_subdev_init_pads() stores the kzalloc()ed pad arrays only in
     * the OEM raw slots +0xcc (in) / +0xd0 (out).  The named members are the
     * same two words with the roles swapped (sd->outpads is +0xcc,
     * sd->inpads is +0xd0), so the old "raw, else named" fallback picked up
     * the *other* slot whenever a subdev has only one pad direction (VIN:
     * one input, CSI: one output) and kfree()d that array twice.  On SLUB
     * the double free loops the freelist and a later unrelated kmalloc()
     * oopses (rmmod: __kmalloc BadVA 0x40 in a usermodehelper).  Free each
     * raw slot exactly once. */
    inpads = tx_isp_subdev_raw_inpads_get(sd);
    outpads = tx_isp_subdev_raw_outpads_get(sd);
    tx_isp_subdev_raw_inpads_set(sd, NULL);
    tx_isp_subdev_raw_outpads_set(sd, NULL);

    if (inpads || outpads)
        pr_info("tx_isp_subdev_deinit: %s: kfree inpads=%p outpads=%p\n",
                sd->module.name ? sd->module.name : "?", inpads, outpads);
    kfree(inpads);
    if (outpads != inpads)
        kfree(outpads);

    sd->num_inpads = 0;
    sd->num_outpads = 0;
    tx_isp_subdev_raw_num_inpads_set(sd, 0);
    tx_isp_subdev_raw_num_outpads_set(sd, 0);

    /* OEM tx_isp_subdev_deinit() releases the region tx_isp_subdev_init()
     * requested.  Without this a reload fails in tx_isp_subdev_init() with
     * "request_mem_region failed" for isp-w01/isp-w02/isp-fs.  The register
     * mappings are not dropped here: on the VIC and CSI the +0xb8 base is
     * rebound to mappings owned by the wrapper objects, which tx_isp_exit()
     * releases (on MIPS32 these low-physical ioremaps are KSEG1 aliases). */
    if (sd->res) {
        pr_info("tx_isp_subdev_deinit: %s: release_mem_region %08x-%08x\n",
                sd->module.name ? sd->module.name : "?",
                (u32)sd->res->start, (u32)sd->res->end);
        release_mem_region(sd->res->start, resource_size(sd->res));
        sd->res = NULL;
    }
}
EXPORT_SYMBOL(tx_isp_subdev_deinit);


/* Auto-linking function to connect subdevices to global ISP device */
#line 1334
EXPORT_SYMBOL(tx_isp_subdev_auto_link);

/**
 * tx_isp_reg_set - EXACT Binary Ninja MCP implementation
 * Address: 0x1f580
 * Sets register bits in a specific range for a subdevice
 */
#line 1366
EXPORT_SYMBOL(tx_isp_reg_set);

/* tx_isp_module_notify_handler - Handle module notification events */
int tx_isp_module_notify_handler(struct tx_isp_module *module, unsigned int cmd, void *arg)
{
    if (!module) {
        pr_err("tx_isp_module_notify_handler: Invalid module\n");
        return -EINVAL;
    }

    return tx_isp_notify(module, cmd, arg);
}

/* Forward declarations for probe functions */
extern int tx_isp_vic_probe(struct platform_device *pdev);
extern int tx_isp_vic_remove(struct platform_device *pdev);

/* Platform driver structures */
static struct platform_driver tx_isp_csi_driver = {
    .probe = tx_isp_csi_probe,
    .remove = tx_isp_csi_remove,
    .driver = {
        .name = "isp-w01",  /* Match platform device name */
        .owner = THIS_MODULE,
    },
};

static struct platform_driver tx_isp_vin_driver = {
    .probe = tx_isp_vin_probe,
    .remove = tx_isp_vin_remove,
    .driver = {
        .name = "isp-w00",  /* Match platform device name */
        .owner = THIS_MODULE,
    },
};

static struct platform_driver tx_isp_core_driver = {
    .probe = tx_isp_core_probe,
    .remove = tx_isp_core_remove,
    .driver = {
        .name = "isp-m0",  /* Match platform device name */
        .owner = THIS_MODULE,
    },
};

static struct platform_driver tx_isp_vic_driver = {
    .probe = tx_isp_vic_probe,
    .remove = tx_isp_vic_remove,
    .driver = {
        .name = "isp-w02",
        .owner = THIS_MODULE,
    },
};

/* Platform driver initialization functions - MISSING from original implementation */
int __init tx_isp_subdev_platform_init(void)
{
    int ret;

    extern struct platform_driver tx_isp_fs_platform_driver;
    pr_info("*** TX ISP SUBDEV PLATFORM DRIVERS REGISTRATION ***\n");

    /* Register CSI platform driver */
    ret = platform_driver_register(&tx_isp_csi_driver);
    if (ret) {
        pr_err("Failed to register CSI platform driver: %d\n", ret);
        return ret;
    }

    /* Register VIC platform driver BEFORE Core ISP - CRITICAL for initialization order */
    ret = platform_driver_register(&tx_isp_vic_driver);
    if (ret) {
        pr_err("Failed to register VIC platform driver: %d\n", ret);
        goto err_unregister_csi;
    }

    /* Register VIN platform driver */
    ret = platform_driver_register(&tx_isp_vin_driver);
    if (ret) {
        pr_err("Failed to register VIN platform driver: %d\n", ret);
        goto err_unregister_vic;
    }

    /* Register FS platform driver - CRITICAL for /proc/jz/isp/isp-fs entry */
    ret = platform_driver_register(&tx_isp_fs_platform_driver);
    if (ret) {
        pr_err("Failed to register FS platform driver: %d\n", ret);
        goto err_unregister_vin;
    }

    /* Register CORE platform driver AFTER VIC - CRITICAL for initialization order */
    ret = platform_driver_register(&tx_isp_core_driver);
    if (ret) {
        pr_err("Failed to register CORE platform driver: %d\n", ret);
        goto err_unregister_fs;
    }

    pr_info("All ISP subdev platform drivers registered successfully\n");
    return 0;

err_unregister_fs:
    extern struct platform_driver tx_isp_fs_platform_driver;
    platform_driver_unregister(&tx_isp_fs_platform_driver);
err_unregister_vin:
    platform_driver_unregister(&tx_isp_vin_driver);
err_unregister_vic:
    platform_driver_unregister(&tx_isp_vic_driver);
err_unregister_csi:
    platform_driver_unregister(&tx_isp_csi_driver);
    return ret;
}

void tx_isp_subdev_platform_exit(void)	/* also the error path of tx_isp_init */
{
    extern struct platform_driver tx_isp_fs_platform_driver;
    pr_info("*** TX ISP SUBDEV PLATFORM DRIVERS UNREGISTRATION ***\n");

    /* Unregister all platform drivers in reverse order */
    platform_driver_unregister(&tx_isp_core_driver);
    platform_driver_unregister(&tx_isp_fs_platform_driver);
    platform_driver_unregister(&tx_isp_vin_driver);
    platform_driver_unregister(&tx_isp_vic_driver);
    platform_driver_unregister(&tx_isp_csi_driver);

    pr_info("All ISP subdev platform drivers unregistered\n");
}


/* Export symbols for main module to call these functions */
EXPORT_SYMBOL(tx_isp_subdev_platform_init);
EXPORT_SYMBOL(tx_isp_subdev_platform_exit);

/* Pin the typed T31 link record to the common 32-bit recovered layout. */
TX_ISP_ABI_ASSERT(t31_link_source,
    __builtin_offsetof(struct tx_isp_subdev_link, source) ==
    TX_ISP_ABI_LINK_SOURCE_OFFSET);
TX_ISP_ABI_ASSERT(t31_link_sink,
    __builtin_offsetof(struct tx_isp_subdev_link, sink) ==
    TX_ISP_ABI_LINK_SINK_OFFSET);
TX_ISP_ABI_ASSERT(t31_link_reverse,
    __builtin_offsetof(struct tx_isp_subdev_link, reverse) ==
    TX_ISP_ABI_LINK_REVERSE_OFFSET);
TX_ISP_ABI_ASSERT(t31_link_flag,
    __builtin_offsetof(struct tx_isp_subdev_link, flag) ==
    TX_ISP_ABI_LINK_FLAG_OFFSET);
TX_ISP_ABI_ASSERT(t31_link_state,
    __builtin_offsetof(struct tx_isp_subdev_link, state) ==
    TX_ISP_ABI_LINK_STATE_OFFSET);
TX_ISP_ABI_ASSERT(t31_link_size,
    sizeof(struct tx_isp_subdev_link) == TX_ISP_ABI_LINK_SIZE);
