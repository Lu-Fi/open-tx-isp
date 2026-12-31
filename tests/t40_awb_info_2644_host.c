/* openimp #2644: gains in the AWB info of a custom library (T40), with the register write of the driver and its get-handle.
 * Built by check_t40_awb_info_2644.sh: fn.inc = functions of tx_isp_t40_recovered.c, gain.inc = tx_isp_t40_awb_gain.inc. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef int32_t s32; typedef uint64_t u64;
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
#define unlikely(x) (x)
#define isp_printf(...) ((void)0)
#define vawb_ok(p, a) ((p) != 0 && !((p) & (a)))
#define vawb_fault_note(a, b) ((void)0)
static u32 regs[0x8000 / 4];
static void system_reg_write(u32 r, u32 v) { if (r < sizeof(regs)) regs[r / 4] = v; }
static u32 system_reg_read(u32 r) { return r < sizeof(regs) ? regs[r / 4] : 0; }
static s32 fix_point_mult2_32(u32 q, u32 a, u32 b) { return (s32)(((u64)a * b) >> q); }
static u32 pstMainAwbOri[128], pstSecAwbOri[128];
static u8 pstSecAeOri_storage[8], pstMainAeOri_storage[8];
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
static u32 t40_ag_divu(u32 a, u32 b, u32 id) { (void)id; return b ? a / b : 0; }
#include "gain.inc"

static u32 regtrace_awb_grayworld_last_rgain = 0x5a0, regtrace_awb_grayworld_last_bgain = 0x666;
static bool t40_vawb_live;
static u8 info_mem[2732], user_mem[2732];
static u8 mode, force, freeze_flag;
static u16 pair[2];
static int t40_algo_get_begin(int awb, u32 idx, char **info) { (void)awb; (void)idx; *info = (char *)info_mem; return 0; }
static void t40_algo_get_end(void) { }
/* stock tisp_awb_get_attr 0x34be8: words 1 / 2 are the stored manual pair */
static int32_t tisp_g_awb_attr(u32 ch, uintptr_t buf) { u32 *w = (u32 *)buf; (void)ch; w[0] = mode; w[1] = pair[0]; w[2] = pair[1]; return 0; }
static int32_t tisp_g_awb_global_statis_attr(u32 ch, uintptr_t b) { (void)ch; memset((void *)b, 0, 16); return 0; }
static int32_t tisp_g_awb_statis_attr(u32 ch, uintptr_t b) { (void)ch; (void)b; return 0; }
static int private_copy_to_user(int32_t u, int32_t k, u32 n) { (void)u; (void)k; memcpy(user_mem, info_mem, n); return 0; }
static u32 t40_awb_tgain_last, t40_awb_tgain_total, regtrace_ae_soft_cur_again;
static u32 regtrace_t40_again_log2_gain(u32 v) { return v; }
static u32 regtrace_t40_ae_isp_dgain_log2(void) { return 0; }
static int t40_vawb_main_init(u32 a, u32 b) { (void)a; (void)b; return 0; }
#define printk(...) ((void)0)
#include "fn.inc"

static u32 conv[8], again[2] = { 1024, 1024 }, zt[8], ct = 4000, last_ct = 4000, zpair[2], oct;
static u16 prec[2] = { 10, 4 }, hist[4], cfg[64], tab[128];
static u32 spare[64];
static int bad;
static void get(u32 *r, u32 *b)
{
	t40_get_awb_algo_handle(0, 0);
	memcpy(r, user_mem + 8, 4);
	memcpy(b, user_mem + 12, 4);
}
static void ck(const char *what, u32 r, u32 b, u32 wr, u32 wb)
{
	if (r == wr && b == wb)
		return;
	printf("FAIL %s: info gains %u / %u, want %u / %u\n", what, r, b, wr, wb);
	bad = 1;
}
#define P(x) ((u32)(uintptr_t)(x))
int main(void)
{
	u32 *c = pstMainAwbOri, r, b, r0, b0, reg0, reg1, i;

	for (i = 0; i < 128; i++)
		c[i] = P(spare);
	c[0] = P(cfg); c[3] = P(prec); c[5] = P(conv); c[7] = P(&ct); c[9] = P(again); c[34] = P(tab); c[36] = P(zt);
	c[56] = P(&last_ct); c[58] = P(zpair); c[118] = P(&force); c[119] = P(&freeze_flag); c[120] = P(&mode);
	c[121] = P(&oct); c[122] = P(pair); c[124] = P(hist);
	conv[4] = 610; conv[5] = 480;
	/* without the translated chain: the open control plane */
	get(&r, &b); ck("no chain", r, b, 0x5a0, 0x666);
	t40_vawb_live = true;
	/* chain up, nothing written yet: the stored pair as stock */
	pair[0] = 300; pair[1] = 310;
	get(&r, &b); ck("before the first pass", r, b, 300, 310);
	/* automatic: what the algorithm wrote, not the stale pair */
	t40_ag_set_gain(c, 0);
	reg0 = regs[0x4004 / 4]; reg1 = regs[0x4008 / 4];
	get(&r0, &b0); ck("automatic", r0, b0, 610, 480);
	/* the library asks for r x 2, b x 0.5, then back to the start gains */
	mode = 1; pair[0] = r0 * 2; pair[1] = b0 / 2;
	t40_ag_set_gain(c, 0);
	get(&r, &b); ck("r x 2 / b x 0.5", r, b, r0 * 2, b0 / 2);
	pair[0] = r0; pair[1] = b0;
	t40_ag_set_gain(c, 0);
	get(&r, &b); ck("back to the start", r, b, r0, b0);
	if (regs[0x4004 / 4] != reg0 || regs[0x4008 / 4] != reg1) {
		printf("FAIL the start gains sent back give %08x %08x, the start was %08x %08x\n", regs[0x4004 / 4], regs[0x4008 / 4], reg0, reg1);
		bad = 1;
	}
	/* frozen: the registers keep their gains, so does the info */
	freeze_flag = 1; pair[0] = 999; pair[1] = 888;
	t40_ag_set_gain(c, 0);
	get(&r, &b); ck("frozen", r, b, r0, b0);
	/* channel 1 does not touch the gains of channel 0 */
	freeze_flag = 0;
	t40_ag_set_gain(c, 1);
	get(&r, &b); ck("channel 1", r, b, r0, b0);
	/* more than 16 bit does not run into the other gain */
	mode = 0; conv[4] = 0x12345; conv[5] = 256;
	t40_ag_set_gain(c, 0);
	get(&r, &b); ck("large gain", r, b, 0xffff, 256);
	/* next session: nothing written yet, not the gains of the last one */
	tisp_awb_main_init(0, 0);
	pair[0] = 300; pair[1] = 310;
	get(&r, &b); ck("next session, before its first pass", r, b, 300, 310);
	mode = 1;
	t40_ag_set_gain(c, 0);
	get(&r, &b); ck("next session, first pass", r, b, 300, 310);
	return bad;
}
