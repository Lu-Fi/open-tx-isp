/* openimp #2593: closed loop of the real T23 LA_ae0_tune2 (harness of t23_ae0_tune2_check.sh) with a scene that is
 * brighter than the one of the kept exposure.  Statistics: 10 bit mean, clipped at 740, two runs behind the exposure.
 * argv[1] "old": the start helper stays off. */
#define main t23_ae0_tune2_main
#include "t23_ae0_tune2_host.c"
#undef main
#define CLIPPED 640
static char *stack_;
static uint32_t run1(uint32_t wmean)
{
	static const int8_t map[47] = { [4] = ATL, [5] = RES, [6] = REG, [7] = STAT, [8] = WMQ, [9] = LUT, [10] = DFK,
		[11] = STEP, [13] = TH, [14] = TOL, [15] = PQ, [17] = PNODES, [18] = SC, [19] = EVO, [20] = ATO, [21] = FAC,
		[23] = ITM_, [24] = AGM_, [26] = DGM_, [27] = ITm, [28] = AGm, [30] = DGm, [40] = RBLK };
	int w;

	for (w = 4; w < 47; w++)
		cspb[w] = map[w] ? VA(blk[map[w]]) : w == 39 ? wmean : 0;
	log_[0] = 0; nlog = 0;
	getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack_; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
	makecontext(&uc_fn, tramp, 0); swapcontext(&uc_main, &uc_fn);
	((uint32_t *)(void *)oem_IspAeFlag)[0] = 0;	/* one shot, cleared by the caller */
	memcpy(blk[RES], blk[REG], 12);
	return blk[RES][0];
}
/* EV of the block in lines at gain 1 */
static double ev(void) { return blk[RES][0] * (blk[RES][1] / 1024.0) * (blk[RES][2] / 1024.0); }
static int bad;
static int ended, dark_;	/* runs that may be dark */
static int pause_s;	/* #2591: 1 = session after a short pause, 2 = after a long one, 0 = kept exposure only */
static int set_at, set_kind, set_bad;	/* openimp #2627: before this run 1 = manual integration time 200, 2 = AE target 90 */
static void scene(const char *n, uint32_t it, uint32_t ag, uint32_t dg, double lines, int old, int max_white, int max_settle)
{
	static const uint32_t step[5] = { 154, 51, 4, 1024, 512 }, tol[4] = { 1126, 922, 4, 4 };
	const uint32_t target = 60;
	double d[3], e;
	int i, white = 0, dark = 0, settle = 0;

	memset(blk, 0, sizeof(blk)); memset(oem_IspAeFlag, 0, sizeof(oem_IspAeFlag)); memset(oem_tisp_ae_ctrls, 0, sizeof(oem_tisp_ae_ctrls));
	blk[PQ][0] = 10; blk[PNODES][0] = 1; blk[EXP][0] = 2994; blk[EXP][1] = 10; blk[EXP][2] = 1; tgv = target;
	memcpy(blk[STEP], step, sizeof(step)); memcpy(blk[TOL], tol, sizeof(tol));
	blk[ITM_][0] = 2994; blk[AGM_][0] = 32 << 10; blk[DGM_][0] = 4 << 10; blk[ITm][0] = 1; blk[AGm][0] = blk[DGm][0] = 1024;
	blk[STAT][0] = target; blk[RES][0] = it; blk[RES][1] = ag; blk[RES][2] = dg;
	((uint32_t *)(void *)oem_IspAeFlag)[0] = 1;	/* t23_aelift_session_keep */
	memset(&t23_ae_start, 0, sizeof(t23_ae_start));
	if (!old)
		tx_isp_ae_start_arm(&t23_ae_start, T23_AES_WAIT);
	t23_ae_start.quick = pause_s == 1;
	if (!old && pause_s && tx_isp_ae_start_probe(&t23_ae_start, 2994 / T23_AES_SHORT, 1, it * (ag >> 10) * (dg >> 10))) {
		blk[RES][0] = 2994 / T23_AES_SHORT; blk[RES][1] = blk[RES][2] = 1024;
	}
	if (ended) {	/* the session ends before its first statistics, the next one starts 2 s later */
		t23_ae_start.live = 1;
		tx_isp_ae_start_off(&t23_ae_start, 1000); tx_isp_ae_start_on(&t23_ae_start, 1200, 100); tx_isp_ae_start_arm(&t23_ae_start, T23_AES_WAIT);
		if (tx_isp_ae_start_probe(&t23_ae_start, 2994 / T23_AES_SHORT, 1, blk[RES][0] * (blk[RES][1] >> 10) * (blk[RES][2] >> 10))) {
			blk[RES][0] = 2994 / T23_AES_SHORT; blk[RES][1] = blk[RES][2] = 1024;
		}
	}
	d[0] = d[1] = d[2] = ev();
	for (i = 1; i <= 90; i++) {
		uint32_t mean;

		e = d[0] / lines * target;	/* what the exposure of three pictures ago gives */
		mean = e > 740 ? 740 : e < 1 ? 1 : (uint32_t)e;
		white += mean >= CLIPPED;
		dark += mean < target / 3 && i > dark_ && !(pause_s == 2 && i <= 3);	/* the short start is dark until its statistics */
		if (mean > target * 5 / 4 || mean < target * 4 / 5)
			settle = i;
		d[0] = d[1]; d[1] = d[2];
		if (i == set_at && set_kind == 1) {	/* t23x_ae_ctrls_done_locked */
			((uint32_t *)(void *)oem_tisp_ae_ctrls)[15] = 1; ((uint32_t *)(void *)oem_tisp_ae_ctrls)[3] = 200; ((uint32_t *)(void *)oem_IspAeFlag)[7] = 0;
		} else if (i == set_at) {
			((uint32_t *)(void *)oem_IspAeFlag)[5] = 1; tgv = 90;
			blk[STAT][1] = 0;	/* flag [4], ae0_interrupt_static */
		}
		run1(mean);
		if (set_at && set_kind == 1 && i >= set_at && blk[RES][0] != 200) {
			printf("time set before run %d (pause %d): run %d has %u lines\n", set_at, pause_s, i, blk[RES][0]);
			set_bad++;
			return;
		}
		d[2] = ev();
	}
	if (set_at) {
		if (set_kind == 2 && (d[0] / lines * target < 78 || d[0] / lines * target > 96)) {
			printf("target 90 set before run %d (pause %d): mean %.0f\n", set_at, pause_s, d[0] / lines * target);
			set_bad++;
		}
		return;
	}
	printf("%-22s %s white %2d dark %2d settled at %2d\n", n, old ? "stock law" : "new      ", white, dark, settle + 1);
	if (white > max_white || dark || settle >= max_settle) {
		printf("FAIL: %s: at most %d white, 0 dark, settled by %d\n", n, max_white, max_settle);
		bad = 1;
	}
}
int main(int argc, char **argv)
{
	int old = argc > 1;

	stack_ = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	scene("same scene", 1000, 1024, 1024, 1000, old, 0, 1);
	scene("2 x brighter", 1000, 1024, 1024, 500, old, 0, 8);
	scene("12 x brighter", 2994, 4096, 1024, 998, old, 4, 10);
	scene("380 x brighter", 2994, 32768, 4096, 1000, old, 8, 18);
	scene("3000 x brighter", 2994, 32768, 4096, 128, old, 8, 13);
	scene("250 x brighter", 2994, 32768, 4096, 1500, old, 4, 13);
	pause_s = 1;
	scene("still dark, 2 s", 2994, 32768, 4096, 2994 * 128, old, 0, 1);
	scene("400 x, 2 s", 2994, 32768, 4096, 998, old, 4, 14);
	pause_s = 2;
	scene("400 x, 30 s", 2994, 32768, 4096, 998, old, 0, 8);
	scene("lit room, 30 s", 2994, 32768, 4096, 1289, old, 0, 5);	/* .23 in the cellar, 2026-12-30: 0.43 x the frame time */
	scene("3 x, dim, 30 s", 2994, 32768, 4096, 2994 * 42, old, 3, 12);	/* the short start is black */
	scene("20 x, 30 s", 2994, 32768, 4096, 19000, old, 0, 8);
	for (ended = 0; !old && ended < 2; ended++) {
		dark_ = 6;
		scene(ended ? "dark, ended early" : "dark, 30 s", 2994, 32768, 4096, 2994 * 128, old, 0, 8);
		dark_ = 0;
	}
	ended = 0;
	/* a black short start goes back to the kept exposure: a later white picture still cuts it, a dark one never raises it */
	for (set_at = 0; !old && set_at < 2; set_at++) {
		struct tx_isp_ae_start s = { 0 };
		unsigned int num, den;

		tx_isp_ae_start_arm(&s, 0);
		if (!tx_isp_ae_start_probe(&s, 1000, 1, 100000) || tx_isp_ae_start_judge(&s, 1, 60, 640, 0) != 100000 ||
		    tx_isp_ae_start_step(&s, set_at ? 700 : 20, 60, 640, 1, 0, &num, &den) != (set_at ? TX_ISP_AES_SCALE : TX_ISP_AES_LAW))
			bad = 1, printf("FAIL: black start, then mean %d\n", set_at ? 700 : 20);
	}
	for (set_at = 1; !old && set_at <= 9; set_at++)	/* openimp #2627: a restart in the same light with a setting in its first runs */
		for (set_kind = 1; set_kind <= 2; set_kind++)
			for (pause_s = 0; pause_s <= 2; pause_s++)
				scene("set", 1000, 1024, 1024, 1000, old, 0, 1);
	if (set_bad)
		bad = 1, printf("FAIL: %d settings of the first runs are lost\n", set_bad);
	return bad;
}
