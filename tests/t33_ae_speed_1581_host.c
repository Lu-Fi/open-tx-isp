/* SPDX-License-Identifier: GPL-2.0 */
/*
 * openimp #1581: T33 ae_speed 5 (fast fall) in the real T33 AE flow (tx_isp_t33_aealg.h t33_ae_calc ->
 * t33_aec_cp_alg -> t33_ae_tune) with the driver hook header tx_isp_t32_aespeed.h (host shim
 * t33_aespeed_shim/), on the cv2005 PRJ008 bin (T33_IQ_BIN; without it: SKIP).
 * Model sensor: zone luma = scene x exposure, clipped at 4000, the exposure shows lat AE runs after it was allocated
 * (2 and 4, or T33_AE_LAT; the predictor runs with ae_speed_lat = lat - 1); light steps 4.5 % -> 88 % -> 4.5 % of the scene (EV ratio ~19 as the box step 15 <-> 88 % with its clipping).
 * Prints "trace <mode> <hash>" of the per-frame allocation (check_t33_ae_speed_1581.sh compares ae_speed 0 of this
 * build with the build without the hook header: bit-identical), and per mode the step-up t90 (runs) and the EV dip
 * below the settled value after the step up (%).  Checks: sets 0 / 1 keep the vendor floor 0.75, set 5 reaches the
 * floor 0.5 and never goes below it, its dip stays within 10 %, the down step is the vendor's, no up step above 1.25x;
 * at lat 2 (the vendor does not dip, as in the box) set 5 is faster than 0 and 1.  The camera's latency is measured
 * in the box (ae_speed_lat).
 */
#define TX_ISP_T33
#ifdef T33_WITH_HOOK
#include "tx_isp_t32_aespeed.h"	/* -I t33_aespeed_shim -I driver/t32 */
#endif
#include <math.h>
#define main t33_ae_test_main
#include "tx_isp_t33_ae_test.c"
#undef main

#define NF 600
static double trace[NF];

static int run(int mode, u32 lat, double *t90, double *dip, double *t90dn, double *minf, unsigned long long *hash)
{
	static struct t32_aec a;
	struct t33_ae_front f = { 0, 0, 0, 0 };
	struct t32_stats_write w[8];
	u8 S[232] = { 0 }, info[64] = { 0 };
	u32 off, len, k, i, bytes = sizeof(bin);
	double line[16], scene, start, fin, lo;
	int up_at = 200, dn_at = 400, ok = 1;
	const double lo_s = getenv("T33_AE_LO") ? atof(getenv("T33_AE_LO")) : 0.045;	/* box r1218c: EV ratio ~19 */

#ifdef T33_WITH_HOOK
	t32_ae_speed_mode = mode;
	t32_ae_speed_lat = lat > 1 ? lat - 1 : 1;	/* the bank's exposure (x_now) is the command of the run before */
	memset(t32_ae_speed_st, 0, sizeof(t32_ae_speed_st));
	memset(t32_ae_pred_st, 0, sizeof(t32_ae_pred_st));
	memset(t33_ae_speed_ff, 0, sizeof(t33_ae_speed_ff));
#else
	if (mode)
		return 0;
#endif
	off = t32_iq_section(bin, bytes, 1, &len);
	if (!off || len < T32_AEI_T_BYTES)
		return -1;
	memset(&a, 0, sizeof(a));
	a.b.T = calloc(1, T32_AEI_T_BYTES); a.b.ctx = calloc(1, T32_AEI_CTX_BYTES);
	a.b.B = calloc(1, T32_AEI_B_BYTES); a.b.R = calloc(1, T32_AEI_R_BYTES);
	a.b.D = calloc(1, T32_AEI_D_BYTES); a.b.C = calloc(1, T32_AEI_C_BYTES);
	a.hist = calloc(1, T32_AEC_HIST_BYTES); a.comp = calloc(1, T32_AEC_COMP_BYTES);
	a.lum = calloc(1, T32_AEC_HIST_BYTES);
	memcpy(a.b.T, bin + off, T32_AEI_T_BYTES);
	t32_wr16(S, 0, 1106); t32_wr16(S, 2, 1320);
	t32_wr32(S, 36, 5 << 16);
	t32_wr32(S, 56, 0x1e0001); t32_wr32(S, 60, 0x10001); t32_wr32(S, 64, 0x1e0001);
	t32_wr32(S, 68, 1); t32_wr32(S, 72, 1310);
	S[116] = 2; S[117] = 2; S[123] = 1;
	t32_ae_state_tmpl(a.b.R);
	t32_wr32(info, 0, 1920); t32_wr32(info, 4, 1080); t32_wr32(info, 12, 25 << 16 | 1);
	if (t32_ae_ctx_init(0, &a.b, S, info, 1, &iops, w) < 0)
		return -1;
	a.S = S; a.dcw = 1; a.ops = &hops;
	t32_aec_bind(&a);
	t33_ae_set_start_param(&a, T33_AE_FST_IT, T33_AE_FST_AG, T33_AE_FST_DG, T33_AE_FST_EV);
	t33_ae_zone_sizes(&a);
	for (i = 0; i < 16; i++)
		line[i] = 1320;
	*hash = 1469598103934665603ULL;
	*minf = 1;
	for (k = 0; k < NF; k++) {
		double ev = line[(k + 16 - lat) & 15], l, out;
		u32 s, alloc;

		scene = k < (u32)up_at ? lo_s : k < (u32)dn_at ? 0.88 : lo_s;
		l = ev * scene * 0.6;
		s = (u32)(l > 4000 ? 4000 : l) * 64 * 36 / 3;
		f.zidx = f.hidx = k & 3;
		fill(k & 3, s, 0, 0, k & 0xffff, (u32)(l > 4000 ? 255 : l / 16), 100000);
		t33_ae_frame(&a, &f, zb, hb);
		t33_ae_calc(&a, &f, f.zbad, f.hbad);
		alloc = t32_ld32(a.b.R, 576);
		out = (double)alloc * t32_ld32(a.b.R, 580) / 1024.0 * t32_ld32(a.b.R, 588) / 1024.0;
		if (out < 1)
			out = line[(k + 15) & 15];
		if (k && out > trace[k - 1] * 1.26 + 0.01)
			ok = 0;	/* up step above 1.25x */
		if (k && out > 1.01 && out / trace[k - 1] < *minf)
			*minf = out / trace[k - 1];	/* the deepest fall run */
		trace[k] = out;
		line[k & 15] = out;
		*hash = (*hash ^ alloc ^ (u64)t32_ld32(a.b.R, 580) << 20 ^ (u64)t32_ld32(a.b.R, 588) << 40) * 1099511628211ULL;
	}
	/* step up (EV falls) at up_at: t90 in the log domain, dip below the settled EV (mean of the last 30 frames) */
	start = trace[up_at - 1];
	for (fin = 0, i = dn_at - 30; i < (u32)dn_at; i++)
		fin += trace[i] / 30;
	*t90 = dn_at - up_at;
	for (i = up_at; i < (u32)dn_at; i++)
		if (log(trace[i] / start) <= 0.9 * log(fin / start)) {
			*t90 = i - up_at;
			break;
		}
	for (lo = fin, i = up_at; i < (u32)dn_at; i++)
		if (trace[i] < lo)
			lo = trace[i];
	*dip = 100.0 * (1 - lo / fin);
	/* step down (EV rises) at dn_at */
	start = trace[dn_at - 1];
	for (fin = 0, i = NF - 30; i < NF; i++)
		fin += trace[i] / 30;
	*t90dn = NF - dn_at;
	for (i = dn_at; i < NF; i++)
		if (log(trace[i] / start) >= 0.9 * log(fin / start)) {
			*t90dn = i - dn_at;
			break;
		}
	free(a.b.T); free(a.b.ctx); free(a.b.B); free(a.b.R); free(a.b.D); free(a.b.C);
	free(a.hist); free(a.comp); free(a.lum);
	return ok;
}

static int sweep(u32 lat, int speed)
{
	double t90[6] = { 0 }, dip[6] = { 0 }, dn[6] = { 0 }, minf[6] = { 0 };
	unsigned long long h[6] = { 0 };
	int m, ok[6] = { 0 }, b0 = bad;

	for (m = 0; m <= 5; m++) {
		ok[m] = run(m, lat, &t90[m], &dip[m], &dn[m], &minf[m], &h[m]);
#ifdef T33_WITH_HOOK
		printf("lat %u trace %d %016llx  step up t90 %.0f runs, dip %.1f %%, deepest fall run %.3f; step down t90 %.0f runs%s\n",
		       lat, m, h[m], t90[m], dip[m], minf[m], dn[m], ok[m] == 1 ? "" : " (up step above 1.25x)");
#else
		printf("lat %u trace %d %016llx\n", lat, m, h[m]);
		(void)ok; (void)speed;
		return 0;
#endif
	}
	CHECK(ok[0] == 1 && ok[1] == 1 && ok[5] == 1);
	CHECK(minf[0] >= 0.74 && minf[1] >= 0.74);	/* vendor floor 0.75 */
	CHECK(minf[5] < 0.51 && minf[5] >= 0.49);	/* set 5: floor 0.5 reached, never below */
	CHECK(dip[5] <= 10.0);				/* the "EV beyond the final value" band */
	CHECK(dn[5] <= dn[0] + 1);			/* the rise is the vendor's */
	if (speed)	/* a latency at which the vendor does not dip (as in the box, r1218c): set 5 faster than 0 and 1 */
		CHECK(t90[5] < t90[0] && t90[5] < t90[1]);
	return bad != b0;
}

int main(void)
{
	const char *bp = getenv("T33_IQ_BIN");
	FILE *fp;

	if (!bp || !(fp = fopen(bp, "rb"))) {
		printf("t33_ae_speed_1581_host: SKIP (no T33_IQ_BIN)\n");
		return 0;
	}
	if (fread(bin, 1, sizeof(bin), fp) < 0x1000) {
		fclose(fp);
		return 1;
	}
	fclose(fp);
	if (getenv("T33_AE_LAT")) {
		sweep((u32)atoi(getenv("T33_AE_LAT")), 0);
	} else {
		sweep(2, 1);	/* vendor without dip: the speed row */
		sweep(4, 0);	/* a long loop delay (vendor dips 40 %): the dip row */
	}
	printf("t33_ae_speed_1581_host: %s\n", bad ? "FAIL" : "ok");
	return bad ? 1 : 0;
}
