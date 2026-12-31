/* Host test (source guard), openimp #2699: a T21 streamer restart in night mode starts every block on the day bank, as the
 * stock module does (tiziano_ae_init takes the gain cap and the anti-flicker table from the running bank), and then goes
 * through the day / night switch once all blocks and the event queue are up.  Each check must fail on its mutant.
 * Usage: t21_night_reinit_host_test <path to tx_isp_t21_recovered.c> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DAY	"\tmemcpy(tparams, tparams_day, 0x15380);\n\tmemset(custom_eff"
#define NIGHT	"\tif (day_night == 1)\t/* streamer restart at night"
#define SWITCH	"\n\t\ttisp_day_or_night_s_ctrl(1);\n"
#define MONO	"\tif (day_night)\t\t/* streamer restart at night: mono clip, CSC state follows */\n\t\tt21_csc_isr_mode(1);"

static const char *const before[] = {	/* all of them run before the switch */
	DAY, MONO, "\ttiziano_ae_init(sensor_h", "\ttiziano_awb_init(", "\ttiziano_gamma_init();", "\ttiziano_lsc_init();",
	"\ttiziano_ccm_init();", "\ttiziano_dmsc_init();", "\ttiziano_sharpen_init();", "\ttiziano_sdns_init();",
	"\ttiziano_mdns_init(", "\ttiziano_dpc_init();", "\ttiziano_defog_init(", "\ttiziano_adr_init(", "\ttiziano_af_init(",
	"\ttisp_event_init();", "\ttisp_event_set_cb(7,",
};

static int check(const char *s)
{
	const char *f = strstr(s, "\tmemset(tispinfo, 0, 0x50);"), *e, *n, *w;
	size_t i;

	if (!f || !(e = strstr(f, "\n}\n")))
		return 100;
	n = strstr(f, NIGHT);
	if (!n || n > e)
		return 1;
	w = strstr(n, SWITCH);
	if (!w || w != strchr(n, '\n'))
		return 2;
	for (i = 0; i < sizeof(before) / sizeof(before[0]); i++) {
		const char *b = strstr(f, before[i]);

		if (!b || b > n)
			return 3 + (int)i;
	}
	return 0;
}

static char *swap(const char *s, const char *a, const char *b)
{
	const char *f = strstr(s, "\tmemset(tispinfo, 0, 0x50);"), *p = f ? strstr(f, a) : NULL;
	char *o;

	if (!p)
		return NULL;
	o = calloc(strlen(s) + strlen(b) + 1, 1);
	memcpy(o, s, p - s);
	strcat(o, b);
	strcat(o, p + strlen(a));
	return o;
}

int main(int argc, char **argv)
{
	static const char *const mut[][2] = {
		{ "\tmemcpy(tparams, tparams_day, 0x15380);", "\tmemcpy(tparams, day_night ? tparams_night : tparams_day, 0x15380);" },
		{ SWITCH, "\n\t\t;\n" },
		{ "\ttiziano_ae_init(sensor_h", "\tif (day_night == 1)\t/* streamer restart at night */\n\t\ttisp_day_or_night_s_ctrl(1);\n\ttiziano_ae_init(sensor_h" },
		{ "\t\tt21_csc_isr_mode(1);", "\t\t;" },
	};
	FILE *f = fopen(argc > 1 ? argv[1] : "../driver/t21/tx_isp_t21_recovered.c", "r");
	int bad, surv = 0;
	size_t i;
	long n;
	char *s;

	if (!f) { puts("FAIL (open)"); return 1; }
	fseek(f, 0, SEEK_END); n = ftell(f); rewind(f);
	s = calloc(n + 1, 1);
	if (fread(s, 1, n, f) != (size_t)n) { puts("FAIL (read)"); return 1; }
	bad = check(s);
	for (i = 0; !bad && i < sizeof(mut) / sizeof(mut[0]); i++) {
		char *m = swap(s, mut[i][0], mut[i][1]);

		if (!m || !check(m)) { printf("mutant %d %s\n", (int)i, m ? "survived" : "did not apply"); surv++; }
		free(m);
	}
	printf("%s (%d, %d)\n", bad || surv ? "FAIL" : "ok", bad, surv);
	return bad || surv;
}
