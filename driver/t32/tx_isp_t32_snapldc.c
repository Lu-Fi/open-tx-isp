// SPDX-License-Identifier: GPL-2.0
/*
 * T32 / T33 RAW snapshot, online LDC requests and the offline LDC device
 * (openimp #491).  Behaviour of the vendor modules (T32 2.2.0 tx-isp-t32.ko,
 * T33 2.0.2.1 tx-isp-t33.ko; Ghidra decompilations, no code copied):
 *
 * /dev/tx-isp 0xc004548f {vinum, flag} (IMP_FrameSource_SnapRaw_Start / _End):
 *   ispcore event 0x100000b.  flag != 1: every streaming MSCA channel stops
 *   its output (tisp_msca_*_api_chx_stream_off); flag 1: the address FIFOs
 *   are cleared, every buffer the channel holds goes back to the MSCA and the
 *   channel starts again.  Copy failure -ENOMEM, else 0.
 *
 * /dev/tx-isp 0xc004548e {vinum, count, type, mode, frame size, paddr}:
 *   T33 (tisp_func_wdma_save_file(vinum, 0x10, paddr)): the raw WDMA is set
 *   to format 0x10 (0x20054 = 0x10010, line stride 2 x width in both halves
 *   of 0x20060), the next frame end of the sensor (interrupt bit 32,
 *   tisp_ipc_fra_down_interrupt) writes paddr to 0x20058, the WDMA frame done
 *   (bit 68, tisp_wdma_fra_down_interrupt) completes; the request waits up
 *   to 2000 jiffies and always returns 0 (the vendor prints "snap 1 frame
 *   success" either way).
 *   T32 (VIC event 0x100000a, tx_isp_vic_snap_raw): the request is kept in
 *   the VIC state; each frame start of the sensor's VIC programs the VIC's
 *   MDMA (lib_tisp_vic_set_par / lib_tisp_vic_dma_start: size +0x304,
 *   strides +0x310 / +0x314, address +0x320 / +0x340, control +0x300) for
 *   the next frame of count, at most 4 ahead of the done ones; each MDMA
 *   done (second status bit 0, RAW mode 0) counts, the last completes.  Wait
 *   up to 1000 jiffies: 0, or -1 on timeout or signal.  RAW type 1 is
 *   refused by the vendor's lib_tisp_vic_set_par ("format is not
 *   supported", MDMA not enabled), so it ends in the timeout as there.
 *
 * Online LDC (IMP_ISP_AddSensor of the vendor libimp):
 *   0xc00454b9 (T33 only, tx_isp_ldc_online_probe; the T32 module answers
 *   0): 48-byte block {vinum, func, block size, ..}; for func 2 (HLDC) or 4
 *   (LDC) the LUT memory, ((w + b - 1) / b + 3 & ~1) * ((h + b - 1) / b + 1)
 *   * 4 + word 8 bytes, word 9 = size, word 10 = its physical address and,
 *   unless the top half of word 6 is 1, a second one in word 11 (16 slots;
 *   full: -ENOMEM).  Returns the sensor-size event result (0).
 *   0xc00454ba (core command 0x5000006, tx_ldc_online_init): T33 48-byte
 *   block -> the online LDC attribute of vinum (tisp_online_ldc_set_attr);
 *   T32 24-byte block.  0xc00454bb (T33, 0x5000008, tx_ldc_get_online_param):
 *   88-byte block, word 1 = LDC parameters of the IQ bin present (the 80
 *   bytes from word 2).  With LDC mode 1 (offline, 0xc00454b8) the LDC
 *   answers both with 0 and does nothing (vendor).
 *   The vendor applies it only when the ISP was initialised with LDC on
 *   (LDC mode 0 set before S_INPUT): T33 below (#491), T32 after ldc_rd
 *   (#751: tisp_online_ldc_set_attr, LDC part of the IPC memory, the LDC
 *   block and WDMA / RDMA at SET_ISP_IPC_MEM).
 *
 * /dev/offline_ldc (misc, tx_isp_ldc_probe): open enables the LDC interrupt
 *   (Linux IRQ "isp-m1", INTC 38), release disables it, wakes a waiter and
 *   frees the LUT memory.
 *   T33 ioctls: 0 = LUT memory {.., pa out, size, flags bit 2: allocate},
 *   1 = free it (12 slots), 2 = run one job: 40-byte task -> the LDC block
 *   at ISP 0x27000 (tisp_offline_ldc_set_attr: type 0 LDC with the LUT, 2
 *   rotation; sizes, planes, strides, LUT, block size), start, wait up to
 *   1000 jiffies for the done interrupt (0x27080 bit 0).  Every command
 *   returns 0 (vendor; failures only print).
 *   T32 ioctl 2 only: 28-byte task whose word 6 points at the 1096-byte
 *   parameter block, the T30-style LDC engine at 0x13040000
 *   (tx_isp_t32_ldcattr.h, status 0x68 / ack 0x6c).
 */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/uaccess.h>
#include <linux/slab.h>
#include <linux/io.h>
#include <linux/interrupt.h>
#include <linux/completion.h>
#include <linux/delay.h>
#include <linux/mutex.h>
#include <linux/seq_file.h>
#include <linux/version.h>
#include <asm/io.h>
#include "tx_isp_t32.h"
#include "tx_isp_t32_abi.h"
#include "tx_isp_t32_regs.h"
#include "tx_isp_t32_soc.h"
#ifdef TX_ISP_T33
#include "tx_isp_t33_ldc.h"
#include "tx_isp_t33_ldcintp.h"
#endif

#if LINUX_VERSION_CODE < KERNEL_VERSION(3, 13, 0)
#define reinit_completion(c)	INIT_COMPLETION(*(c))	/* T33 kernel 3.10 */
#endif

#define T32_LDC_VIS	4	/* inputs (vinum) with an online LDC record */

static int ldc_irq = 8 + T32_IRQ_ISP_M1;
module_param(ldc_irq, int, 0444);
MODULE_PARM_DESC(ldc_irq, "Linux IRQ of the LDC (isp-m1, INTC 38)");

/* ------------------------------------------------------------------ */
/* RAW snapshot                                                       */

static DEFINE_MUTEX(snap_lock);
static struct completion snap_done;
/* the 6 word raw snapshot request of IMP_FrameSource_SnapRaw_Start: vinum, count, type, mode, frame size, paddr */
struct t32_snap_req {
	u32 vinum;
	u32 count;
	u32 type;
	u32 mode;
	u32 frame_size;
	u32 paddr;
};

static struct {
	struct t32_snap_req req;
	int armed;		/* T33: WDMA done completes; T32: capture on */
	int busy;		/* T32: the MDMA has a frame to write */
	int wdma_vinum;		/* T33: frame end that writes the address, -1 none */
	u32 x, n;		/* T32: frames programmed / done */
	u32 stride;		/* T32: lib_tisp_vic_set_par's stride (kept across calls) */
	u32 snaps, done, timeouts;
} snap = { .wdma_vinum = -1 };

#ifdef TX_ISP_T33
static int ldc_init_on;		/* online LDC at ISP init (below) */
#define T33_WDMA_CFG		0x20054
#define T33_WDMA_ADDR		0x20058
#define T33_WDMA_ADDR2		0x2005c
#define T33_WDMA_STRIDE		0x20060
#define T33_SNAP_FMT		0x10	/* tisp_func_wdma_save_file's format: 16 bits a sample */

/* ISP interrupt: frame end of the sensor (bit 32) and WDMA frame done (bit 68) */
void t32_snap_isp_irq(u32 sta2, u32 sta3)
{
	if ((sta2 & 1) && snap.wdma_vinum == 0) {	/* (vinum + 1) % 1 sensor */
		t32_hw_wr(T33_WDMA_ADDR, snap.req.paddr);
		snap.wdma_vinum = -1;
	}
	if ((sta3 & 0x10) && snap.armed) {
		snap.armed = 0;
		snap.done++;
		complete(&snap_done);
	}
}

static long t32_snap_raw(const u32 *req)
{
	u32 w, h;

	if (t32_core_sensor_size(&w, &h))
		w = h = 0;
	isp_printf(1, "snap_param.vimum = %d, snap_param.paddr = 0x%08x\n", req[0], req[5]);
	isp_printf(1, "[ISP][%s, %d]:  =======  vinum = %d, paddr is 0x%08x \n",
		   "tisp_func_wdma_save_file", 653, req[0], req[5]);
	if (ldc_init_on) {
		/* the WDMA carries the online LDC (0x20054..0x20060): not taken away (vendor would) */
		isp_printf(1, "tx-isp-t33: SnapRaw refused while online LDC is on\n");
		return 0;
	}
	reinit_completion(&snap_done);
	t32_hw_wr(T33_WDMA_CFG, T33_SNAP_FMT | 0x10000);
	t32_hw_wr(T33_WDMA_STRIDE, w << 17 | w << 1);
	memcpy(&snap.req, req, sizeof(snap.req));
	snap.armed = 1;
	snap.wdma_vinum = req[0] & 0xff;
	snap.snaps++;
	if (!wait_for_completion_timeout(&snap_done, 2000))
		snap.timeouts++;
	snap.armed = 0;
	snap.wdma_vinum = -1;
	isp_printf(1, "snap 1 frame success !\n");
	return 0;
}
#else
#define T32_VIC_MDMA_CTRL	0x300
#define T32_VIC_MDMA_SIZE	0x304
#define T32_VIC_MDMA_YSTR	0x310
#define T32_VIC_MDMA_UVSTR	0x314
#define T32_VIC_MDMA_ADDR	0x320
#define T32_VIC_MDMA_ADDR2	0x340
#define T32_VIC_DMA_MODE	0x1ac
#define T32_VIC_SLOT_REG	0x20c

/* lib_tisp_vic_set_par (memory mode 3: the given address) + lib_tisp_vic_dma_start, one buffer */
static void t32_snap_mdma(u32 vic, u32 type, u32 addr)
{
	u32 w, h, base = T32_VIC_BASE(vic);

	if (t32_core_sensor_size(&w, &h))
		return;
	if (type == 1)
		isp_printf(1, "[%s, %d]: The format is not supported \n", "lib_tisp_vic_set_par", 666);
	else
		snap.stride = ((type == 0 ? w : type == 2 ? w * 3 / 2 : w * 2) + 7) & ~7U;
	t32_hw_wr(base + T32_VIC_DMA_MODE, 0x4440);	/* no WDR */
	t32_hw_wr(base + T32_VIC_MDMA_SIZE, w << 16 | h);
	t32_hw_wr(base + T32_VIC_MDMA_YSTR, snap.stride);
	t32_hw_wr(base + T32_VIC_MDMA_UVSTR, snap.stride);
	t32_hw_wr(base + T32_VIC_MDMA_ADDR, addr);
	t32_hw_wr(base + T32_VIC_MDMA_ADDR2, addr);
	if (type == 1)
		return;
	snap.busy = 1;
	t32_hw_wr(base + T32_VIC_MDMA_CTRL, type == 0 ? 0x80010001 : type == 2 ? 0x80010008 : 0x80010000);
}

/* VIC interrupt of VIC ch: sta bit 4 = frame start, sta2 bit 0 = MDMA done */
void t32_snap_vic_irq(u32 ch, u32 sta, u32 sta2)
{
	if (sta2 & 1)
		snap.busy = 0;		/* before a frame start in the same interrupt */
	if (!snap.armed)
		return;
	if (sta & 0x10) {
		/* isp_vic_set_dma_enable(vic, slot): the slot is ch + 2 when the VIC's slot bits are set */
		u32 slot = ch + ((t32_hw_rd(T32_VIC_BASE(ch) + T32_VIC_SLOT_REG) & 7) ? 2 : 0);

		if (slot == snap.req.vinum && snap.x < snap.req.count && snap.x - snap.n < 4) {
			t32_snap_mdma(ch, snap.req.type & 0xff, snap.x * snap.req.frame_size + snap.req.paddr);
			snap.x++;
		}
	}
	if ((sta2 & 1) && snap.req.mode == 0) {
		if (++snap.n == snap.req.count) {
			snap.armed = 0;
			snap.x = 0;
			snap.done++;
			complete(&snap_done);
		}
	}
}

static long t32_snap_raw(const u32 *req)
{
	long r;
	int i;

	isp_printf(1, "Driver vinum = %d, raw_type = %d, wdr_rawmode = %d, paddr = 0x%08x, snap_cnt = %d, frame_size = %d\n",
		   req[0], req[2], req[3], req[5], req[1], req[4]);
	snap.armed = 0;
	snap.x = 0;
	snap.n = 0;
	memcpy(&snap.req, req, sizeof(snap.req));
	reinit_completion(&snap_done);
	snap.snaps++;
	snap.armed = 1;
	r = wait_for_completion_interruptible_timeout(&snap_done, 1000);
	if (r == 0) {
		isp_printf(1, "Wait for completion timeout after %d ms\n", 10000);
		snap.timeouts++;
		r = -1;
	} else if (r < 0) {
		isp_printf(1, "Wait interrupted by signal\n");
		r = -1;
	} else {
		isp_printf(1, "snap %d raw successed! \n", req[1]);
		r = 0;
	}
	snap.armed = 0;
	/*
	 * Beyond vendor (openimp #2184): after a signal or a timeout the VIC still writes the frame it was given.  The
	 * caller may free its buffer when this returns, so wait for that frame (at most 200 ms, a stopped sensor).
	 */
	for (i = 0; i < 20 && ACCESS_ONCE(snap.busy); i++)
		msleep(10);
	return r;
}
#endif

long t32_snap_ioctl(unsigned int cmd, unsigned long arg)
{
	u32 b[6];
	long r;

	if (cmd == T32_IOC_SNAP_CTL) {
		if (copy_from_user(b, (void __user *)arg, 8)) {
			isp_printf(2, "Failed to copy from user\n");
			return -ENOMEM;
		}
		t32_fs_snap_pause(b[1] == 1);
		return 0;
	}
	if (copy_from_user(b, (void __user *)arg, sizeof(b))) {
		isp_printf(2, "Failed to copy from user\n");
		return -ENOMEM;
	}
	mutex_lock(&snap_lock);
	r = t32_snap_raw(b);
	mutex_unlock(&snap_lock);
	return r;
}

/* ------------------------------------------------------------------ */
/* online LDC                                                         */

/* tisp_online_ldc_set_attr's per-input record (stLDCAttr, 48 bytes) */
static struct t32_ldc_on {
	u32 valid;
	u32 w0, size, out_size, block, stride, type, angle, lut;
} ldc_on[T32_LDC_VIS];
static u32 ldc_probes, ldc_inits;

#ifdef TX_ISP_T33
/*
 * Online LDC at ISP init (Fable analysis audit/issue491/fable/REPORT.md): LDC mode 0 (0xc00454b8,
 * ldc_core_ops_ioctl 0x5000005: ldc +0x230 = 1) is sticky; S_INPUT latches it as the init flag
 * (0x5000007 -> stIspInitPar +0x2c; nothing while the mode is offline).  With the flag
 * 0xc00454ba sets the attribute (tisp_online_ldc_set_attr), the IPC memory grows by the LDC
 * part, SET_ISP_IPC_MEM programs the LDC / WDMA / RDMA addresses, list 25 runs at stream-on.
 */
static int ldc_online_mode, ldc_init_on, ldc_info, ldc_attr_ok, ldc_hldc, ldc_top_refresh;
static struct t33_ldc_attr ldc_attr;

void t32_ldc_mode_set(u32 mode)
{
	if (mode == 0)
		ldc_online_mode = 1;
}

void t32_ldc_input_latch(u32 mode)
{
	ldc_init_on = ldc_online_mode && mode != 1;
}

/* #926: SDK 2.1.0 tx_isp_ldc_online_reset (tx_isp_release, last close): LDC mode and online flag cleared */
void t32_ldc_online_reset(void)
{
	ldc_online_mode = 0;
	ldc_init_on = 0;
}

/* GET_ISP_IPC_MEM_INFO: the LDC part (lib_tisp_get_isp_ipc_memory_space, single sensor) */
u32 t32_ldc_ipc_size(u32 w, u32 h)
{
	u32 area;

	if (!ldc_init_on || !ldc_info || !ldc_attr_ok)
		return 0;
	return t33_ldc_mem_size(&ldc_attr, w, h, &area);
}

/* SET_ISP_IPC_MEM_INFO: lib_tisp_set_isp_ipc_memory_space + the LDC DMA set-up */
void t32_ldc_ipc_set(u32 pa, u32 w, u32 h)
{
	struct t32_front_write o[T33_LDC_IPC_WRITES];
	unsigned int i, n;

	if (!ldc_init_on || !ldc_info || !ldc_attr_ok || !pa)
		return;
	n = t33_ldc_ipc_writes(&ldc_attr, pa, w, h, o);
	for (i = 0; i < n; i++)
		t32_hw_wr(o[i].reg, o[i].val);
}

/* stream-on: list 25 (tisp_ldc_t33_init / tisp_ldc_cfg_load); 0 when online LDC is off */
unsigned int t32_ldc_stream_list(struct t32_front_write *w)
{
	if (!ldc_init_on || !ldc_attr_ok)
		return 0;
	return t33_ldc_list(&ldc_attr, w);
}

/* top list word 0x40 bit 23 (LDC bypass): cleared for HLDC (tisp_top_ldc_bypass_refresh) */
int t32_ldc_top_hldc(void)
{
	return ldc_init_on && ldc_hldc;
}

/* tispTopRefresh: the top list once more at the first frame of an LDC stream */
int t32_ldc_top_refresh(void)
{
	int r = ldc_top_refresh;

	ldc_top_refresh = 0;
	return r;
}

void t32_ldc_stream_on(void)
{
	ldc_top_refresh = ldc_init_on;
}
#endif

void t32_ldc_probe_count(void)
{
	ldc_probes++;
}

#ifdef TX_ISP_T33
/* tx_ldc_online_init: the API block to the online attribute (vendor fields; not applied, see above) */
static void t32_ldc_online_init(const u32 *u)
{
	u32 vin = u[0] & 0xff, func = u[1];
	struct t32_ldc_on *a;

	if (vin >= T32_LDC_VIS)
		return;
	a = &ldc_on[vin];
	a->w0 = 0;
	a->size = u[5];			/* w | h << 16 */
	if (func == 1) {
		a->type = 2;
		a->angle = u[4];
	} else if (func == 2 || func == 4) {
		a->type = func == 2 ? 1 : 0;
		a->block = u[2];
		a->lut = u[7] + u[8];
	}
	a->out_size = a->size;
	if (a->type == 2 && (a->angle & ~2U) == 1)
		a->out_size = (a->size & 0xffff) << 16 | a->size >> 16;
	if (a->type != 2 && a->block)
		a->stride = (((a->size & 0xffff) + a->block - 1) / a->block * 4 + 0xb) & ~7U;
	a->valid = 1;
}

long t32_ldc_online_ioctl(unsigned int cmd, unsigned long arg, u32 ldc_mode)
{
	u32 b[22];

	if (ldc_mode == 1)
		return 0;
	if (cmd == T32_IOC_LDC_ONLINE_INIT) {
		if (copy_from_user(b, (void __user *)arg, 48)) {
			isp_printf(2, "[ %s:%d ] copy from user error\n", "tx_ldc_online_init", 56);
			isp_printf(2, "[ %s:%d ] Failed to ioctl!\n", "ldc_core_ops_ioctl", 207);
			return -EFAULT;
		}
		t32_ldc_online_init(b);
		ldc_inits++;
		if (ldc_init_on && !t33_ldc_attr_from_block(b, &ldc_attr)) {
			/* tisp_online_ldc_set_attr: the direct writes of tisp_ldc_cfg_load */
			ldc_attr_ok = 1;
			ldc_hldc = ldc_attr.type == 1;
			if (!ldc_hldc) {
				ldc_info = 1;
				t32_hw_wr(0x27090, 1);
			}
			t32_hw_wr(0x27088, 0);
			t32_hw_wr(0x27084, 0xffffffff);
			t32_hw_wr(0x27030, 1);
		}
		return 0;
	}
	/* T32_IOC_LDC_ONLINE_PAR: lib_tisp_ldc_get_par, the LDC parameters of the IQ bin's append data (APPEND_LDC) */
	if (copy_from_user(b, (void __user *)arg, 88)) {
		isp_printf(2, "[ %s:%d ] copy from user error\n", "tx_ldc_get_online_param", 111);
		isp_printf(2, "[ %s:%d ] Failed to ioctl!\n", "ldc_core_ops_ioctl", 207);
		return -EFAULT;
	}
	b[1] = !t33_bin_ldc_par(b[0], (u8 *)&b[2]);
	if (copy_to_user((void __user *)arg, b, 88)) {
		isp_printf(2, "[ %s:%d ] copy from user error\n", "tx_ldc_get_online_param", 125);
		isp_printf(2, "[ %s:%d ] Failed to ioctl!\n", "ldc_core_ops_ioctl", 207);
		return -EFAULT;
	}
	return 0;
}
#endif

/* ------------------------------------------------------------------ */
/* /dev/offline_ldc                                                   */

#ifdef TX_ISP_T33
#define LDC_REG(o)		(0x27000 + (o))
#define LDC_SLOTS		12
static void *ldc_lut[LDC_SLOTS];
#else
#define T32_LDC_PHYS		0x13040000U
#define T32_LDC_PARAM		1096
static void __iomem *ldc_base;
static u8 *ldc_param;		/* the offline state: 20 header bytes + the parameter block */
#endif
static struct completion ldc_done;
static DEFINE_MUTEX(ldc_lock);
static int ldc_irq_on, ldc_irq_ok;
static unsigned int ldc_users;		/* openers of /dev/offline_ldc, under ldc_lock */
static u32 ldc_jobs, ldc_job_timeouts, ldc_irqs, ldc_errors;
#ifndef TX_ISP_T33
#include "tx_isp_t32_ldcguard.h"
static u32 ldc_consec_timeouts;	/* #978 c: reset by a completed job and by open */
#endif

static inline void ldc_wr(u32 off, u32 v)
{
#ifdef TX_ISP_T33
	t32_hw_wr(LDC_REG(off), v);
#else
	writel(v, ldc_base + off);
#endif
}

static inline u32 ldc_rd(u32 off)
{
#ifdef TX_ISP_T33
	return t32_hw_rd(LDC_REG(off));
#else
	return readl(ldc_base + off);
#endif
}

#ifndef TX_ISP_T33
/*
 * T32 online LDC at ISP init (openimp #751), vendor tx-isp-t32.ko 2.2.0 (Ghidra t32 addresses):
 * - 0xc00454b8 mode 0 (ldc_core_ops_ioctl 0x2015c, cmd 0x5000005): ldc +0x1a4 = 1, never cleared.
 * - S_INPUT: ispcore_core_ops_init asks 0x5000007 (0xba364..0xba390) and stores the flag in
 *   stIspInitPar +0x28; lib_tisp_init -> tisp_ldc_init 0xb3d84 allocates the context (3240 B) with
 *   the sensor size when the flag is 1.
 * - 0xc00454ba (0x5000006): the 24-byte block {id, -, u16 enable | u16 mode2 << 16, -, -, user
 *   pointer of the 1076-byte parameter block} -> tisp_online_ldc_set_attr 0xb44dc.
 * - GET_ISP_IPC_MEM (0x1a07c: the kernel flag from 0x5000007 in the request's byte 2) ->
 *   lib_tisp_get_isp_ipc_memory_space 0x38034: + lib_tisp_ldc_get_mem_size 0xb3a30
 *   = 2 * (((W*H+7)&~7) + ((W*H/2+7)&~7)).
 * - SET_ISP_IPC_MEM -> lib_tisp_set_isp_ipc_memory_space 0x381b0: buf0 = pa, buf1 = pa + Y bytes;
 *   with the flag the tisp_ldc_load_reg_cfg body (tuning words / tables of tparamsP + 0xe800 =
 *   IQ bin section 23 + 4, tisp_ldc_reg_cfg, tisp_ldc_mem_cfg, LDC 8 = 1, 0x70 = 0, 4 = 1) and
 *   tisp_ldc_dma_cfg -> tisp_func_ldc_dma_cfg 0x9fe10 (WDMA 0x20054.., RDMA 0x21048..,
 *   ISP 0x20 |= 1 << 31).
 * - lib_tisp_deinit -> tisp_ldc_deinit: LDC 0x70 = ~0, context freed.
 * Not done (as the vendor for one sensor): tisp_ldc_reg_reflash runs only with two sensors.
 * The top IPC words of tisp_top_ipc_set_mem_cfg are not part of this (separate issue).
 * Better than vendor: 0xc00454ba without a context (LDC never set online) answers 0 instead of
 * the vendor's NULL store at +0xc9c.
 */
#include "tx_isp_t32_iq.h"
/* the host-checked headers name ops members get_fs / set_fs / copy_from_user: keep the kernel macros out */
#pragma push_macro("get_fs")
#pragma push_macro("set_fs")
#undef get_fs
#undef set_fs
#include "tx_isp_t32_dma.h"
#pragma pop_macro("set_fs")
#pragma pop_macro("get_fs")
#pragma push_macro("copy_from_user")
#undef copy_from_user
#include "tx_isp_t32_ldcattr.h"
#pragma pop_macro("copy_from_user")

#define T32_LDC_IQ_SEC		23		/* stParSel +0x5c -> tparamsP + 0xe7fc, 0x434 bytes */
#define T32_LDC_TUN_BASE	0xe7fcU
#define T32_LDC_MAX_WRITES	(10 + 2 * T32_LDC_TAB_N + 4 + 3)

static int t32_ldc_sticky;			/* ldc +0x1a4 */
static u32 t32_ldc_ipc_set_n, t32_ldc_dma_n;
static u8 t32_ldc_tun[T32_LDC_PARAM_BYTES];	/* tparamsP + 0xe7fc .. 0xec2f */
static struct t32_front_write t32_ldc_w[T32_LDC_MAX_WRITES];

static void *t32_ldc_kmalloc(u32 size, u32 flags)
{
	(void)flags;
	return kzalloc(size, GFP_KERNEL);
}

static void t32_ldc_kfree(void *p)
{
	kfree(p);
}

static u32 t32_ldc_dma_wr(u32 reg, u32 val)
{
	t32_hw_wr(reg, val);
	return 0;
}

static const struct t32_dma_ops t32_ldc_dma_ops = { .reg_write = t32_ldc_dma_wr, .reg_read = t32_hw_rd };
static struct t32_ldc_dev t32_ldc;

/* tisp_func_ldc_dma_cfg: the header calls it inside tisp_ldc_load_reg_cfg, before the queued LDC block
 * writes are flushed; kept here and run after them, the vendor order (LDC block, then WDMA / RDMA) */
static struct { int pending; u32 w0, h0, buf, w; } t32_ldc_dma_req;

static void t32_ldc_dma(u32 w0, u32 h0, u32 buf, u32 w)
{
	t32_ldc_dma_req.pending = 1;
	t32_ldc_dma_req.w0 = w0;
	t32_ldc_dma_req.h0 = h0;
	t32_ldc_dma_req.buf = buf;
	t32_ldc_dma_req.w = w;
}

static void t32_ldc_dma_run(void)
{
	struct t32_dma_dev d = { .ops = &t32_ldc_dma_ops,
				 .ldc0 = (const struct t32_dma_ldc_rec *)&t32_ldc.mem[0] };

	if (!t32_ldc_dma_req.pending)
		return;
	t32_ldc_dma_req.pending = 0;
	t32_func_ldc_dma_cfg(&d, t32_ldc_dma_req.w0, t32_ldc_dma_req.h0, t32_ldc_dma_req.buf, t32_ldc_dma_req.w);
	t32_ldc_dma_n++;
}

static void t32_ldc_dma_stride_cb(u32 w)
{
	struct t32_dma_dev d = { .ops = &t32_ldc_dma_ops,
				 .ldc0 = (const struct t32_dma_ldc_rec *)&t32_ldc.mem[0] };

	t32_func_ldc_dma_stride(&d, w);
}

static const struct t32_ldc_ops t32_ldc_ops = {
	.kmalloc = t32_ldc_kmalloc, .kfree = t32_ldc_kfree, .dma_cfg = t32_ldc_dma,
	.dma_stride = t32_ldc_dma_stride_cb, .reg_read = ldc_rd,
};

static unsigned long t32_ldc_cfu(void *to, const void *from, unsigned long n)
{
	return copy_from_user(to, (const void __user *)from, n);
}

static int t32_ldc_printf(int level, const char *fmt, ...)
{
	va_list ap;
	char buf[96];

	va_start(ap, fmt);
	vsnprintf(buf, sizeof(buf), fmt, ap);
	va_end(ap);
	return isp_printf(level, "%s", buf);
}

#pragma push_macro("copy_from_user")
#undef copy_from_user
static const struct t32_ldcattr_ops t32_ldcattr_k = { .copy_from_user = t32_ldc_cfu, .isp_printf = t32_ldc_printf };
#pragma pop_macro("copy_from_user")

static void t32_ldc_flush(unsigned int n)
{
	unsigned int i;

	for (i = 0; i < n; i++)
		ldc_wr(t32_ldc_w[i].reg, t32_ldc_w[i].val);
}

void t32_ldc_mode_set(u32 mode)
{
	if (mode == 0)
		t32_ldc_sticky = 1;
}

/* #926: SDK 2.1.0 tx_isp_ldc_online_reset (tx_isp_release, last close): LDC mode and online flag cleared */
void t32_ldc_online_reset(void)
{
	t32_ldc_sticky = 0;
}

/* tisp_ldc_deinit (lib_tisp_deinit): LDC interrupts masked, context freed */
static void t32_ldc_deinit_locked(void)
{
	unsigned int n = 0;

	t32_ldc_deinit(&t32_ldc, 0, t32_ldc_w, &n);
	if (ldc_base)
		t32_ldc_flush(n);
	t32_ldc.chan[0].enable = 0;
}

/* S_INPUT: stIspInitPar +0x28 = the 0x5000007 flag, tisp_ldc_init with the sensor size */
void t32_ldc_input_latch(u32 w, u32 h)
{
	struct t32_ldc_cfg cfg = { .width = w, .height = h, .enable = (u8)t32_ldc_sticky };

	mutex_lock(&ldc_lock);
	t32_ldc.ops = &t32_ldc_ops;
	if (t32_ldc.ctx[0])
		t32_ldc_deinit_locked();	/* a context of an earlier init (the vendor's leaks) */
	t32_ldc.chan[0].enable = cfg.enable;
	if (t32_ldc_init(&t32_ldc, 0, &cfg))
		t32_ldc.chan[0].enable = 0;
	mutex_unlock(&ldc_lock);
}

void t32_ldc_input_off(void)
{
	mutex_lock(&ldc_lock);
	if (t32_ldc.chan[0].enable == 1)
		t32_ldc_deinit_locked();
	mutex_unlock(&ldc_lock);
}

/* GET_ISP_IPC_MEM_INFO: lib_tisp_ldc_get_mem_size when the flag is set (single sensor) */
u32 t32_ldc_ipc_size(u32 w, u32 h)
{
	if (!t32_ldc_sticky)
		return 0;
	return (u32)t32_ldc_get_mem_size(&t32_ldc, w, h);
}

/* SET_ISP_IPC_MEM_INFO: the LDC part of lib_tisp_set_isp_ipc_memory_space */
void t32_ldc_ipc_set(u32 pa, u32 w, u32 h)
{
	const u8 *bin;
	u32 bytes, off, len, n;
	unsigned int cnt = 0;

	(void)w;
	(void)h;
	if (!t32_ldc_sticky || !ldc_base)
		return;
	mutex_lock(&ldc_lock);
	t32_ldc.mem[0].buf[0] = pa;
	t32_ldc.mem[0].buf[1] = pa + t32_ldc.mem[0].y_bytes;
	if (t32_ldc.chan[0].enable == 1 && t32_ldc.ctx[0]) {
		/* tparamsP + 0xe7fc: the bin's section 23 (tisp_bin_data_parse copies 0x434 bytes) */
		memset(t32_ldc_tun, 0, sizeof(t32_ldc_tun));
		if (!t32_core_iq_bin(&bin, &bytes)) {
			off = t32_iq_section(bin, bytes, T32_LDC_IQ_SEC, &len);
			if (off) {
				n = bytes - off < sizeof(t32_ldc_tun) ? bytes - off : sizeof(t32_ldc_tun);
				memcpy(t32_ldc_tun, bin + off, n);
			}
		}
		t32_ldc.tuning[0] = t32_ldc_tun - T32_LDC_TUN_BASE;	/* the header reads +0xe800 .. +0xec2f */
		{
			struct t32_ldc_cfg cfg = { .enable = 1 };

			t32_ldc_load_reg_cfg(&t32_ldc, 0, &cfg, t32_ldc_w, &cnt);
		}
		t32_ldc_flush(cnt);
		t32_ldc_dma_run();
		t32_ldc_ipc_set_n++;
	}
	mutex_unlock(&ldc_lock);
}

/* 0xc00454ba (tx_ldc_online_init -> tisp_online_ldc_set_attr); 0xc00454bb: not served (0) */
long t32_ldc_online_ioctl(unsigned int cmd, unsigned long arg, u32 ldc_mode)
{
	struct t32_ldc_online_set in;
	u32 b[6];
	int r = 0;

	(void)ldc_mode;
	if (cmd != T32_IOC_LDC_ONLINE_INIT)
		return 0;
	if (copy_from_user(b, (void __user *)arg, sizeof(b))) {
		isp_printf(2, "[ %s:%d ] copy from user error\n", "tx_ldc_online_init", 68);
		return -EFAULT;
	}
	ldc_inits++;
	if (b[0] < T32_LDC_VIS) {
		ldc_on[b[0]].w0 = b[0];
		ldc_on[b[0]].size = b[2] & 0xffff;
		ldc_on[b[0]].type = b[2] >> 16;
		ldc_on[b[0]].lut = b[5];
		ldc_on[b[0]].valid = 1;
	}
	in.mode = (u16)b[2];
	in.mode2 = (u16)(b[2] >> 16);
	in.rsvd = 0;
	in.param = b[5];
	mutex_lock(&ldc_lock);
	if (b[0] < T32_LDC_CHANS && b[0] < T32_LDC_SLOTS && t32_ldc.ctx[b[0]])
		r = t32_online_ldc_set_attr(&t32_ldcattr_k, t32_ldc.ctx[b[0]], t32_ldc.chan[b[0]].enable, &in);
	mutex_unlock(&ldc_lock);
	if (r) {
		isp_printf(2, "[ %s:%d ] Failed to ioctl!\n", "ldc_core_ops_ioctl", 107);
		return r;
	}
	return 0;
}

static void t32_ldc_online_show(struct seq_file *m)
{
	const struct t32_ldc_ctx *c = t32_ldc.ctx[0];

	seq_printf(m, "ldc online T32: flag %d enable %u ctx %s mode %u/%u %ux%u buf %#x/%#x total %u ipc-set %u dma %u\n",
		   t32_ldc_sticky, t32_ldc.chan[0].enable, c ? "yes" : "no", c ? c->mode : 0, c ? c->mode2 : 0,
		   c ? c->width : 0, c ? c->height : 0, t32_ldc.mem[0].buf[0], t32_ldc.mem[0].buf[1],
		   t32_ldc.mem[0].total_bytes, t32_ldc_ipc_set_n, t32_ldc_dma_n);
}
#endif

#ifdef TX_ISP_T33
extern u32 t33_st_isp_init_par_mode[1008];	/* stIspInitPar (tx_isp_t32_hw.c) */
static u32 t33_ldc_intp_info[2];		/* ldcIntpInfo: pass done / error interrupts */

#include "tx_isp_t33_tisp.h"

/* /proc/tisp LDC line (#589) */
void t33_tisp_ldc_info(u32 *done, u32 *err)
{
	*done = t33_ldc_intp_info[0];
	*err = t33_ldc_intp_info[1];
}

static const struct t33_ldcintp_hw t33_ldcintp_hw = { t32_hw_rd, t32_hw_wr };
#endif

static irqreturn_t t32_ldc_isr(int irq, void *dev)
{
#ifdef TX_ISP_T33
	/* tisp_ldc_t33_intp_handle: clear, count, re-arm only in the vendor's mode (openimp #590) */
	u32 st = t33_ldc_intp_handle((const u8 *)t33_st_isp_init_par_mode, t33_ldc_intp_info, &t33_ldcintp_hw);

	if (!st)
		return IRQ_NONE;
	ldc_irqs++;
	ldc_errors = t33_ldc_intp_info[1];
	if (st & 1)
		complete(&ldc_done);
	return IRQ_HANDLED;
#else
	u32 st = ldc_rd(0x68);		/* lib_tisp_ldc_intp_handle */

	if (!st)
		return IRQ_NONE;
	ldc_wr(0x6c, st);
	ldc_irqs++;
	if (st & 2)
		ldc_errors++;
	if (st & 1)
		complete(&ldc_done);
	return IRQ_HANDLED;
#endif
}

static int t32_ldc_open(struct inode *inode, struct file *file)
{
	mutex_lock(&ldc_lock);
	if (!ldc_users++) {	/* a second opener leaves the running job alone (openimp #2184) */
		reinit_completion(&ldc_done);
#ifndef TX_ISP_T33
		ldc_consec_timeouts = 0;
#endif
		if (ldc_irq_ok && !ldc_irq_on) {
			enable_irq(ldc_irq);
			ldc_irq_on = 1;
		}
	}
	mutex_unlock(&ldc_lock);
	return 0;
}

static int t32_ldc_release(struct inode *inode, struct file *file)
{
#ifdef TX_ISP_T33
	int i;
#endif

	mutex_lock(&ldc_lock);
	if (--ldc_users)
		goto out;	/* the interrupt and the tables stay for the other openers */
	if (ldc_irq_ok && ldc_irq_on) {
		disable_irq(ldc_irq);
		ldc_irq_on = 0;
	}
#ifdef TX_ISP_T33
	/* the vendor frees the first used slot only; all of them here (no leak) */
	for (i = 0; i < LDC_SLOTS; i++) {
		kfree(ldc_lut[i]);
		ldc_lut[i] = NULL;
	}
#endif
out:
	mutex_unlock(&ldc_lock);
	return 0;
}

#ifdef TX_ISP_T33
/* tisp_offline_ldc_set_attr: a[] the vendor's 12-word job record */
static void t33_ldc_set_attr(const u32 *a)
{
	u32 w = a[1] & 0xffff, h = a[1] >> 16, oh = h, ow = w, bs, code;

	ldc_wr(0x88, 0);
	ldc_wr(0x84, 0xffffffff);
	if (a[0] != 1)
		return;
	if (a[2] == 2 && (a[4] & ~2U) == 1) {	/* 90 / 270 degrees: out h x w */
		oh = w;
		ow = h;
	}
	ldc_wr(0x44, a[1]);
	ldc_wr(0x48, oh << 16 | ow);
	ldc_wr(0x40, a[4] << 16 | a[2]);
	ldc_wr(0x50, a[5]);
	ldc_wr(0x4c, a[6]);
	ldc_wr(0x54, a[9]);
	ldc_wr(0x58, a[8]);
	ldc_wr(0x5c, a[7]);
	ldc_wr(0x60, a[5]);
	ldc_wr(0x64, a[10]);
	ldc_wr(0x68, a[8]);
	if (a[2] != 2) {
		bs = a[3];
		ldc_wr(0x6c, a[11]);
		ldc_wr(0x70, bs ? ((bs - 1 + w) / bs * 4 + 0xb) & ~7U : 0);
		code = bs == 8 ? 0 : bs == 16 ? 1 : bs == 32 ? 2 : bs == 64 ? 3 : 4;
		if (code < 4)
			ldc_wr(0x74, code);
		else
			isp_printf(1, "[ISP][%s, %d]: block size error !!! \n", "tisp_offline_ldc_set_attr", 309);
	}
	ldc_wr(0x30, 1);
	ldc_wr(0x20, 0xffffffff);
	ldc_wr(0x24, 1);
}

static long t32_ldc_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	u32 m[5], u[10], a[12];
	int i;

	if (cmd == 0 || cmd == 1) {
		/* {.., pa, size, flags, ..}: flags bit 2 = LUT memory */
		if (copy_from_user(m, (void __user *)arg, sizeof(m))) {
			isp_printf(2, "Failed to copy from user\n");
			return 0;
		}
		if (!(m[3] & 4)) {
			/* no LUT memory asked for: 0 echoes the block, 1 does nothing */
			if (cmd == 0 && copy_to_user((void __user *)arg, m, sizeof(m)))
				isp_printf(2, "Failed to copy from user\n");
			return 0;
		}
		mutex_lock(&ldc_lock);
		if (cmd == 1) {
			void *p;

			if (!(m[1] & 0x7fffffff))
				isp_printf(2, "LUT address error!\n");
			for (i = 0; i < LDC_SLOTS; i++) {
				if (ldc_lut[i] && virt_to_phys(ldc_lut[i]) == m[1]) {
					p = ldc_lut[i];
					ldc_lut[i] = NULL;
					kfree(p);
					break;
				}
			}
			mutex_unlock(&ldc_lock);
			return 0;
		}
		for (i = 0; i < LDC_SLOTS && ldc_lut[i]; i++)
			;
		if (i < LDC_SLOTS && m[2])
			ldc_lut[i] = kmalloc(m[2], GFP_KERNEL);
		if (i == LDC_SLOTS || !m[2] || !ldc_lut[i]) {
			mutex_unlock(&ldc_lock);
			isp_printf(2, "ldc lut mem malloc(%d) failed!\n", m[2]);
			return 0;
		}
		/* no dirty line may later land on what user space writes through /dev/mem */
		dma_cache_wback_inv((unsigned long)ldc_lut[i], m[2]);
		m[1] = virt_to_phys(ldc_lut[i]);
		mutex_unlock(&ldc_lock);
		if (copy_to_user((void __user *)arg, m, sizeof(m)))
			isp_printf(2, "Failed to copy from user\n");
		return 0;
	}
	if (cmd != 2)
		return 0;
	if (copy_from_user(u, (void __user *)arg, sizeof(u))) {
		isp_printf(2, "Failed to copy from user\n");
		return 0;
	}
	/* ldc_offline_unlocked_ioctl: the 40-byte task to the job record */
	memset(a, 0, sizeof(a));
	a[0] = 1;
	a[1] = u[0];			/* w | h << 16 */
	if (u[7] == 1) {		/* I2D: rotation */
		a[2] = 2;
		a[4] = u[9];
	} else if (u[7] == 4) {		/* LDC with a LUT */
		a[2] = 0;
		a[3] = u[8];
		a[11] = u[6];
	} else {
		isp_printf(2, "The ldc func select error!\n");
		return 0;
	}
	a[6] = u[1];			/* Y in */
	a[7] = u[2];			/* UV in */
	a[9] = u[3];			/* Y out */
	a[10] = u[4];			/* UV out */
	a[5] = u[5] & 0xffff;		/* stride in */
	a[8] = u[5] >> 16;		/* stride out */
	mutex_lock(&ldc_lock);
	reinit_completion(&ldc_done);
	ldc_jobs++;
	t33_ldc_set_attr(a);
	if (!wait_for_completion_timeout(&ldc_done, 1000)) {
		ldc_job_timeouts++;
		isp_printf(2, "The LDC module failed in this operation.\n");
	}
	mutex_unlock(&ldc_lock);
	return 0;
}
#else
static long t32_ldc_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	u32 t[7], i;
	int rc;
	const u8 *p;

	if (cmd != 2)
		return 0;
	if (copy_from_user(t, (void __user *)arg, sizeof(t))) {
		isp_printf(2, "Failed to copy from user\n");
		return 0;
	}
	mutex_lock(&ldc_lock);
	/* #978 c (beyond vendor): LDC stuck, do not wait 1000 jiffies for every further job */
	if ((rc = t32_ldc_gate(ldc_consec_timeouts))) {
		mutex_unlock(&ldc_lock);
		return rc;
	}
	/* tisp_offline_ldc_set_attr (tx_isp_t32_ldcattr.h): header, then the user's parameter block */
	if (copy_from_user(ldc_param + 20, (void __user *)(uintptr_t)t[6], T32_LDC_PARAM)) {
		isp_printf(2, "[ %s:%d ] copy from user error\n", "tisp_offline_ldc_set_attr", 410);
		/* #978 b (beyond vendor): no job was started, nothing to wait for (the vendor waits a full timeout) */
		mutex_unlock(&ldc_lock);
		return -EFAULT;
	}
	p = ldc_param + 20;
	/* #978 d (beyond vendor): an all-zero block (the PRJ007 default) would program a 0x0 job */
	if (!t32_ldc_blk_ok(p)) {
		isp_printf(2, "LDC parameter block has width/height/stride 0, job refused\n");
		mutex_unlock(&ldc_lock);
		return -EINVAL;
	}
	*(u16 *)(ldc_param + 0) = t[1] & 0xffff;
	*(u16 *)(ldc_param + 2) = t[1] >> 16;
	memcpy(ldc_param + 4, &t[2], 16);
#define PW(o)	(*(const u32 *)(p + (o)))
	ldc_wr(16, PW(16) << 16 | PW(12));
	ldc_wr(20, PW(32) << 16 | PW(28));
	ldc_wr(28, PW(36) << 16 | PW(40));
	ldc_wr(32, PW(44));
	ldc_wr(36, 0);
	ldc_wr(52, PW(20));
	ldc_wr(60, PW(20));
	ldc_wr(68, PW(24));
	ldc_wr(76, PW(24));
	ldc_wr(80, PW(48));
#undef PW
	for (i = 0; i < 255; i++) {
		ldc_wr(0x1000 + 4 * i, (u32)(int)*(const s16 *)(p + 52 + 2 * i));
		ldc_wr(0x3000 + 4 * i, (u32)(int)*(const s16 *)(p + 564 + 2 * i));
	}
	ldc_wr(48, t[2]);
	ldc_wr(64, t[3]);
	ldc_wr(56, t[4]);
	ldc_wr(72, t[5]);
	ldc_wr(8, 0);
	ldc_wr(112, 0);
	reinit_completion(&ldc_done);
	ldc_jobs++;
	ldc_wr(4, 1);
	if (!wait_for_completion_timeout(&ldc_done, 1000)) {
		ldc_job_timeouts++;
		isp_printf(2, "The LDC module failed in this operation.\n");
		ldc_consec_timeouts = t32_ldc_account(ldc_consec_timeouts, 0);
	} else {
		ldc_consec_timeouts = t32_ldc_account(ldc_consec_timeouts, 1);
	}
	mutex_unlock(&ldc_lock);
	return 0;
}
#endif

static const struct file_operations t32_ldc_fops = {
	.owner = THIS_MODULE,
	.open = t32_ldc_open,
	.release = t32_ldc_release,
	.unlocked_ioctl = t32_ldc_ioctl,
};

static struct miscdevice t32_ldc_misc = {
	.minor = MISC_DYNAMIC_MINOR,
	.name = "offline_ldc",
	.fops = &t32_ldc_fops,
};
static int ldc_misc_ok;

void t32_snapldc_show(struct seq_file *m)
{
	int i;

	seq_printf(m, "snapraw: %u requests, %u done, %u timeouts; offline_ldc: %u jobs, %u timeouts, %u irqs (%u errors)\n",
		   snap.snaps, snap.done, snap.timeouts, ldc_jobs, ldc_job_timeouts, ldc_irqs, ldc_errors);
	seq_printf(m, "ldc online: %u probes, %u attributes\n", ldc_probes, ldc_inits);
#ifndef TX_ISP_T33
	t32_ldc_online_show(m);
#else
	seq_printf(m, "ldc online T33: mode %d init %d\n", ldc_online_mode, ldc_init_on);	/* #926 proof */
#endif
	for (i = 0; i < T32_LDC_VIS; i++)
		if (ldc_on[i].valid)
			seq_printf(m, "ldc online VI%d: type %u size %#x out %#x block %u stride %u lut %#x angle %u\n", i,
				   ldc_on[i].type, ldc_on[i].size, ldc_on[i].out_size, ldc_on[i].block, ldc_on[i].stride,
				   ldc_on[i].lut, ldc_on[i].angle);
}

int t32_snapldc_init(void)
{
	init_completion(&snap_done);
	init_completion(&ldc_done);
#ifndef TX_ISP_T33
	ldc_param = kzalloc(20 + T32_LDC_PARAM, GFP_KERNEL);
	ldc_base = ioremap(T32_LDC_PHYS, 0x4000);
	if (!ldc_param || !ldc_base) {
		kfree(ldc_param);
		ldc_param = NULL;
		if (ldc_base)
			iounmap(ldc_base);
		ldc_base = NULL;
		return -ENOMEM;
	}
#endif
	/* tx_isp_request_irq: requested at probe, disabled until the node is opened */
	if (!request_irq(ldc_irq, t32_ldc_isr, IRQF_SHARED, "isp-m1", &t32_ldc_misc)) {
		ldc_irq_ok = 1;
		disable_irq(ldc_irq);
	} else {
		isp_printf(2, "%s[%d] Failed to request irq(%d).\n", "tx_isp_request_irq", 96, ldc_irq);
	}
	if (misc_register(&t32_ldc_misc) < 0)
		isp_printf(2, "Failed to register offline_ldc!\n");
	else
		ldc_misc_ok = 1;
	return 0;
}

#ifdef TX_ISP_T33
/* ldc_core_ops_ioctl cmds 0x5000009 / 0x500000a: tx-isp-t33.ko's handlers (tx_isp_t32_hw.c holds the TOP / LDC list side) */
void t33_ldc_set_bypass_state(u32 idx, u32 state);
int t33_ldc_reflesh_lut(u32 idx, u32 addr);

long t32_ldc_ctl_ioctl(unsigned int cmd, unsigned long arg, u32 ldc_mode)
{
	u32 b[3];
	int bypass = cmd == T32_IOC_LDC_BYPASS_STATE;

	if (ldc_mode == 1)	/* offline LDC: the vendor handler does nothing */
		return 0;
	if (copy_from_user(b, (void __user *)arg, bypass ? 8 : 12)) {
		isp_printf(2, "[ %s:%d ] copy from user error\n", bypass ? "tx_ldc_set_hldc_bypass_state" : "tx_ldc_online_reflesh_lut",
			   bypass ? 140 : 159);
		isp_printf(2, "[ %s:%d ] Failed to ioctl!\n", "ldc_core_ops_ioctl", 207);
		return -EFAULT;
	}
	if (bypass)
		t33_ldc_set_bypass_state(b[0] & 0xff, b[1]);
	else
		return t33_ldc_reflesh_lut(b[0] & 0xff, b[1] + b[2]);
	return 0;
}
#endif

void t32_snapldc_exit(void)
{
	if (ldc_misc_ok)
		misc_deregister(&t32_ldc_misc);
	ldc_misc_ok = 0;
	if (ldc_irq_ok) {
		if (!ldc_irq_on)
			enable_irq(ldc_irq);
		free_irq(ldc_irq, &t32_ldc_misc);
	}
	ldc_irq_ok = ldc_irq_on = 0;
#ifdef TX_ISP_T33
	{
		int i;

		for (i = 0; i < LDC_SLOTS; i++) {
			kfree(ldc_lut[i]);
			ldc_lut[i] = NULL;
		}
	}
#else
	kfree(t32_ldc.ctx[0]);
	t32_ldc.ctx[0] = NULL;
	t32_ldc.chan[0].enable = 0;
	if (ldc_base)
		iounmap(ldc_base);
	ldc_base = NULL;
	kfree(ldc_param);
	ldc_param = NULL;
#endif
}
