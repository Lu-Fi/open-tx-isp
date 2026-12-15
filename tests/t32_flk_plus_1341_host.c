/* openimp #1341: oimp_flicker_plus on T32 / T33 (driver/t32/tx_isp_t32_flkplus.h): the AUTO gate overrides the AF mode word of
 * t32_aev_core only while the detector says no flicker; the detector sees the 15 x 15 zone means at D + 10856. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int32_t s32;
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x, v) ((x) = (v))
#define __attribute_sec(s)
#define noinline
#define module_param_named(a, b, c, d)
#define MODULE_PARM_DESC(a, b)
#include "../driver/common/tx_isp_flicker.h"
static int auto_on, det_on;
static int t32_flk_auto_run;
static struct tx_isp_flicker t32_flk;
static unsigned int t32_flk_blind_runs __attribute__((unused)), t32_antiflicker_auto_hold = TX_ISP_FLK_AUTO_HOLD, t32_ae_flicker_para[4] = TX_ISP_FLK_PARA_INIT;
#define t32_ae_flicker_detect det_on
#define t32_antiflicker_auto auto_on
#define T32_FLK_AFMODE(m) (READ_ONCE(t32_flk_auto_run) ? 0U : (u32)(m))
#include "../driver/t32/tx_isp_t32_aev.h"

static int fails;
#define CHECK(c, m) do { if (!(c)) { printf("FAIL: %s\n", m); fails++; } } while (0)

static u32 d1(u32 sh, u32 a, u32 b) { return b ? (u32)(((u64)a << sh) / b) : ~0U; }
static u32 m2(u32 sh, u32 a, u32 b) { return (u32)(((u64)a * b) >> sh); }
static t32_u64 d64(u32 sh, t32_u64 a, t32_u64 b) { return b ? (a << sh) / b : ~0ULL; }
static t32_u64 m264(u32 sh, t32_u64 a, t32_u64 b) { return (a * b) >> sh; }
static t32_u64 m364(u32 sh, t32_u64 a, t32_u64 b, t32_u64 c) { return (((a * b) >> sh) * c) >> sh; }

int main(void)
{
	static const struct t32_aev_ops ops = { d1, m2, d64, m264, m364, 0, 0 };
	static u8 tune[4096], st[4096], buf[16384];
	u32 it0, ag0, dg0, it1, ag1, dg1, i;

	memset(tune, 0, sizeof(tune)); memset(st, 0, sizeof(st)); memset(buf, 0, sizeof(buf));
	/* frac 10; antiflicker enabled (T + 2920 = 1), hold mode (T + 2922 = 1); node table: first node 40 */
	t32_wr16(tune, T32_AEV_T_FRAC, 10);
	t32_wr16(tune, T32_AEA_T_AFEN, 1);
	t32_wr16(tune, T32_AEA_T_AFMODE, 1);
	t32_wr32(st, T32_AEV_ST_IT_MAX, 200);
	t32_wr32(st, T32_AEV_ST_DG_MAX, 4U << 10);
	t32_wr32(st, T32_AEV_ST_AG_MAX, 4U << 10);
	t32_wr32(st, T32_AEV_ST_DG_MIN, 1U << 10);
	t32_wr32(st, T32_AEV_ST_AG_MIN, 1U << 10);
	t32_wr32(st, 608, 4);
	t32_wr32(st, 612, 1U << 10);
	t32_wr32(st, 620, 1U << 10);
	t32_wr32(st, T32_AER_HI(1700), 40);
	buf[T32_AEA_BUF_AFSTEP] = 1;
	/* target below the first node (x = 20 lines): hold mode keeps 40 lines, the vendor auto word takes 20 */
	t32_flk_auto_run = 0;
	t32_aev_api_ev_alloc_calc(tune, buf, st, 20U << 10, 0, &it0, &ag0, &dg0, &ops);
	t32_flk_auto_run = 1;
	t32_aev_api_ev_alloc_calc(tune, buf, st, 20U << 10, 0, &it1, &ag1, &dg1, &ops);
	CHECK(it0 != it1 || ag0 != ag1 || dg0 != dg1, "auto run changes the split below the first node");
	CHECK(it1 <= it0, "auto run: integration time not above the held node");
	t32_flk_auto_run = 0;
	t32_aev_api_ev_alloc_calc(tune, buf, st, 20U << 10, 0, &it1, &ag1, &dg1, &ops);
	CHECK(it0 == it1 && ag0 == ag1 && dg0 == dg1, "gate off: vendor output");
	/* the detector: no flicker on a flat zone grid -> AUTO short; a 4 x 4 pattern of zones is skipped (nz != 225) */
	{
		u32 smp[TX_ISP_FLK_ZONES], hz = 50, fps = 30U << 16 | 1, nz = 225, z[TX_ISP_FLK_ZONES];
		int run;

		auto_on = 1;
		for (run = 0; run < 12; run++) {
			for (i = 0; i < nz; i++)
				smp[i] = (1000 + (i & 3)) << 4;
			for (i = 0; i < nz; i++)
				z[i] = smp[i] >> 4;
			tx_isp_flicker_frame(&t32_flk, t32_ae_flicker_para, z, nz, det_on || auto_on, t32_antiflicker_auto_hold);
			t32_flk_auto_run = !tx_isp_flicker_blind(hz, fps >> 16, fps & 0xffff) && tx_isp_flicker_auto_short(&t32_flk, auto_on);
		}
		CHECK(t32_flk.runs == 12 && !t32_flk.flag && t32_flk_auto_run, "flat zones: no flicker, AUTO short");
		/* 25 fps at 50 Hz: blind rate, grid kept */
		CHECK(tx_isp_flicker_blind(50, 25, 1), "25 fps / 50 Hz blind");
		/* a flickering grid (rows alternate +-40 per frame) raises the flag */
		for (run = 0; run < 120; run++) {
			for (i = 0; i < nz; i++)
				z[i] = 1000 + ((run & 1) ? 120 : -120) * (int)(1 + (i / 15) % 4);
			tx_isp_flicker_frame(&t32_flk, t32_ae_flicker_para, z, nz, 1, t32_antiflicker_auto_hold);
		}
		CHECK(t32_flk.raised >= 1, "alternating rows raise the flag");
		CHECK(!tx_isp_flicker_auto_short(&t32_flk, 1), "flag latched: not short");
		tx_isp_flicker_frame(&t32_flk, t32_ae_flicker_para, z, 100, 1, t32_antiflicker_auto_hold);
		CHECK(t32_flk.skips == 1, "not 15 x 15: skipped");
	}
	if (!fails)
		printf("t32_flk_plus_1341_host: ok\n");
	return fails ? 1 : 0;
}
