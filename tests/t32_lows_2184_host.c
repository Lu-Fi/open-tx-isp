/* Host model for check_t32_lows_2184.sh (openimp #2184): sizes, selectors and openers of the T32 / T33 driver. */
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include <errno.h>
typedef unsigned int u32; typedef unsigned char u8;
struct inode; struct file;
#define DEFINE_MUTEX(n) int n
#define mutex_lock(l) (locks++)
#define mutex_unlock(l) (locks--)
#define spin_lock_irqsave(l, f) ((void)(f = 0))
#define spin_unlock_irqrestore(l, f) ((void)f)
#define kfree(p) ((void)(p), lut_freed++)
static int locks, lut_freed, irq_en, reinits;
static void enable_irq(int i) { irq_en++; }
static void disable_irq(int i) { irq_en--; }
#define reinit_completion(c) (reinits++)
#define init_completion(c) (reinits++)
#define complete(c) ((void)0)
static int ldc_lock, ldc_irq, ldc_done, ldc_irq_on, ldc_irq_ok = 1; static u32 ldc_consec_timeouts;
static unsigned int ldc_users;
#define LDC_SLOTS 12
static void *ldc_lut[LDC_SLOTS];
/* MSCA flip words: the state and the byte range the accessors touch */
#define T32_MSCA_SET_SZ 1024
#define T32_TC_CH 3
static u8 t32_tc_msca_sb[3 * T32_MSCA_SET_SZ], t32_tc_mirrflip; static int t32_tc_mf_lock, oob;
static struct { u32 flip[3]; } t32_tc[T32_TC_CH];
static void t32_msca_get_mirr_flip(const u8 *sb, u8 *b) { if ((b[0] & 3) > 2) oob++; }
static void t32_msca_set_mirr_flip(u8 *sb, const u8 *b, u8 *r) { if ((b[0] & 3) > 2) oob++; }
static int t33_msca_hv_flip_get(u32 ch, void *f) { return -1; }
static int t33_msca_hv_flip_set(u32 ch, void *f) { return -1; }
/* T33 list 23 */
#define T33_MOD_MSCA 23
#define T32_MSCA_CH_EN 0
#define T33_SW(l, i, v) ((l)[(i) + 1] = (v))
static u32 t33_msca_direct, t33_msca_listed; static int t33_msca_refresh, allocs; static u32 list[256];
static u32 *t33_mod_buf(u32 id) { allocs++; return list; }
static int t33_msca_chx_stream_set(u32 c, int on) { return 1; }
static bool t32_msca_regs_live(void) { return false; }
static u32 isp_rd(u32 r) { return 0; }
static void isp_wr(u32 r, u32 v) { }
#include "bodies.h"
static int fails;
#define CHECK(c, m) do { if (!(c)) { fails++; printf("FAIL: %s\n", m); } } while (0)
int main(void)
{
	u8 f; int i;

	/* IPC / LDC memory: nothing needed -> any block; else an address, the size and no wrap */
	CHECK(t32_ipc_mem_ok(0, 0, 0) && t32_ipc_mem_ok(0, 0x1000, 0), "nothing needed");
	CHECK(t32_ipc_mem_ok(4096, 0x2000000, 4096) && !t32_ipc_mem_ok(4096, 0x2000000, 4095), "size bound");
	CHECK(!t32_ipc_mem_ok(4096, 0, 8192) && !t32_ipc_mem_ok(0x2000, 0xfffff000, 0x2000), "address 0 / wrap");
	/* the MSCA mirror / flip selector */
	for (i = 0; i < 8; i++) {
		int sel = i & 3, ch = i >> 2;

		f = 0xfc | sel;
		CHECK((t32_tx_os_tisp_s_hv_flip(ch, &f) == 0) == (sel < 3), "set selector");
		CHECK((t32_tx_os_tisp_g_hv_flip(ch, &f) == 0) == (sel < 3), "get selector");
	}
	CHECK(!oob && !t32_tc[1].flip[0] == !t32_tc[1].flip[1], "selector past the state");
	/* /dev/offline_ldc: the second opener and its close leave the running job of the first alone */
	t32_ldc_open(NULL, NULL); CHECK(irq_en == 1 && reinits == 1, "first open");
	t32_ldc_open(NULL, NULL); CHECK(irq_en == 1 && reinits == 1, "second open");
	t32_ldc_release(NULL, NULL); CHECK(irq_en == 1 && !lut_freed, "first close");
	t32_ldc_release(NULL, NULL); CHECK(irq_en == 0 && !ldc_irq_on && lut_freed == LUTS, "last close");
	t32_ldc_open(NULL, NULL); CHECK(irq_en == 1 && reinits == 2, "open again"); t32_ldc_release(NULL, NULL);
	CHECK(!locks && !irq_en, "lock / interrupt balance");
#ifdef TX_ISP_T33
	/* a stop before list 23 exists allocates nothing (called under a spinlock) */
	CHECK(!t33_msca_list_stop_begin(1) && !allocs, "stop without a list");
	t33_msca_listed = 2; CHECK(t33_msca_list_stop_begin(1) && allocs == 1 && !t33_msca_listed && t33_msca_refresh, "stop of a listed channel");
#endif
	printf("%s: %d fails\n", fails ? "FAIL" : "ok", fails);
	return !!fails;
}
