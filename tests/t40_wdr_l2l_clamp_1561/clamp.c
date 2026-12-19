// SPDX-License-Identifier: GPL-2.0
/*
 * t40_wdr_l2l_clamp_1561: the beyond-vendor clamp of driver/t40/tx_isp_t40_wdr_fusion.h (openimp #1561, user OK
 * 2026-12-19): a tuning value p[0x310c] & 0x7f of 70..127 gives exactly the fusion result of 15 (the vendor reads
 * fops pointers / AE state there); 0..69 are left alone (vendor-equal, proven by t40_wdr_fusion_1550 against frozen
 * vendor results).  Reuses the records of the t40_wdr_fusion_1550 host guard.
 */
#define main t40_wdr_fusion_1550_main
#include "../t40_wdr_fusion_1550/host.c"
#undef main

/* the record after the call, without the input byte itself (+0x310c) and its raw register mirror (+0x3084) */
static int same_out(struct rec *a, struct rec *b)
{
	unsigned int i;

	for (i = 0; i < REC; i++)
		if (i != 0x310c && i != 0x3084 && i != 0x3085 && a->p[i] != b->p[i])
			return 0;
	return 1;
}

int main(int argc, char **argv)
{
	static struct rec r, c;
	unsigned int k, bad = 0, same = 0, n = 0;
	char line[64];
	FILE *f = fopen(argc > 1 ? argv[1] : "expected.txt", "r");

	if (!f) {
		perror("expected");
		return 2;
	}
	for (k = 0; k < 600 && fgets(line, sizeof(line), f); k++) {
		u8 hi, v;

		if (line[0] == '-')
			continue;	/* the vendor divides by zero in this record (x86 traps): not run */
		gen(&r, k);
		hi = r.p[0x310c] & 0x80;
		v = (u8)(70 + k % 58);
		memcpy(&c, &r, sizeof(r));
		r.p[0x310c] = (u8)(v | hi);
		c.p[0x310c] = (u8)(15 | hi);
		(void)run(&r);
		(void)run(&c);
		n++;
		if (!same_out(&r, &c) && bad++ < 5)
			printf("case %u: value %u differs from 15\n", k, v);
		/* control: 0..69 are not clamped (16 differs from 15 in most cases) */
		gen(&r, k);
		memcpy(&c, &r, sizeof(r));
		r.p[0x310c] = (u8)(16 | hi);
		c.p[0x310c] = (u8)(15 | hi);
		(void)run(&r);
		(void)run(&c);
		same += same_out(&r, &c);
	}
	fclose(f);
	printf("t40_wdr_l2l_clamp_1561: %u cases, %u differ from the clamp value, control 16==15 in %u\n", n, bad, same);
	return bad || n < 300 || same > n / 2 ? 1 : 0;
}
