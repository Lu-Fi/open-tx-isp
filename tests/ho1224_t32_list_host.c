/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Hand oracle (openimp #1820) for the T33 register-list glue in driver/t32/tx_isp_t32_hw.c: t33_lcache_inval,
 * t33_mod_buf, t33_list_wb, t33_mod_done, t33_rcfg_write_all.  Our own functions (tools/ko_emu/t3x_alias.tsv
 * NOVENDOR); the reference is the model below.  Built twice by check_ho1224_t32_list.sh: as the T32 module has
 * them (no TX_ISP_T33) and as the T33 module has them (-DTX_ISP_T33).  Register addresses and counts in the model
 * are literals (0x22010 / 0x22014 start words, 0x22028 / 0x2202c, 1001 x 5 ms as SDK 2.1.0 lib_tisp_stream_on).
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

static int fails;
#define CHECK(c, ...) do { if (!(c)) { if (fails < 20) { printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } fails++; } } while (0)

#define CONFIG_MIPS 1
#define PAGE_SIZE 4096UL
#define DMA_TO_DEVICE 1
static int get_order(unsigned long n) { int o = 0; while ((PAGE_SIZE << o) < n) o++; return o; }

#include HO_DEFS	/* #define lines cut from tx_isp_t32_rcfg.h, _rcfg33.h, _regs.h, tx_isp_t33_lsf.h, _tmoA.h and tx_isp_t32_hw.c */
#include HO_TYPES	/* t33_lcache and the T33_NOT_AT_STREAMON block, cut from tx_isp_t32_hw.c */

static unsigned long rcfg_pages, t33_mod_page[T33_MODULES];
static u32 rcfg_pa;
static u64 t33_mod_built;
static u32 t33_rcfg_runs, t33_rcfg_timeouts;

enum { E_ALLOC, E_RCREG, E_SYNC, E_WMB, E_WR, E_RINIT, E_MARK, E_WRALL };
static struct ev { int t; u64 a, b, c; } evs[4096], xev[4096];
static int nev, nx;
static void ev(int t, u64 a, u64 b, u64 c) { if (nev < 4096) { evs[nev].t = t; evs[nev].a = a; evs[nev].b = b; evs[nev].c = c; } nev++; }
static void xe(int t, u64 a, u64 b, u64 c) { if (nx < 4096) { xev[nx].t = t; xev[nx].a = a; xev[nx].b = b; xev[nx].c = c; } nx++; }

static u32 table_mem[128];	/* the list table behind rcfg_pa, with room to see an overrun */
#define RCFG_PA 0x06543000U
#define CKSEG1ADDR(pa) ((uintptr_t)((pa) == RCFG_PA ? table_mem + 32 : NULL))
static u32 fake_phys(const void *p) { return (u32)((uintptr_t)p >> 3) ^ 0x10000000U; }
#define virt_to_phys(p) fake_phys(p)

static unsigned long pages[T33_MODULES + 2][2];	/* stand-ins for list pages */
static int alloc_fail, printed, delays, sleeps, busy_lo, busy_hi, rd_lo, rd_hi;
static unsigned long t32_dma_zpages(int order) { ev(E_ALLOC, order, 0, 0); return alloc_fail ? 0 : (unsigned long)pages[T33_MODULES]; }
static void dma_cache_sync(void *dev, void *p, unsigned long len, int dir) { ev(E_SYNC, (uintptr_t)p, len, dir + (dev ? 100 : 0)); }
#define wmb() ev(E_WMB, 0, 0, 0)
static void isp_wr(u32 reg, u32 v) { ev(E_WR, reg, v, 0); }
static u32 isp_rd(u32 reg)
{
	if (reg == 0x22010U) return rd_lo++ < busy_lo ? 0x40 : 0;
	if (reg == 0x22014U) return rd_hi++ < busy_hi ? 0x2 : 0;
	fails++; printf("FAIL read of %#x\n", reg);
	return 0;
}
#define udelay(n) (delays += (n))
#define msleep(n) (sleeps += (n))
#define isp_printf(lvl, ...) (printed++, 0)

#ifdef TX_ISP_T33
static unsigned long t33_rc_tmo_list;
static u32 t33_rcfg_module, t33_rc_errors, t33_swg_tmo_info[10880 / 4];
static bool t33_rcfg_failed, t33_awb_refresh, t33_first_fe;
static u8 t33_mdns_init_flag;
static int rc_all_ok;
static void t33_rc_register(unsigned int id) { ev(E_RCREG, id, 0, 0); if (!alloc_fail) t33_mod_page[id] = (unsigned long)pages[id]; }
static int t33_rc_write_all(void) { ev(E_WRALL, 0, 0, 0); return rc_all_ok; }
static void t33_mod_mark(u32 bits) { ev(E_MARK, bits, 0, 0); }
static void t33_rinit_apply(unsigned int id) { ev(E_RINIT, id, 0, 0); }
#define VAR "T33"
#else
#define VAR "T32"
#endif

#include HO_FUNCS	/* the five bodies, cut from tx_isp_t32_hw.c */

static u64 rs = 0x1224beef0badcafeULL;
static u32 rnd(void) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (u32)(rs >> 11); }
static u64 rnd64(void) { return ((u64)rnd() << 32) ^ rnd(); }

static int evs_eq(void)
{
	int i;

	if (nev != nx || nev > 4096)
		return 0;
	for (i = 0; i < nev; i++)
		if (evs[i].t != xev[i].t || evs[i].a != xev[i].a || evs[i].b != xev[i].b || evs[i].c != xev[i].c)
			return 0;
	return 1;
}

static void rand_state(void)
{
	unsigned int i;

	nev = nx = 0; alloc_fail = printed = delays = sleeps = rd_lo = rd_hi = 0; busy_lo = busy_hi = 0;
	t33_lcache.awbg_ok = rnd() & 1; t33_lcache.dg_ok = rnd() & 1;
	t33_lcache.r = rnd(); t33_lcache.b = rnd(); t33_lcache.dg = rnd(); t33_lcache.skips[0] = rnd(); t33_lcache.skips[1] = rnd();
	for (i = 0; i < T33_MODULES; i++)
		t33_mod_page[i] = rnd() % 4 ? (unsigned long)pages[i] : 0;
	t33_mod_built = rnd() % 8 ? rnd64() & ((1ULL << T33_MODULES) - 1) : 0;
	rcfg_pages = rnd() % 8 ? 0x80001000UL : 0; rcfg_pa = RCFG_PA;
	t33_rcfg_runs = rnd(); t33_rcfg_timeouts = rnd();
	memset(table_mem, 0xa5, sizeof(table_mem));
#ifdef TX_ISP_T33
	t33_rc_tmo_list = rnd() % 3 ? (unsigned long)pages[rnd() % T33_MODULES] : 0;
	t33_rcfg_module = rnd(); t33_rc_errors = rnd(); t33_rcfg_failed = rnd() & 1; t33_awb_refresh = rnd() & 1;
	t33_first_fe = rnd() & 1; t33_mdns_init_flag = rnd() & 0xff; rc_all_ok = rnd() & 1;
	memset(t33_swg_tmo_info, 0x5a, sizeof(t33_swg_tmo_info));
#endif
}

/* what t33_list_wb must hand to the cache write-back: every started list that has a page, in list order */
static void model_wb(u32 lo, u32 hi)
{
	unsigned int id;

	for (id = 0; id < 40; id++) {
		unsigned long len = 4096;

		if (!(((u64)hi << 32 | lo) >> id & 1) || !t33_mod_page[id])
			continue;
#ifdef TX_ISP_T33
		if (t33_mod_page[id] == t33_rc_tmo_list)
			len = 8192;	/* 0x6a5 words = 6804 bytes: two pages (#1035) */
#endif
		xe(E_SYNC, t33_mod_page[id], len, 1);
	}
}

static void test_small(int rounds)
{
	int r;

	for (r = 0; r < rounds; r++) {
		u32 lr, lb, ld, s0, s1, *p;
		unsigned int id = r % 4 == 0 ? 40 + rnd() % 3 : r % 4 == 1 ? rnd() : rnd() % 40;
		unsigned long had;
		u64 built;
		int len;

		/* t33_lcache_inval: both "valid" flags off, the stored words and counters stay */
		rand_state();
		lr = t33_lcache.r; lb = t33_lcache.b; ld = t33_lcache.dg; s0 = t33_lcache.skips[0]; s1 = t33_lcache.skips[1];
		if (r < 4) { t33_lcache.awbg_ok = r & 1; t33_lcache.dg_ok = r >> 1; }
		t33_lcache_inval();
		CHECK(!t33_lcache.awbg_ok && !t33_lcache.dg_ok && t33_lcache.r == lr && t33_lcache.b == lb && t33_lcache.dg == ld &&
		      t33_lcache.skips[0] == s0 && t33_lcache.skips[1] == s1 && !nev, VAR " lcache_inval r%d", r);

		/* t33_mod_buf: the list's page; allocated on first use; NULL for a bad id / no memory (one log line) */
		rand_state();
		alloc_fail = !(rnd() % 3);
		had = id < 40 ? t33_mod_page[id] : 0;
		p = t33_mod_buf(id);
		if (id >= 40) {
			CHECK(!p && !nev && !printed, VAR " mod_buf r%d bad id %u", r, id);
		} else if (had) {
			CHECK(p == (u32 *)had && !nev && !printed && t33_mod_page[id] == had, VAR " mod_buf r%d cached page", r);
		} else {
#ifdef TX_ISP_T33
			CHECK(nev == 1 && evs[0].t == E_RCREG && evs[0].a == id, VAR " mod_buf r%d registers the list", r);
			CHECK(alloc_fail ? !p && printed == 1 && !t33_mod_page[id] : p == (u32 *)pages[id] && !printed, VAR " mod_buf r%d new page", r);
#else
			CHECK(nev == 1 && evs[0].t == E_ALLOC && evs[0].a == 0, VAR " mod_buf r%d allocates one page", r);
			CHECK(alloc_fail ? !p && printed == 1 && !t33_mod_page[id] : p == (u32 *)pages[T33_MODULES] && !printed &&
			      t33_mod_page[id] == (unsigned long)pages[T33_MODULES], VAR " mod_buf r%d new page", r);
#endif
		}

		/* t33_list_wb */
		rand_state();
		{
			u32 lo = r % 5 ? rnd() : r % 2 ? 0xffffffffU : 0, hi = r % 7 ? rnd() : 0xffffffffU;

			if (r == 5) { unsigned int i; for (i = 0; i < T33_MODULES; i++) t33_mod_page[i] = (unsigned long)pages[i]; lo = hi = 0xffffffffU; }
			model_wb(lo, hi);
			t33_list_wb(lo, hi);
			CHECK(evs_eq(), VAR " list_wb r%d lo %#x hi %#x: %d write-backs, want %d", r, lo, hi, nev, nx);
		}

		/* t33_mod_done */
		rand_state();
		id = rnd() % 40; if (r < 40) id = r;
		len = r % 4 == 0 ? -1 - (int)(rnd() % 100) : r % 4 == 1 ? 0 : (int)(rnd() % 1024);
		if (r % 9 == 0) t33_mod_built |= 1ULL << id;
		built = t33_mod_built;
		lr = t33_lcache.awbg_ok; lb = t33_lcache.dg_ok;
		t33_mod_done(id, len);
		if (len < 0) {
			CHECK(t33_mod_built == (built & ~(1ULL << id)) && printed == 1 && !nev && t33_lcache.awbg_ok == lr && t33_lcache.dg_ok == lb,
			      VAR " mod_done r%d failed list %u", r, id);
		} else {
			CHECK(t33_mod_built == (built | 1ULL << id) && !printed && !t33_lcache.awbg_ok && !t33_lcache.dg_ok, VAR " mod_done r%d list %u", r, id);
#ifdef TX_ISP_T33
			CHECK(nev == 1 && evs[0].t == E_RINIT && evs[0].a == id, VAR " mod_done r%d init words", r);
#else
			CHECK(!nev, VAR " mod_done r%d calls", r);
#endif
		}
	}
}

static void test_write_all(int rounds)
{
	int r, early = 0, tmo = 0, ok = 0, fast = 0;

	for (r = 0; r < rounds; r++) {
		u32 want[128], lo = 0, hi = 0, runs, tos;
		unsigned int i;
		int n, wd = 0, ws = 0, timed = 0, generic = 1;
#ifdef TX_ISP_T33
		const int limit = 1001;
		u32 errs; bool failed;
#else
		const int limit = 1000;
#endif

		rand_state();
		if (r % 10 == 7) t33_mod_built &= ~0xffffffffULL;	/* only lists 32.. */
		if (r % 10 == 8) t33_mod_built &= 0xffffffffULL;
		busy_lo = r % 6 == 0 ? limit + (int)(rnd() % 3) - 1 : r % 6 == 1 ? 100000 : (int)(rnd() % 6);
		busy_hi = r % 6 == 2 ? limit + (int)(rnd() % 3) - 1 : r % 6 == 3 ? 100000 : (int)(rnd() % 6);
		if (r == 0) { busy_lo = 0; busy_hi = limit - 1; }
		if (r == 6) { busy_lo = limit; busy_hi = 0; }
		runs = t33_rcfg_runs; tos = t33_rcfg_timeouts;
		memcpy(want, table_mem, sizeof(want));
#ifdef TX_ISP_T33
		errs = t33_rc_errors; failed = t33_rcfg_failed;
#endif
		if (!rcfg_pages || !t33_mod_built) {
			early++;
			t33_rcfg_write_all();
			CHECK(!t33_lcache.awbg_ok && !t33_lcache.dg_ok, VAR " write_all r%d: cache kept", r);
			CHECK(!nev && !printed && !rd_lo && !rd_hi && t33_rcfg_runs == runs && t33_rcfg_timeouts == tos &&
			      !memcmp(want, table_mem, sizeof(want)), VAR " write_all r%d: nothing to start, yet %d calls", r, nev);
			continue;
		}
#ifdef TX_ISP_T33
		xe(E_WRALL, 0, 0, 0);
		if (rc_all_ok) {	/* the ported vendor write-all did it: this function only waits on RcfgModule + list 33 */
			generic = 0; fast++;
			lo = t33_rcfg_module; hi = 2;
		}
#endif
		if (generic) {
			for (i = 0; i < 64; i++)
				want[32 + i] = 0;
			for (i = 0; i < 40; i++) {
				if (!(t33_mod_built >> i & 1))
					continue;
#ifdef TX_ISP_T33
				if (i == 37)	/* LSF: started by the LCE interrupt only */
					continue;
#endif
				want[32 + i] = fake_phys((void *)t33_mod_page[i]);
				if (i < 32) lo |= 1U << i; else hi |= 1U << (i - 32);
			}
			model_wb(lo, hi);
			xe(E_WMB, 0, 0, 0);
			if (lo) xe(E_WR, 0x22010, lo, 0);
			if (hi) xe(E_WR, 0x22014, hi, 0);
		}
		/* the wait: a round ends it when both start words read 0 (the second is read only if the first is 0) */
		{
			int l = 0, h = 0;

			for (n = 0; n < limit; n++) {
				if (!(l++ < busy_lo) && !(h++ < busy_hi))
					break;
#ifdef TX_ISP_T33
				xe(E_WR, 0x22028, 0, 0); xe(E_WR, 0x2202c, 0, 0); ws += 5;
#else
				wd += 1;
#endif
			}
			timed = n == limit;
		}
#ifdef TX_ISP_T33
		xe(E_MARK, lo & 0x007e73dcU, 0, 0);
#endif
		t33_rcfg_write_all();
		tmo += timed; ok += !timed;
		CHECK(!t33_lcache.awbg_ok && !t33_lcache.dg_ok, VAR " write_all r%d: cache kept", r);
		CHECK(evs_eq(), VAR " write_all r%d: calls differ (%d, want %d; busy %d %d)", r, nev, nx, busy_lo, busy_hi);
		CHECK(!memcmp(want, table_mem, sizeof(want)), VAR " write_all r%d: list table differs", r);
		CHECK(delays == wd && sleeps == ws, VAR " write_all r%d: waited %d us %d ms, want %d %d", r, delays, sleeps, wd, ws);
		CHECK(t33_rcfg_runs == runs + 1 && t33_rcfg_timeouts == tos + (u32)timed && printed == timed, VAR " write_all r%d: counters (timeout %d)", r, timed);
#ifdef TX_ISP_T33
		CHECK(t33_rc_errors == errs + (u32)generic, VAR " write_all r%d: missing-list count", r);
		CHECK(t33_rcfg_failed == (failed || timed), VAR " write_all r%d: failed flag", r);
		CHECK(t33_awb_refresh == !!(lo & 0x20000000U) && t33_first_fe && t33_mdns_init_flag == 1, VAR " write_all r%d: first-frame flags", r);
		for (i = 0; i < sizeof(t33_swg_tmo_info); i++)
			CHECK(((u8 *)t33_swg_tmo_info)[i] == (i == 10845 ? 0 : 0x5a), VAR " write_all r%d: tmoInfo byte %u", r, i);
#endif
	}
	CHECK(early > rounds / 20 && tmo > rounds / 20 && ok > rounds / 4, VAR " write_all coverage: early %d timeout %d ok %d", early, tmo, ok);
#ifdef TX_ISP_T33
	CHECK(fast > rounds / 8, VAR " write_all coverage: vendor path %d", fast);
#endif
}

int main(int argc, char **argv)
{
	int n = argc > 1 ? atoi(argv[1]) : 20000;

	test_small(n);
	test_write_all(n / 4);
	if (fails)
		printf("ho1224_t32_list_host " VAR ": %d FAILED\n", fails);
	else
		printf("ho1224_t32_list_host " VAR ": ok\n");
	return fails ? 1 : 0;
}
