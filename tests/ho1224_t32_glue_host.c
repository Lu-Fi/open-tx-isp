/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Hand oracles (openimp #1820) for small T32 / T33 glue functions of our own (tools/ko_emu/t3x_alias.tsv NOVENDOR):
 *   UNIT_MX    awbc_mx_set          driver/t32/tx_isp_t32_awbc.c (with / without CONFIG_MIPS), driver/t33/tx_isp_t33_awbc.c
 *   UNIT_REC   awbc_recover         driver/t32/tx_isp_t32_awbc.c, through the real t32_awb_recover_step
 *   UNIT_PROC  t32_core_proc_exit   driver/t32/tx_isp_t32_core.c (T32 and -DTX_ISP_T33)
 *   UNIT_FLK   t32_flk_frame        driver/t32/tx_isp_t32_flkplus.c, through the real driver/common/tx_isp_flicker.h
 *   UNIT_OSD   t33_osd_r11e_printf, t33_msca_scaler_level_set_nl   driver/t33/tx_isp_t33_osd.c
 * The bodies are cut out of the driver source by check_ho1224_t32_glue.sh (HO_FUNCS) and compared with the model
 * written here on random and edge states.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <stdbool.h>
#include <errno.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

static int fails;
#define CHECK(c, ...) do { if (!(c)) { if (fails < 20) { printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } fails++; } } while (0)
static u64 rs = 0x1224a11ce5eed001ULL;
static u32 rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (u32)(rs >> 11); }
#define ACCESS_ONCE(x) (x)
#define READ_ONCE(x) (x)

/* ------------------------------------------------------------------------------------------------------------ */
#ifdef UNIT_MX
struct t32_awb_par { u8 x[100]; };
struct t32_awb_state { u8 y[300]; };
struct t32_awb_ctd { u32 pad0; u32 mx; void (*mx_begin)(void); void (*mx_end)(void); u32 pad1; };
#include HO_DEFS	/* T32_AWB_MX_ON from tx_isp_t32_awbdet.h */
static struct { struct { struct t32_awb_par *par; } a; } ai;
static struct t32_awb_ctd *ctd;
static unsigned int awb_mxu;
static bool mx_tested, mx_ok;
static struct { u32 mx, mx_fail; } MXSTATS;
static int printed, mxu_begin_arg = -1, mxu_begins, mxu_ends;
#define isp_printf(lvl, ...) (printed++, 0)
static void kernel_mxu_begin_partial(unsigned int n) { mxu_begin_arg = (int)n; mxu_begins++; }
static void kernel_mxu_end(void) { mxu_ends++; }

static void *vm[2]; static size_t vmsz[2]; static int nvm, vm_fail, nfree, freed_live;
static void *vmalloc(size_t n) { int i = nvm++; if (i > 1) { fails++; return NULL; } vmsz[i] = n; vm[i] = (vm_fail >> i) & 1 ? NULL : malloc(n); return vm[i]; }
static void vfree(void *p) { int i; nfree++; for (i = 0; i < 2; i++) if (p && p == vm[i]) { free(p); vm[i] = NULL; freed_live++; } }
static int st_ret[2], st_calls[2], st_bad;
static void (*seen_b)(void), (*seen_e)(void);
static int t32_awb_refine_mx_selftest(struct t32_awb_par *par, struct t32_awb_par *p0, struct t32_awb_par *p1, struct t32_awb_state *s0,
				      struct t32_awb_state *s1, void (*b)(void), void (*e)(void))
{
	st_calls[0]++;
	if (par != ai.a.par || (void *)p0 != vm[0] || p1 != p0 + 1 || (void *)s0 != vm[1] || s1 != s0 + 1 || !vm[0] || !vm[1] || st_calls[1])
		st_bad++;
	seen_b = b; seen_e = e;
	return st_ret[0];
}
static int t32_awb_sums_mx_selftest(struct t32_awb_par *par, struct t32_awb_par *p, struct t32_awb_state *s, struct t32_awb_ctd *d,
				    void (*b)(void), void (*e)(void))
{
	st_calls[1]++;
	if (par != ai.a.par || (void *)p != vm[0] || (void *)s != vm[1] || d != ctd || !vm[0] || !vm[1] || b != seen_b || e != seen_e || st_calls[0] != 1)
		st_bad++;
	return st_ret[1];
}
#include HO_FUNCS
#ifndef MX_NULL_HOOKS
#define MX_NULL_HOOKS 0
#endif
static void marker(void) { }

static void test(int rounds)
{
	static struct t32_awb_par par;
	int r, ran = 0, pass = 0;

	ai.a.par = &par;
	for (r = 0; r < rounds; r++) {
		struct t32_awb_ctd c, c0;
		bool tested0, ok0, want_ok;
		u32 mx0, fail0;
		int enabled, runs;

		memset(&c, 0, sizeof(c)); c.pad0 = rnd(); c.pad1 = rnd(); c.mx = rnd() & 1 ? T32_AWB_MX_ON : rnd();
		c.mx_begin = rnd() & 1 ? marker : NULL; c.mx_end = rnd() & 1 ? marker : NULL; c0 = c; ctd = &c;
		awb_mxu = r % 5 == 0 ? 0 : r % 5 == 1 ? rnd() | 1 : 1;
		mx_tested = tested0 = rnd() % 3 == 0; mx_ok = ok0 = rnd() & 1;
		MXSTATS.mx = mx0 = rnd(); MXSTATS.mx_fail = fail0 = rnd();
		printed = nvm = nfree = freed_live = st_calls[0] = st_calls[1] = st_bad = 0; vm[0] = vm[1] = NULL;
		vm_fail = r % 7 == 0 ? 1 + rnd() % 3 : 0; st_ret[0] = rnd() % 4 != 0; st_ret[1] = rnd() % 4 != 0;
		if (r % 11 == 3) { st_ret[0] = 5; st_ret[1] = -3; }	/* any nonzero answer is a pass */
		enabled = awb_mxu && !MX_NULL_HOOKS;
		runs = enabled && !tested0;
		want_ok = runs ? !vm_fail && st_ret[0] && st_ret[1] : ok0;
		awbc_mx_set();
		if (!enabled) {	/* off (or no MXU2 on this build): scalar, nothing else moves */
			CHECK(c.mx == 0 && c.mx_begin == c0.mx_begin && c.mx_end == c0.mx_end && mx_tested == tested0 && mx_ok == ok0 &&
			      MXSTATS.mx == mx0 && MXSTATS.mx_fail == fail0 && !nvm && !nfree && !st_calls[0] && !st_calls[1] && !printed, "mx_set r%d off", r);
		} else {
			ran += runs; pass += runs && want_ok;
			CHECK(mx_tested && mx_ok == want_ok, "mx_set r%d tested %d ok %d want %d", r, mx_tested, mx_ok, want_ok);
			CHECK(c.mx == (want_ok ? 0x4d585532u : 0) && MXSTATS.mx == (u32)want_ok, "mx_set r%d flag %#x stats %u", r, c.mx, MXSTATS.mx);
			CHECK(MXSTATS.mx_fail == fail0 + (u32)(runs && !want_ok) && printed == (runs && !want_ok), "mx_set r%d fail count / log", r);
			if (runs) {
				CHECK(nvm == 2 && vmsz[0] == 2 * sizeof(struct t32_awb_par) && vmsz[1] == 2 * sizeof(struct t32_awb_state), "mx_set r%d working sets", r);
				CHECK(nfree == 2 && freed_live == 2 - (vm_fail & 1) - (vm_fail >> 1) && !vm[0] && !vm[1], "mx_set r%d working sets not freed", r);
				CHECK(st_calls[0] == !vm_fail && st_calls[1] == (!vm_fail && st_ret[0]) && !st_bad, "mx_set r%d selftest calls %d %d bad %d", r, st_calls[0], st_calls[1], st_bad);
			} else {
				CHECK(!nvm && !nfree && !st_calls[0] && !st_calls[1], "mx_set r%d selftest ran again", r);
			}
			/* the hooks the detection calls around its MXU2 code: kernel_mxu_begin_partial(0) / kernel_mxu_end */
			CHECK(c.mx_begin && c.mx_end && c.mx_begin != marker && c.mx_end != marker, "mx_set r%d hooks", r);
			if (c.mx_begin && c.mx_end && c.mx_begin != marker && c.mx_end != marker) {
				mxu_begin_arg = -1; mxu_begins = mxu_ends = 0;
				c.mx_begin();
				CHECK(mxu_begins == 1 && mxu_begin_arg == 0 && !mxu_ends, "mx_set r%d begin hook", r);
				c.mx_end();
				CHECK(mxu_begins == 1 && mxu_ends == 1, "mx_set r%d end hook", r);
				if (runs && !vm_fail)
					CHECK(seen_b == c.mx_begin && seen_e == c.mx_end, "mx_set r%d selftest ran with other hooks", r);
			}
		}
		CHECK(c.pad0 == c0.pad0 && c.pad1 == c0.pad1, "mx_set r%d neighbours", r);
	}
	if (!MX_NULL_HOOKS)
		CHECK(ran > rounds / 5 && pass > rounds / 20, "mx_set coverage ran %d pass %d", ran, pass);
}
#endif

/* ------------------------------------------------------------------------------------------------------------ */
#ifdef UNIT_REC
#include "tx_isp_t32_awblong.h"	/* -I driver/t32 */
#include "tx_isp_t32_awb_plus.h"
unsigned int awb_recover, awb_recover_fired;
static struct { struct t32_awb a; } ai;
static struct { int rc, path; } proc;
#include HO_FUNCS

/* the rule as the driver had it in line before t32_awb_recover_step (openimp #1348), on its own copies */
static struct { u16 rr, rb, a0, a1; unsigned int cnt, armed, fired, calm, have; } M;
static void model(unsigned int n, int refused, int prc, int ppath, unsigned int cnt_a)
{
	u32 dr, db;

	if (!n || refused) { M.cnt = M.armed = 0; return; }
	if (!M.armed || (prc == 0 && ppath >= 3)) { M.rr = M.a0; M.rb = M.a1; M.armed = 1; M.cnt = 0; return; }
	dr = M.a0 > M.rr ? (u32)M.a0 - M.rr : (u32)M.rr - M.a0;
	db = M.a1 > M.rb ? (u32)M.a1 - M.rb : (u32)M.rb - M.a1;
	if (!((prc == 1 && cnt_a) || (dr + db > 24 && (prc == 1 || (prc == 0 && ppath == 2))))) { M.cnt = 0; return; }
	if (++M.cnt < n)
		return;
	if (prc == 1) M.calm = 0; else M.have = 0;
	M.rr = M.a0; M.rb = M.a1; M.cnt = 0; M.fired++;
}

static void test(int rounds)
{
	static struct t32_awb_par par;
	struct t32_awb_state *st = calloc(1, sizeof(*st));
	int r, fired_calm = 0, fired_have = 0, rearm = 0;
	unsigned int n = 0;
	u16 base0 = 500, base1 = 700;

	ai.a.par = &par; ai.a.st = st;
	memset(&M, 0, sizeof(M));
	for (r = 0; r < rounds * 8; r++) {
		int refused, f0 = (int)M.fired, c0 = (int)M.calm, h0 = (int)M.have, a0 = (int)M.armed;

		if (r % 97 == 0) n = (unsigned int)(rnd() % 5 == 0 ? 0 : 1 + rnd() % 4);
		if (r % 53 == 0) { base0 = (u16)(rnd() % 4 ? 300 + rnd() % 600 : rnd() % 2 ? 0 : 65535); base1 = (u16)(300 + rnd() % 600); }
		st->avg[0] = M.a0 = (u16)(base0 + rnd() % 30 - (base0 >= 30 ? rnd() % 30 : 0));
		st->avg[1] = M.a1 = (u16)(base1 + rnd() % 30 - rnd() % 30);
		if (rnd() % 6 == 0) { st->avg[0] = M.a0 = (u16)(M.rr + 12); st->avg[1] = M.a1 = (u16)(M.rb + 12 + rnd() % 2); }	/* at the threshold: 24 / 25 */
		proc.rc = (int)(rnd() % 8 ? rnd() % 2 : rnd() % 4) - (rnd() % 16 == 0);
		proc.path = (int)(rnd() % 5);
		par.lg_cnt_a = rnd() % 3 ? 0 : 1 + rnd() % 3;
		refused = rnd() % 12 == 0 ? (rnd() & 1 ? -1 : 1) : 0;
		if (rnd() % 4 == 0) { st->lg_calm = 1; M.calm = 1; }
		if (rnd() % 4 == 0) { st->lg_have = 1; M.have = 1; }
		awb_recover = n;
		model(n, refused, proc.rc, proc.path, par.lg_cnt_a);
		awbc_recover(refused);
		CHECK(rec_ref_r == M.rr && rec_ref_b == M.rb && rec_cnt == M.cnt && rec_armed == M.armed, "recover r%d state: ref %u %u cnt %u armed %u, want %u %u %u %u",
		      r, rec_ref_r, rec_ref_b, rec_cnt, rec_armed, M.rr, M.rb, M.cnt, M.armed);
		CHECK(awb_recover_fired == M.fired && (unsigned int)st->lg_calm == M.calm && (unsigned int)st->lg_have == M.have,
		      "recover r%d fired %u (want %u) calm %d have %d", r, awb_recover_fired, M.fired, (int)st->lg_calm, (int)st->lg_have);
		CHECK(st->avg[0] == M.a0 && st->avg[1] == M.a1, "recover r%d zone means written", r);
		if ((int)M.fired != f0) { fired_calm += c0 && !M.calm; fired_have += h0 && !M.have; }
		rearm += !a0 && M.armed;
	}
	CHECK(fired_calm > rounds / 200 && fired_have > rounds / 200 && rearm > rounds / 200, "recover coverage: calm %d have %d rearm %d", fired_calm, fired_have, rearm);
	free(st);
}
#endif

/* ------------------------------------------------------------------------------------------------------------ */
#ifdef UNIT_PROC
struct proc_dir_entry { int unused; };
static struct { struct proc_dir_entry *proc; } core;
static struct { int t; const char *name; struct proc_dir_entry *dir; } evs[16];
static int nev;
static void remove_proc_entry(const char *name, struct proc_dir_entry *dir) { if (nev < 16) { evs[nev].t = 1; evs[nev].name = name; evs[nev].dir = dir; } nev++; }
static void proc_remove(struct proc_dir_entry *dir) { if (nev < 16) { evs[nev].t = 2; evs[nev].dir = dir; evs[nev].name = ""; } nev++; }
static void t33_tisp_proc_exit(void) { if (nev < 16) { evs[nev].t = 3; evs[nev].name = ""; evs[nev].dir = core.proc; } nev++; }
#include HO_FUNCS
#ifdef TX_ISP_T33
#define T33N 1
#else
#define T33N 0
#endif
static void test(int rounds)
{
	static struct proc_dir_entry dir;
	int r;

	for (r = 0; r < 4; r++) {
		core.proc = r & 1 ? &dir : NULL; nev = 0;
		t32_core_proc_exit();
		/* T33: its own entries go first, while the directory is still there */
		if (T33N)
			CHECK(nev >= 1 && evs[0].t == 3 && evs[0].dir == (r & 1 ? &dir : NULL), "proc_exit r%d: T33 entries not removed first", r);
		if (r & 1) {
			CHECK(nev == 3 + T33N && evs[T33N].t == 1 && !strcmp(evs[T33N].name, "isp-m0") && evs[T33N].dir == &dir &&
			      evs[T33N + 1].t == 1 && !strcmp(evs[T33N + 1].name, "isp-w02") && evs[T33N + 1].dir == &dir &&
			      evs[T33N + 2].t == 2 && evs[T33N + 2].dir == &dir, "proc_exit r%d: entries / directory (%d calls)", r, nev);
			CHECK(core.proc == NULL, "proc_exit r%d: directory pointer kept", r);
			nev = 0;
			t32_core_proc_exit();	/* the error path of the init and the module exit may both run it */
			CHECK(nev == T33N && core.proc == NULL, "proc_exit r%d: second call removed again (%d calls)", r, nev);
		} else {
			CHECK(nev == T33N && core.proc == NULL, "proc_exit r%d: no directory, yet %d calls", r, nev);
		}
	}
	(void)rounds;
}
#endif

/* ------------------------------------------------------------------------------------------------------------ */
#ifdef UNIT_FLK
#include "tx_isp_flicker.h"	/* -I driver/common: the real detector and gates */
#include HO_TYPES	/* the unit's variables, cut from tx_isp_t32_flkplus.c */
#include HO_FUNCS

static u32 smp[TX_ISP_FLK_ZONES + 8];
static uint32_t zn[TX_ISP_FLK_ZONES + 8];
/* rolling 100 Hz bands (the scene of tests/flicker_plus_host.c) or a steady scene; samples are mean << 4 | fraction */
static void scene(int fr, int bands)
{
	int r, c;

	for (r = 0; r < 15; r++)
		for (c = 0; c < 15; c++) {
			int ph = (fr * 240 + r * 144) % 360;
			int s = !bands ? 0 : ph < 90 ? 10 : ph < 180 ? 0 : ph < 270 ? -10 : 0;

			zn[r * 15 + c] = (uint32_t)(300 + s + c);
			smp[r * 15 + c] = zn[r * 15 + c] << 4 | (rnd() & 15);
		}
}

static void test(int rounds)
{
	static struct tx_isp_flicker ref;	/* the real functions called directly, as the reference of the wiring */
	static const uint32_t para0[4] = TX_ISP_FLK_PARA_INIT;
	int i, ever = 0, r;
	unsigned int blind0;

	/* off: nothing runs, the gate is closed, nothing published */
	CHECK(t32_ae_flicker_detect == 0 && t32_antiflicker_auto == 0 && t32_antiflicker_auto_hold == 1500, "defaults");
	CHECK(t32_ae_flicker_para[0] == 20 && t32_ae_flicker_para[1] == 30 && t32_ae_flicker_para[2] == 14 && t32_ae_flicker_para[3] == 5, "parameter defaults");
	scene(0, 1);
	t32_flk_auto_run = 1; t32_flk_on = 7;
	t32_flk_frame(smp, 225, 50, 15 << 16 | 1);
	CHECK(t32_flk.on == 0 && t32_flk.runs == 0 && t32_flk_auto_run == 0 && t32_flk_on == 0 && t32_flk_blind_runs == 0, "off: detector ran / gate open");

	/* detector only: moving bands raise the flag (published), AUTO stays shut without antiflicker_auto */
	t32_ae_flicker_detect = 1;
	for (i = 0; i < 200; i++) {
		scene(i, 1);
		t32_flk_frame(smp, 225, 50, 15 << 16 | 1);
		tx_isp_flicker_frame(&ref, para0, zn, 225, 1, 1500);
		ever |= t32_flk.flag != 0;
		CHECK(!memcmp(&ref, &t32_flk, sizeof(ref)), "frame %d: detector state differs from the direct call (sample >> 4, parameters, hold)", i);
		CHECK(t32_flk_auto_run == 0 && t32_flk_on == 1, "frame %d: gate / on word", i);
		if (t32_flk.flag)
			CHECK(t32_flk.latch == 1500, "frame %d: hold %u", i, t32_flk.latch);
	}
	CHECK(ever && t32_flk.raised >= 1 && t32_flk.runs == 200, "moving bands never flagged (figure %u, runs %u)", t32_flk.figure, t32_flk.runs);

	/* AUTO alone runs the detector too; flicker known: on the grid; wrong grid size: frame left out, no stack read */
	t32_ae_flicker_detect = 0; t32_antiflicker_auto = 1;
	scene(200, 1);
	t32_flk_frame(smp, 225, 50, 15 << 16 | 1);
	tx_isp_flicker_frame(&ref, para0, zn, 225, 1, 1500);
	CHECK(!memcmp(&ref, &t32_flk, sizeof(ref)) && t32_flk.on == 1 && t32_flk_on == 1, "AUTO without ae_flicker_detect: detector off");
	CHECK(t32_flk_auto_run == 0 && (t32_flk.flag || t32_flk.latch), "AUTO short while flicker is known");
	t32_flk_frame(smp, 224, 50, 15 << 16 | 1);
	tx_isp_flicker_frame(&ref, para0, zn, 224, 1, 1500);
	CHECK(!memcmp(&ref, &t32_flk, sizeof(ref)) && t32_flk.skips == 1, "224 zones: not left out (skips %u)", t32_flk.skips);

	/* steady scene with a short hold: the flag falls, the latch runs out, AUTO opens - but never at a blind frame rate */
	t32_antiflicker_auto_hold = 40;
	t32_flk.latch = ref.latch = 40;
	for (i = 0; i < 400; i++) {
		scene(i, 0);
		t32_flk_frame(smp, 225, 50, 15 << 16 | 1);
		tx_isp_flicker_frame(&ref, para0, zn, 225, 1, 40);
		CHECK(!memcmp(&ref, &t32_flk, sizeof(ref)), "steady frame %d: state differs", i);
		CHECK(t32_flk_auto_run == (!t32_flk.flag && !t32_flk.latch), "steady frame %d: gate %d flag %u latch %u", i, t32_flk_auto_run, t32_flk.flag, t32_flk.latch);
	}
	CHECK(t32_flk_auto_run == 1 && t32_flk_blind_runs == 0, "AUTO did not reopen (flag %u latch %u) / blind %u", t32_flk.flag, t32_flk.latch, t32_flk_blind_runs);
	{
		static const unsigned int bl[][3] = { { 50, 25, 1 }, { 50, 20, 1 }, { 60, 30, 1 }, { 60, 15, 1 }, { 60, 30000, 1001 } };
		static const unsigned int ok[][3] = { { 50, 15, 1 }, { 50, 30, 1 }, { 60, 25, 1 }, { 0, 25, 1 }, { 50, 0, 1 }, { 50, 25, 0 }, { 60, 1001, 30000 } };
		unsigned int k;

		for (k = 0; k < sizeof(bl) / sizeof(bl[0]); k++) {
			blind0 = t32_flk_blind_runs;
			t32_flk_frame(smp, 225, bl[k][0], bl[k][1] << 16 | bl[k][2]);
			CHECK(t32_flk_auto_run == 0 && t32_flk_blind_runs == blind0 + 1 && t32_flk_on == 1, "blind %u Hz %u/%u: AUTO short", bl[k][0], bl[k][1], bl[k][2]);
		}
		for (k = 0; k < sizeof(ok) / sizeof(ok[0]); k++) {
			blind0 = t32_flk_blind_runs;
			t32_flk_frame(smp, 225, ok[k][0], ok[k][1] << 16 | ok[k][2]);
			CHECK(t32_flk_auto_run == 1 && t32_flk_blind_runs == blind0, "%u Hz %u/%u: AUTO shut / counted blind", ok[k][0], ok[k][1], ok[k][2]);
		}
		/* blind is counted only with AUTO on */
		t32_antiflicker_auto = 0; t32_ae_flicker_detect = 1; blind0 = t32_flk_blind_runs;
		t32_flk_frame(smp, 225, 50, 25 << 16 | 1);
		CHECK(t32_flk_auto_run == 0 && t32_flk_blind_runs == blind0, "detector only: blind counted / gate open");
	}
	/* random walk over the switches, parameters and rates against the direct calls */
	memset(&ref, 0, sizeof(ref)); memset(&t32_flk, 0, sizeof(t32_flk));
	for (r = 0; r < rounds; r++) {
		u32 hz = rnd() % 4 ? (rnd() & 1 ? 50 : 60) : rnd() % 1200, fps = rnd() % 4 ? (10 + rnd() % 21) << 16 | 1 : rnd();
		u32 nz = rnd() % 16 ? 225 : rnd() % 300;
		int bl, au;

		if (rnd() % 64 == 0) t32_ae_flicker_detect = (int)(rnd() % 3) - (rnd() % 8 == 0);
		if (rnd() % 64 == 0) t32_antiflicker_auto = (int)(rnd() % 3);
		if (rnd() % 200 == 0) t32_antiflicker_auto_hold = rnd() % 60;
		if (rnd() % 100 == 0) { t32_ae_flicker_para[0] = 5 + rnd() % 40; t32_ae_flicker_para[1] = rnd() % 60; t32_ae_flicker_para[2] = rnd() % 18; t32_ae_flicker_para[3] = rnd() % 14; }
		scene(r, (r / 300) & 1);
		au = t32_antiflicker_auto; blind0 = t32_flk_blind_runs;
		t32_flk_frame(smp, nz, hz, fps);
		tx_isp_flicker_frame(&ref, t32_ae_flicker_para, zn, nz, t32_ae_flicker_detect || au, t32_antiflicker_auto_hold);
		bl = au && tx_isp_flicker_blind(hz, fps >> 16, fps & 0xffff);
		CHECK(!memcmp(&ref, &t32_flk, sizeof(ref)), "walk %d: state differs", r);
		CHECK(t32_flk_blind_runs == blind0 + (unsigned int)bl && t32_flk_auto_run == (!bl && au && ref.on && !ref.latch && !ref.flag) && t32_flk_on == ref.on,
		      "walk %d: gate %d on %u blind %d", r, t32_flk_auto_run, t32_flk_on, bl);
	}
}
#endif

/* ------------------------------------------------------------------------------------------------------------ */
#ifdef UNIT_OSD
#include HO_DEFS	/* T33_OSD_CH from tx_isp_t33_osd.c */
typedef struct { int held, taken, bad; } spinlock_t;
static spinlock_t t33_attr_lock;
#define spin_lock_irqsave(l, fl) do { (fl) = 0x5a; if ((l)->held) (l)->bad++; (l)->held = 1; (l)->taken++; } while (0)
#define spin_unlock_irqrestore(l, fl) do { if ((fl) != 0x5a || !(l)->held) (l)->bad++; (l)->held = 0; } while (0)
static u8 attr_blk[8], *msca_info[1], mscaCfgMode = 1, cur_refresh;
static int attr_ok, attr_calls, attr_locked, set_calls, set_bad, set_ret, set_refresh, refreshes, refresh_locked;
static u8 *attr_get(void) { attr_calls++; if (t33_attr_lock.held) attr_locked++; return attr_ok ? attr_blk : NULL; }
static void *set_buf;
static int t33_set_scaler_level_control_set(u8 **info, u8 mode, u32 ch, void *buf)
{
	set_calls++;
	if (info != msca_info || mode != mscaCfgMode || ch != 0 || buf != set_buf || !t33_attr_lock.held || cur_refresh != 0)
		set_bad++;
	cur_refresh = (u8)set_refresh;
	return set_ret;
}
static void t33_msca_list_refresh(void) { refreshes++; if (t33_attr_lock.held) refresh_locked++; }
static int pr_level, pr_calls, pr_ret; static char pr_fmt[8], pr_str[400];
static int isp_printf(int level, const char *fmt, ...)
{
	va_list ap;

	pr_calls++; pr_level = level; snprintf(pr_fmt, sizeof(pr_fmt), "%s", fmt);
	va_start(ap, fmt);
	pr_str[0] = 0;
	if (!strcmp(fmt, "%s"))
		snprintf(pr_str, sizeof(pr_str), "%s", va_arg(ap, const char *));
	va_end(ap);
	return pr_ret;
}
#include HO_FUNCS

static void test(int rounds)
{
	int r;

	for (r = 0; r < rounds; r++) {
		u32 ch = r % 8 == 0 ? 3 : r % 8 == 1 ? rnd() : r % 8 == 2 ? 0xffffffffU : rnd() % 3;
		u8 buf[12];
		int ret;

		memset(&t33_attr_lock, 0, sizeof(t33_attr_lock));
		attr_ok = r % 5 != 0; attr_calls = attr_locked = set_calls = set_bad = refreshes = refresh_locked = 0;
		set_ret = r % 3 == 0 ? -1 : r % 3 == 1 ? 0 : r % 7 == 0 ? (int)(1 + rnd() % 9) : 0;
		set_refresh = rnd() & 1; cur_refresh = (u8)rnd(); mscaCfgMode = (u8)(rnd() % 3); msca_info[0] = attr_blk; set_buf = buf;
		ret = t33_msca_scaler_level_set_nl(ch, buf);
		if (ch >= 3 || !attr_ok) {	/* no such channel / no attribute block yet: -1, nothing touched */
			CHECK(ret == -1 && !set_calls && !refreshes && !t33_attr_lock.taken, "scaler_level r%d ch %u attr %d: ret %d", r, ch, attr_ok, ret);
			CHECK(attr_calls == (ch < 3), "scaler_level r%d: attribute lookup for a bad channel", r);
		} else {
			CHECK(ret == set_ret && set_calls == 1 && !set_bad, "scaler_level r%d: ret %d want %d, set calls %d bad %d", r, ret, set_ret, set_calls, set_bad);
			CHECK(t33_attr_lock.taken == 1 && !t33_attr_lock.held && !t33_attr_lock.bad && !attr_locked, "scaler_level r%d: attribute lock", r);
			/* list 23 runs at the next frame end on success only (beyond vendor, #1495), asked for outside the lock */
			CHECK(refreshes == (set_ret == 0) && !refresh_locked, "scaler_level r%d: list refresh %d for ret %d", r, refreshes, set_ret);
		}
	}
	for (r = 0; r < rounds; r++) {
		char a[300], want[400];
		int len = r % 6 == 0 ? 159 : r % 6 == 1 ? 160 : r % 6 == 2 ? 158 : r % 6 == 3 ? 299 : (int)(rnd() % 200), i, lvl = (int)(rnd() % 5) - 1, ret, x = (int)rnd();

		for (i = 0; i < len; i++)
			a[i] = "abcdefghijklmnopqrstuvwxyz%n$ 0123456789"[rnd() % 40];
		a[len] = 0;
		pr_calls = 0; pr_ret = (int)rnd();
		if (r & 1) {
			ret = t33_osd_r11e_printf(lvl, "%s", a);
			snprintf(want, sizeof(want), "%s", a);
		} else {
			ret = t33_osd_r11e_printf(lvl, "set %d mode %u %s%c", x, (unsigned int)x, a, '\n');
			snprintf(want, sizeof(want), "set %d mode %u %s%c", x, (unsigned int)x, a, '\n');
		}
		want[159] = 0;	/* one line of at most 159 characters */
		/* the text goes out as an argument of "%s": a '%' in it is never a format again */
		CHECK(pr_calls == 1 && pr_level == lvl && !strcmp(pr_fmt, "%s") && !strcmp(pr_str, want) && ret == pr_ret,
		      "r11e_printf r%d: calls %d level %d fmt '%s' ret %d (len %d / %zu)", r, pr_calls, pr_level, pr_fmt, ret, len, strlen(pr_str));
	}
}
#endif

int main(int argc, char **argv)
{
	test(argc > 1 ? atoi(argv[1]) : 20000);
	if (fails)
		printf("ho1224_t32_glue_host: %d FAILED\n", fails);
	return fails ? 1 : 0;
}
