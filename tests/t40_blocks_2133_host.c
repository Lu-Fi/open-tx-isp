/* t40_blocks_2133_host.c: T40 block functions cut out of the driver by check_t40_blocks_2133.sh (openimp #2133). */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#define ENODEV 19
#define ARRAY_SIZE(a) (sizeof(a) / sizeof((a)[0]))
#define READ_ONCE(x) (x)
static uint32_t tparamsN[2], regtrace_main_dmsc_lit;
static uint32_t regtrace_dmsc_lit_gain;
static void t40_dmsc_all_reg_refresh_main(uint32_t g) { (void)g; }

/* running-mode lock: busy = a day/night switch runs */
static struct mutex { int held; } regtrace_t40_running_mode_lock;
static int busy, unheld;
static int mutex_trylock(struct mutex *m) { if (busy || m->held) return 0; m->held = 1; return 1; }
static void mutex_unlock(struct mutex *m) { m->held = 0; }
#define T40_GAMMA_BIN_OFF 16
struct t40_aet_bank { uint8_t zone[36]; };
static struct t40_aet_bank f3a_bank;
static uint16_t f3a_gamma[129];
static int t40_aet_parse(const uint8_t *b, struct t40_aet_bank *p) { unheld += !regtrace_t40_running_mode_lock.held; p->zone[0] = b[0]; return 0; }

static int interp, wrote;
static int32_t tisp_gib_interp_by_gain(uint32_t s, uint32_t g, int f) { (void)s; (void)g; (void)f; return interp; }
static void tisp_gib_blc_value_to_self_gain(uint32_t s) { (void)s; }
static void tisp_gib_write_reg(uint32_t s, int m) { (void)s; (void)m; wrote++; }
static unsigned int t40_gib_again_calls;

struct t40_lce_ctx { uint8_t tool[984]; };
static struct t40_lce_ctx lce, *t40_lce = &lce;
static bool regtrace_t40_lce_active = true, regtrace_t40_adr_active = true;
static uint32_t t40_lce_refresh, t40_lce_idle_irqs = 3, t40_lce_dual_irqs = 5;
static int identity;
static void t40_lce_identity(struct t40_lce_ctx *c) { (void)c; identity++; }
#define T40_STAT_EVENT_LOCK() ((void)0)
#define T40_STAT_EVENT_UNLOCK() ((void)0)
static uint32_t t40_adr_ev_changed, t40_adr_ev_top;
#include "blk.inc"

int main(void)
{
	static const uint16_t off[10] = { 346, 368, 532, 554, 0, 2172, 2194, 2354, 2376, 1882 };
	uint8_t *m = mmap((void *)0x20000000, 1 << 20, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
	unsigned int i, k, s, bad = 0, diff = 0;
	uint32_t n[2];
	const uint32_t one = 1;

	if ((uintptr_t)m != 0x20000000)
		return 2;
#define CHECK(ok, what) do { if (!(ok)) { printf("FAIL: %s\n", what); bad = 1; } } while (0)
	tparamsN[0] = 0x20000000; regtrace_main_dmsc_lit = 0x20040000;
	for (i = 0; i < 4096; i += 7) {
		for (k = 0; k < 10; k++)
			for (s = 0; s < 11; s++)
				*(uint16_t *)(m + 60956 + off[k] + 2 * s) = (uint16_t)((i + 373 * s) & 4095);
		for (s = 0; s < 256; s += 5) {
			regtrace_t40_apply_dmsc_sharpness((uint8_t)s);
			for (k = 0; k < 10; k++) {
				int v = (int)((i + 373 * 3) & 4095), t = k < 4 ? 600 : 800;

				v = s <= 128 ? (v * (int)s) >> 7 : v + (t - v) * ((int)s - 128) / 128;	/* stock: sra 7 / signed div */
				diff += *(uint16_t *)(m + 0x40000 + 176 + off[k] + 6) != (uint16_t)v;
			}
		}
	}
	CHECK(!diff, "sharpness above 128 is not the stock division");
	interp = 1; CHECK(tisp_gib_a_gian_update(0, 9) == 1 && !wrote, "unchanged GIB gain");
	interp = 0; CHECK(tisp_gib_a_gian_update(0, 9) == 0 && wrote == 1, "changed GIB gain");
	interp = -1; CHECK(tisp_gib_a_gian_update(0, 9) == 0 && wrote == 1, "GIB without parameter blocks");

	m[0] = 0x31; m[T40_GAMMA_BIN_OFF + 2] = 0x44;
	CHECK(!t40_f3a_bank_parse() && f3a_bank.zone[0] == 0x31 && f3a_gamma[1] == 0x44 && !unheld && !regtrace_t40_running_mode_lock.held, "AE bank read");
	m[0] = 0x32; busy = 1;
	CHECK(!t40_f3a_bank_parse() && f3a_bank.zone[0] == 0x31, "the AE reads the bank while a day/night switch copies it");
	busy = 0;
	CHECK(!t40_f3a_bank_parse() && f3a_bank.zone[0] == 0x32, "the AE stays on the old bank");

	t40_lce_top_change();
	CHECK(t40_lce_refresh == 4 && !identity, "LCE restart");
	memcpy(lce.tool + 8, &one, 4);
	t40_lce_top_change();
	CHECK(t40_lce_refresh == 3 && identity == 1, "LCE restart from the identity curves");
	regtrace_t40_lce_active = false; t40_lce_refresh = 0;
	t40_lce_top_change();
	CHECK(!t40_lce_refresh, "LCE that does not run");
	t40_lce_debug_get(n);
	CHECK(n[0] == 3 && n[1] == 5, "LCE counters");
	t40_adr_ev_update(5ull << 10); t40_adr_ev_changed = 0; t40_adr_ev_update((5ull << 10) + 1);
	CHECK(t40_adr_ev_changed == 1 && t40_adr_ev_top == 5, "a small EV change after a bank switch does not reach the ADR");
	return bad;
}
