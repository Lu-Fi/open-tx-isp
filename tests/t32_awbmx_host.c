// SPDX-License-Identifier: GPL-2.0
/*
 * openimp #1342: phase 5 of the T32 AWB colour temperature detection (candidate refinement) with MXU2
 * (t32_awb_ct_detect_refine_mx, MXU2 lane model of tx_isp_t32_mxu2.h) against the scalar port
 * (t32_awb_ct_detect_refine, oracle-checked against the vendor C): return code and every byte of the AWB
 * parameters and run state must match.  Cases: grids 1 x 1 .. 32 x 32 (every cols & 3 tail), out_shift 0 .. 15
 * (0 = the vendor's wrapped rounding term), radius / tolerance / pass limits from 0 to huge, zone statistics
 * clustered around the candidate points or random over the whole 32 bit range (sums wrap), empty points,
 * grids over 32 and pass limits over 65534 (refused).  The chain with the MXU2 flag (t32_awb_ct_detect, d->mx) is
 * checked against the vendor C by the oracles t32_awbfmx_oracle / t32_awbctmx_oracle.  Phase 11 (the weighted sums,
 * openimp #1322): t32_awb_ct_detect_sums_mx against t32_awb_ct_detect_sums on the same blocks, the whole working set
 * compared.  Exit 0 = equal.  The device runs the same comparison as its selftest.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "t32_oracle_env.h"
#include "tx_isp_t32_awbdet.h"

static struct t32_awb_par p0, p1;
static struct t32_awb_state s0, s1;
static u32 rs = 0x1342u;

static u32 rnd(void)
{
	rs ^= rs << 13;
	rs ^= rs >> 17;
	rs ^= rs << 5;
	return rs;
}

static void gen(u32 c)
{
	u32 i, rows, cols, os, spread = 1u << (rnd() % 12), kind = c % 4;

	for (i = 0; i < sizeof(p0.raw); i++)
		p0.raw[i] = (u8)rnd();
	for (i = 0; i < sizeof(s0.raw); i++)
		s0.raw[i] = (u8)rnd();
	rows = 1 + rnd() % 32;
	cols = c < 32 ? 1 + c : 1 + rnd() % 32;
	if (c % 97 == 5)
		rows = 33;
	if (c % 89 == 7)
		cols = 33 + rnd() % 3;
	os = c % 16;
	p0.zones_h = (u16)rows;
	p0.zones_w = (u16)cols;
	p0.out_shift = (u16)(os | (rnd() % 5 == 0 ? 0x20u : 0));	/* the shift is used & 31 */
	p0.cand_r2 = kind == 0 ? rnd() : rnd() % (1u + (rnd() % 3 ? 4000 : 400000));
	p0.cand_tol = rnd() % 6 ? rnd() % 8 : rnd();
	p0.cand_iter = c % 53 == 3 ? 0xffff : rnd() % 6 ? rnd() % 8 : rnd() % 0xffff;
	if (c % 61 == 1)
		p0.cand_iter = 0xfffe;
	for (i = 0; i < 60; i++) {
		u32 r = 100 + rnd() % 3000, b = 100 + rnd() % 3000;

		s0.pt_r[i] = (rnd() % 7) ? r : 0;
		s0.pt_b[i] = (rnd() % 7) ? b : 0;
		if (kind == 3) {
			s0.pt_r[i] = rnd();
			s0.pt_b[i] = rnd();
		}
	}
	for (i = 0; i < 1024; i++) {
		u32 k = rnd() % 60, r, b;

		if (kind == 1 || kind == 3) {
			r = rnd();
			b = rnd();
		} else {
			r = ((s0.pt_r[k] + rnd() % (2 * spread + 1) - spread) << (os & 31)) + rnd() % (1u << (os & 31));
			b = ((s0.pt_b[k] + rnd() % (2 * spread + 1) - spread) << (os & 31)) + rnd() % (1u << (os & 31));
		}
		s0.zstat[0][0][i] = r;
		s0.zstat[0][1][i] = b;
	}
	p1 = p0;
	s1 = s0;
}

static int cmp(const char *what, u32 c, int r0, int r1)
{
	u32 i;

	if (r0 == r1 && !memcmp(&p0, &p1, sizeof(p0)) && !memcmp(&s0, &s1, sizeof(s0)))
		return 0;
	printf("t32_awbmx: %s case %u: rc %d / %d", what, c, r0, r1);
	for (i = 0; i < 60; i++)
		if (s0.pt_r[i] != s1.pt_r[i] || s0.pt_b[i] != s1.pt_b[i] || s0.pt_n[i] != s1.pt_n[i]) {
			printf(", point %u: %u,%u n %u / %u,%u n %u", i, s0.pt_r[i], s0.pt_b[i], s0.pt_n[i], s1.pt_r[i],
			       s1.pt_b[i], s1.pt_n[i]);
			break;
		}
	printf("\n");
	return 1;
}

int main(void)
{
	const char *e = getenv("T32_AWBMX_N");
	u32 n = e ? (u32)atoi(e) : 4000, c, bad = 0, refused = 0, moved = 0, sums = 0, i;

	for (c = 0; c < n && bad < 5; c++) {
		static struct t32_awb_state s;
		int r0, r1;

		gen(c);
		s = s0;
		r0 = t32_awb_ct_detect_refine(&(struct t32_awb){ &p0, &s0, NULL });
		r1 = t32_awb_ct_detect_refine_mx(&(struct t32_awb){ &p1, &s1, NULL });
		refused += r0 < 0;
		for (i = 0; i < 60; i++)
			moved += s0.pt_n[i] != s.pt_n[i] || s0.pt_r[i] != s.pt_r[i];
		bad += cmp("refine", c, r0, r1);
		/* phase 11 (weighted sums) on the same random blocks: lane sums, totals, valid[0], return code */
		{
			static struct t32_awb_ctd d0, d1;
			u32 v0[2] = { 7, 7 }, v1[2] = { 7, 7 };

			if (c % 5 == 0) {	/* shifts the bins use, grids within 32 */
				p0.fp_shift = p1.fp_shift = (u16)(rnd() % 20);
				p0.out_shift = p1.out_shift = (u16)(rnd() % 16);
			}
			memset(&d0, 0x5a, sizeof(d0));
			memset(&d1, 0x5a, sizeof(d1));
			r0 = t32_awb_ct_detect_sums(&(struct t32_awb){ &p0, &s0, NULL }, &d0, v0);
			r1 = t32_awb_ct_detect_sums_mx(&(struct t32_awb){ &p1, &s1, NULL }, &d1, v1);
			sums += r0 == 0;
			if (memcmp(&d0, &d1, sizeof(d0)) || v0[0] != v1[0] || v0[1] != v1[1]) {
				printf("t32_awbmx: sums case %u: sw %u / %u sr %u / %u sb %u / %u\n", c, d0.sw, d1.sw, d0.sr, d1.sr,
				       d0.sb, d1.sb);
				bad++;
			}
			bad += cmp("sums", c, r0, r1);
		}
	}
	/* the drivers' selftest (lane model here) on a few live-like parameter blocks */
	for (c = 0; c < 4; c++) {
		static struct t32_awb_par live;

		gen(c);
		live = p0;
		live.out_shift = (u16)(c * 4);
		if (!t32_awb_refine_mx_selftest(&live, &p0, &p1, &s0, &s1, NULL, NULL)) {
			printf("t32_awbmx: selftest %u failed\n", c);
			bad++;
		}
		{
			static struct t32_awb_ctd d;

			if (!t32_awb_sums_mx_selftest(&live, &p0, &s0, &d, NULL, NULL)) {
				printf("t32_awbmx: sums selftest %u failed\n", c);
				bad++;
			}
		}
	}
	printf("t32_awbmx: %u refine + sums cases (%u refused, %u points moved or counted, %u non-zero sums), %u mismatches\n", n,
	       refused, moved, sums, bad);
	return bad != 0;
}
