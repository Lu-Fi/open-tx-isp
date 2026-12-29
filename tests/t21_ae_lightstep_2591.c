/* openimp #2591: closed loop of the real T21 L_ae_tune2 (harness of t21_ae_tune2_check.sh) with a scene that is brighter than
 * the one of the kept exposure.  Statistics: 8 bit mean, clipped at 230, three runs behind (.27).  argv[1]: the helper stays off. */
#define main t21_ae_tune2_main
#include "t21_ae_tune2_host.c"
#undef main
#define TARGET 63U
static char *stack_;
static int bad;
static void run1(uint32_t wmean)
{
	static const uint8_t b[13] = { 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
	int w;

	for (w = 0; w < 13; w++)
		cspb[4 + w] = T21_VA(blk[b[w]]);
	cspb[17] = wmean; cspb[18] = T21_VA(blk[17]);
	for (w = 19; w < 26; w++)
		cspb[w] = 0;
	log_[0] = 0; nlog = 0;
	getcontext(&uc_fn); uc_fn.uc_stack.ss_sp = stack_; uc_fn.uc_stack.ss_size = 1 << 20; uc_fn.uc_link = &uc_main;
	makecontext(&uc_fn, tramp, 0); swapcontext(&uc_main, &uc_fn);
	ftune = 0;	/* one shot, cleared by the caller */
	memcpy(blk[4], blk[5], 16);
}
static double ev(void) { return blk[4][2] * (blk[4][1] / 1024.0) * (blk[4][3] / 1024.0); }
static int pause_s;	/* session start: 1 = after a short pause, 2 = after a long one, 0 = kept exposure only */
static void scene(const char *n, uint32_t it, uint32_t ag, uint32_t dg, double lines, int old, int max_white, int max_settle)
{
	static const uint32_t step[5] = { 154, 51, 4, 1024, 512 }, tol[4] = { 1126, 922, 3, 3 };
	double d[4];
	int i, white = 0, dark = 0, settle = 0;

	memset(blk, 0, sizeof(blk)); memset(tisp_ae_ctrls, 0, sizeof(tisp_ae_ctrls)); memset(tiziano_gib_config_line, 0, sizeof(tiziano_gib_config_line));
	blk[13][0] = 10; blk[15][0] = 1; blk[16][0] = 128; tgv = TARGET;
	blk[0][0] = 1121; blk[0][2] = 1121; blk[0][3] = 16 << 10; blk[0][4] = 4 << 10; blk[0][8] = 1;
	memcpy(blk[10], step, sizeof(step)); memcpy(blk[12], tol, sizeof(tol));
	T21_WORDS(min_it)[0] = 1; T21_WORDS(min_ag)[0] = 1024; T21_WORDS(ae_switch_night_mode)[0] = 1; T21_WORDS(trig_cal)[0] = 0;
	blk[6][0] = TARGET; blk[4][1] = dg; blk[4][2] = it; blk[4][3] = ag;
	ftune = 1;
	memset(&t21_ae_start, 0, sizeof(t21_ae_start));
	if (!old)
		tx_isp_ae_start_arm(&t21_ae_start, 4);
	t21_ae_start.quick = pause_s == 1;
	if (!old && pause_s && tx_isp_ae_start_probe(&t21_ae_start, 1121, T21_AES_PROBE, it * (ag >> 10) * (dg >> 10))) {
		blk[4][1] = 1024; blk[4][2] = 1121; blk[4][3] = T21_AES_PROBE << 10;
	}
	d[0] = d[1] = d[2] = d[3] = ev();
	for (i = 1; i <= 90; i++) {
		double e = d[0] / lines * TARGET;
		uint32_t mean = e > 230 ? 230 : e < 1 ? 1 : (uint32_t)(e + 0.5);

		if (pause_s == 2 && i < 3)
			mean = i;	/* .24: the first picture is black */

		white += mean >= T21_AES_CLIP;
		dark += mean < TARGET / 3 && !(pause_s == 2 && i < 3);
		if (mean > TARGET * 5 / 4 || mean < TARGET * 4 / 5)
			settle = i;
		d[0] = d[1]; d[1] = d[2]; d[2] = d[3];
		run1(mean);
		d[3] = ev();
	}
	printf("%-16s %s white %2d dark %2d settled at %2d (EV %.0f of %.0f)\n", n, old ? "stock law" : "new", white, dark, settle + 1, ev(), lines);
	if (white > max_white || dark || settle >= max_settle) {
		printf("FAIL: %s: at most %d white, 0 dark, settled by %d\n", n, max_white, max_settle);
		bad = 1;
	}
}
int main(int argc, char **argv)
{
	int old = argc > 1;

	(void)argv;
	stack_ = mmap(0, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
	scene("same scene", 500, 1024, 1024, 500, old, 0, 1);
	scene("2.5 x brighter", 1121, 4096, 1024, 1794, old, 0, 6);
	scene("12 x brighter", 1121, 4096, 1024, 373, old, 4, 10);
	scene("60 x brighter", 1121, 16384, 4096, 1196, old, 8, 14);
	pause_s = 1;
	scene("still dark, 2 s", 1121, 16384, 4096, 1121 * 64, old, 0, 1);
	scene("60 x, 2 s", 1121, 16384, 4096, 1196, old, 4, 10);
	pause_s = 2;
	scene("60 x, 30 s", 1121, 16384, 4096, 1196, old, 0, 8);
	scene("20 x, 30 s", 1121, 16384, 4096, 3600, old, 0, 8);
	return bad;
}
