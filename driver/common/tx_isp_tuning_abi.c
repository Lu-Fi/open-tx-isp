#ifdef __KERNEL__
#include <linux/errno.h>
#include <linux/math64.h>
#include <linux/string.h>
#else
#include <errno.h>
#include <string.h>
#endif

#include "../include/tx_isp/tx_isp_tuning_abi.h"

const struct tx_isp_tuning_cmd_desc *
tx_isp_tuning_cmd_find(const struct tx_isp_tuning_cmd_desc *table,
		       unsigned int count, u32 id, u8 direction)
{
	unsigned int i;

	if (!table || !direction)
		return NULL;

	for (i = 0; i < count; i++) {
		if (table[i].id == id && (table[i].directions & direction))
			return &table[i];
	}

	return NULL;
}

int tx_isp_tuning_cmd_table_validate(
	const struct tx_isp_tuning_cmd_desc *table, unsigned int count)
{
	unsigned int i;
	unsigned int j;

	if (!count)
		return 0;
	if (!table)
		return -EINVAL;

	for (i = 0; i < count; i++) {
		if (!table[i].directions ||
		    (table[i].directions &
		     ~(TX_ISP_TUNING_DIR_GET | TX_ISP_TUNING_DIR_SET)))
			return -EINVAL;
		if (table[i].payload_kind != TX_ISP_TUNING_PAYLOAD_INLINE &&
		    table[i].payload_kind != TX_ISP_TUNING_PAYLOAD_USER_PTR)
			return -EINVAL;

		for (j = i + 1; j < count; j++) {
			if (table[i].id == table[j].id &&
			    (table[i].directions & table[j].directions))
				return -EINVAL;
		}
	}

	return 0;
}

int tx_isp_tuning_expr_pack(struct tx_isp_tuning_expr *out, u32 mode,
			    u32 integration_time, u32 integration_time_min,
			    u32 integration_time_max, u32 one_line_expr_in_us)
{
	if (!out)
		return -EINVAL;

	out->mode = mode;
	out->integration_time = (u16)integration_time;
	out->integration_time_min = (u16)integration_time_min;
	out->integration_time_max = (u16)integration_time_max;
	out->one_line_expr_in_us = (u16)one_line_expr_in_us;
	return 0;
}

static u16 tx_isp_tuning_load_u16(const u8 *bytes, unsigned int offset)
{
	u16 value;

	memcpy(&value, bytes + offset, sizeof(value));
	return value;
}

static u32 tx_isp_tuning_load_u32(const u8 *bytes, unsigned int offset)
{
	u32 value;

	memcpy(&value, bytes + offset, sizeof(value));
	return value;
}

int tx_isp_tuning_expr_from_sparse(struct tx_isp_tuning_expr *out,
				   const void *sparse,
				   unsigned int sparse_bytes)
{
	const u8 *bytes = sparse;

	if (!out || !sparse ||
	    sparse_bytes < TX_ISP_TUNING_EV_LINE_US_OFFSET + sizeof(u16))
		return -EINVAL;

	return tx_isp_tuning_expr_pack(
		out,
		tx_isp_tuning_load_u32(bytes, 12U * sizeof(u32)) > 0,
		tx_isp_tuning_load_u32(bytes, 0),
		tx_isp_tuning_load_u16(bytes,
				      TX_ISP_TUNING_EV_EXPR_MIN_OFFSET),
		tx_isp_tuning_load_u16(bytes,
				      TX_ISP_TUNING_EV_EXPR_MAX_OFFSET),
		tx_isp_tuning_load_u16(bytes,
				      TX_ISP_TUNING_EV_LINE_US_OFFSET));
}

int tx_isp_tuning_ev_pack(struct tx_isp_tuning_ev_attr *out, u32 ev,
			  u32 expr_us, u32 ev_log2, u32 again, u32 dgain,
			  u32 gain_log2)
{
	if (!out)
		return -EINVAL;

	out->ev = ev;
	out->expr_us = expr_us;
	out->ev_log2 = ev_log2;
	out->again = again;
	out->dgain = dgain;
	out->gain_log2 = gain_log2;
	return 0;
}

int tx_isp_tuning_wb_pack(struct tx_isp_tuning_wb *out,
			  const u32 *words, u32 mode_count)
{
	if (!out || !words || words[0] >= mode_count)
		return -EINVAL;

	out->mode = words[0];
	out->r_gain = (u16)words[1];
	out->b_gain = (u16)words[2];
	return 0;
}

u32 tx_isp_tuning_wb_stats_pack(u32 r_gain, u32 b_gain)
{
	return ((r_gain & 0xffffU) << 16) | (b_gain & 0xffffU);
}

static void tx_isp_tuning_store_u16(u8 *bytes, unsigned int offset, u16 value)
{
	memcpy(bytes + offset, &value, sizeof(value));
}

static void tx_isp_tuning_store_u32(u8 *bytes, unsigned int offset, u32 value)
{
	memcpy(bytes + offset, &value, sizeof(value));
}

static void tx_isp_tuning_store_u64(u8 *bytes, unsigned int offset, u64 value)
{
	memcpy(bytes + offset, &value, sizeof(value));
}

int tx_isp_tuning_t41_ae_expr_pack(
	void *out, unsigned int out_bytes,
	const struct tx_isp_tuning_t41_ae_expr_values *values)
{
	u8 *bytes = out;

	if (!out || !values || out_bytes < TX_ISP_TUNING_T41_AE_EXPR_BYTES)
		return -EINVAL;

	memset(bytes, 0, TX_ISP_TUNING_T41_AE_EXPR_BYTES);
	tx_isp_tuning_store_u32(bytes,
		TX_ISP_TUNING_T41_AE_EXPR_INTEGRATION,
		values->integration_time);
	tx_isp_tuning_store_u32(bytes, TX_ISP_TUNING_T41_AE_EXPR_AGAIN,
		values->analog_gain_x1024);
	/* Unity sensor (AeDGain, +32) and ISP (AeIspDGain, +36) digital gain:
	 * the open T41 AE drives integration time and sensor analog gain only.
	 * Stock isp_info_show prints the IMPISPAEExprInfo words +24/+28/+32/+36
	 * as AeIntegrationTime/AeAGain/AeDGain/AeIspDGain (openimp #1243); +32
	 * was left 0 before, so a Get-modify-Set with DGain manual tripped the
	 * DGain == 1024 check of the parser.  Then the stock OS04D10
	 * constraint envelope. */
	tx_isp_tuning_store_u32(bytes, 32, 1024);
	tx_isp_tuning_store_u32(bytes, 36, 1024);
	tx_isp_tuning_store_u32(bytes, 68, 1);
	tx_isp_tuning_store_u32(bytes, 72, values->min_integration_time);
	tx_isp_tuning_store_u32(bytes, 76, 1024);
	tx_isp_tuning_store_u32(bytes, 80, 1024);
	tx_isp_tuning_store_u32(bytes, 84, 1024);
	tx_isp_tuning_store_u32(bytes, 88, values->max_integration_time);
	tx_isp_tuning_store_u32(bytes, 92, values->max_analog_gain_x1024);
	/* AeMaxIntegrationTimeMode / AeMaxAGainMode: MANUAL while capped. */
	if (values->max_integration_manual)
		tx_isp_tuning_store_u32(bytes, 56, 1);
	if (values->max_analog_gain_manual)
		tx_isp_tuning_store_u32(bytes, 60, 1);
	tx_isp_tuning_store_u32(bytes, 96, values->max_dgain_manual && values->max_dgain ?
		values->max_dgain : 1024);
	if (values->max_dgain_manual)
		tx_isp_tuning_store_u32(bytes, 64, 1);
	tx_isp_tuning_store_u32(bytes, 100, 32767);
	/* User manual state: AeMode (freeze), integration time and gain manual. */
	tx_isp_tuning_store_u32(bytes, 0, values->unit ? 1 : 0);
	if (values->freeze)
		tx_isp_tuning_store_u32(bytes, 4, 1);
	if (values->it_manual)
		tx_isp_tuning_store_u32(bytes, 8, 1);
	if (values->again_manual)
		tx_isp_tuning_store_u32(bytes, 12, 1);
	if (values->it_manual)
		tx_isp_tuning_store_u32(bytes,
			TX_ISP_TUNING_T41_AE_EXPR_INTEGRATION,
			values->manual_integration);
	if (values->again_manual)
		tx_isp_tuning_store_u32(bytes, TX_ISP_TUNING_T41_AE_EXPR_AGAIN,
			values->manual_again_x1024);
	/* Retain the stock linear-mode short-frame defaults. */
	tx_isp_tuning_store_u32(bytes, 168, 1);
	tx_isp_tuning_store_u32(bytes, 172, 3);
	tx_isp_tuning_store_u32(bytes, 176, 1024);
	tx_isp_tuning_store_u32(bytes, 180, 1024);
	tx_isp_tuning_store_u32(bytes, 184, 1024);
	tx_isp_tuning_store_u32(bytes, 188, 92);
	tx_isp_tuning_store_u32(bytes, 192, 1024);
	tx_isp_tuning_store_u32(bytes, 196, 1024);
	tx_isp_tuning_store_u32(bytes, 200, 1024);
	tx_isp_tuning_store_u32(bytes,
		TX_ISP_TUNING_T41_AE_EXPR_TOTAL_GAIN,
		values->total_gain_db);
	tx_isp_tuning_store_u64(bytes,
		TX_ISP_TUNING_T41_AE_EXPR_EXPOSURE,
		values->exposure_value);
	tx_isp_tuning_store_u32(bytes,
		TX_ISP_TUNING_T41_AE_EXPR_EV_LOG2, values->ev_log2);
	return 0;
}

int tx_isp_tuning_t41_ae_stats_pack(void *out, unsigned int out_bytes,
				    const u32 *histogram,
				    unsigned int histogram_bins,
				    u32 *mean_q8)
{
	u8 *bytes = out;
	u64 samples = 0;
	u64 weighted = 0;
	u32 five_bin[5] = { 0 };
	u32 mean;
	unsigned int i;

	if (!out || !histogram ||
	    out_bytes < TX_ISP_TUNING_T41_AE_STATS_BYTES ||
	    histogram_bins < TX_ISP_TUNING_T41_AE_HIST_BINS)
		return -EINVAL;

	memset(bytes, 0, TX_ISP_TUNING_T41_AE_STATS_BYTES);
	for (i = 0; i < TX_ISP_TUNING_T41_AE_HIST_BINS; i++) {
		u32 count = histogram[i] & 0x1fffffU;
		unsigned int group = (i * 5U) >> 8;

		tx_isp_tuning_store_u32(bytes,
			TX_ISP_TUNING_T41_AE_STATS_HIST256 + i * sizeof(u32),
			count);
		five_bin[group] += count;
		samples += count;
		weighted += (u64)count * i;
	}
	for (i = 0; i < 5; i++)
		tx_isp_tuning_store_u16(bytes,
			TX_ISP_TUNING_T41_AE_STATS_HIST5 + i * sizeof(u16),
			five_bin[i] > 0xffffU ? 0xffffU : (u16)five_bin[i]);

	if (samples) {
#ifdef __KERNEL__
		mean = (u32)div64_u64(weighted << 8, samples);
#else
		mean = (u32)((weighted << 8) / samples);
#endif
	} else {
		mean = 0;
	}
	for (i = 0; i < TX_ISP_TUNING_T41_AE_ZONE_COUNT; i++)
		tx_isp_tuning_store_u32(bytes,
			TX_ISP_TUNING_T41_AE_STATS_ZONES + i * sizeof(u32),
			(mean + 128U) >> 8);
	if (mean_q8)
		*mean_q8 = mean;
	return 0;
}

/* IMPISPAEExprInfo word offsets (MIPS o32, T41 1.2.0 header). */
#define T41_EXPR_UNIT			0U
#define T41_EXPR_MODE			4U	/* five manual-mode words */
#define T41_EXPR_MIN_MODES		40U	/* four min-cap mode words */
#define T41_EXPR_MAX_IT_MODE		56U
#define T41_EXPR_MAX_AGAIN_MODE		60U
#define T41_EXPR_MAX_DGAIN_MODE		64U
#define T41_EXPR_MAX_ISPDGAIN_MODE	68U
#define T41_EXPR_IT			24U
#define T41_EXPR_AGAIN			28U
#define T41_EXPR_MAX_DGAIN		96U
#define T41_EXPR_MAX_IT			88U
#define T41_EXPR_MAX_AGAIN		92U
#define T41_EXPR_MAX_ISPDGAIN		100U
#define T41_OPS_AUTO			0U
#define T41_OPS_MANUAL			1U

int tx_isp_tuning_t41_ae_expr_parse(const void *in, unsigned int in_bytes,
				    struct tx_isp_tuning_t41_ae_limits *out)
{
	const u8 *bytes = in;
	unsigned int i;
	u32 mode;

	if (!in || !out || in_bytes < TX_ISP_TUNING_T41_AE_EXPR_BYTES)
		return -EINVAL;
	/* Every IMPISPTuningOpsType word up to the max caps must be valid. */
	for (i = T41_EXPR_MODE; i <= T41_EXPR_MAX_ISPDGAIN_MODE; i += 4) {
		if (i >= T41_EXPR_MODE + 20 && i < T41_EXPR_MIN_MODES)
			continue;	/* manual exposure values, not modes */
		if (tx_isp_tuning_load_u32(bytes, i) > T41_OPS_MANUAL)
			return -EINVAL;
	}
	if (tx_isp_tuning_load_u32(bytes, T41_EXPR_UNIT) > 1)
		return -EINVAL;
	/* AeMode (freeze), IntegrationTimeMode, AGainManualMode are honoured;
	 * manual sensor / ISP digital gain only at unity (1024, the ISP digital
	 * gain stays unity here): the usual vendor-style manual request sets all
	 * five modes with DGain = IspDGain = 1024 and was refused as a whole, so
	 * no manual exposure reached the sensor (openimp #1176). */
	for (i = 3; i < 5; i++)
		if (tx_isp_tuning_load_u32(bytes, T41_EXPR_MODE + i * 4) &&
		    tx_isp_tuning_load_u32(bytes, T41_EXPR_AGAIN + (i - 2) * 4) != 1024U)
			return -EOPNOTSUPP;
	for (i = 0; i < 4; i++)
		if (tx_isp_tuning_load_u32(bytes, T41_EXPR_MIN_MODES + i * 4))
			return -EOPNOTSUPP;	/* minimum caps */
	if (tx_isp_tuning_load_u32(bytes, T41_EXPR_MAX_ISPDGAIN_MODE) &&
	    tx_isp_tuning_load_u32(bytes, T41_EXPR_MAX_ISPDGAIN) < 1024)
		return -EOPNOTSUPP;		/* ISP dgain stays unity */

	memset(out, 0, sizeof(*out));
	out->unit = tx_isp_tuning_load_u32(bytes, T41_EXPR_UNIT);
	out->freeze = tx_isp_tuning_load_u32(bytes, T41_EXPR_MODE);
	out->it_manual = tx_isp_tuning_load_u32(bytes, T41_EXPR_MODE + 4);
	out->again_manual = tx_isp_tuning_load_u32(bytes, T41_EXPR_MODE + 8);
	if (out->it_manual) {
		out->it_value = tx_isp_tuning_load_u32(bytes, T41_EXPR_IT);
		if (!out->it_value)
			return -EINVAL;
	}
	if (out->again_manual) {
		out->again_value = tx_isp_tuning_load_u32(bytes, T41_EXPR_AGAIN);
		if (out->again_value < 1024)
			return -EINVAL;
	}
	if (tx_isp_tuning_load_u32(bytes, T41_EXPR_MAX_DGAIN_MODE)) {
		out->max_dgain_manual = 1;
		out->max_dgain = tx_isp_tuning_load_u32(bytes, T41_EXPR_MAX_DGAIN);
		if (out->max_dgain < 1024)
			return -EINVAL;
	}
	mode = tx_isp_tuning_load_u32(bytes, T41_EXPR_MAX_IT_MODE);
	if (mode == T41_OPS_MANUAL) {
		out->max_integration =
			tx_isp_tuning_load_u32(bytes, T41_EXPR_MAX_IT);
		if (!out->max_integration)
			return -EINVAL;
	}
	mode = tx_isp_tuning_load_u32(bytes, T41_EXPR_MAX_AGAIN_MODE);
	if (mode == T41_OPS_MANUAL) {
		out->max_again_x1024 =
			tx_isp_tuning_load_u32(bytes, T41_EXPR_MAX_AGAIN);
		if (out->max_again_x1024 < 1024)
			return -EINVAL;
	}
	return 0;
}

static int t41_scence_mode_check(u32 mode, int must_be_off)
{
	if (mode > TX_ISP_TUNING_T41_AE_SCENCE_GLOBAL)
		return -EINVAL;
	if (must_be_off && mode > TX_ISP_TUNING_T41_AE_SCENCE_DISABLE)
		return -EOPNOTSUPP;
	return 0;
}

int tx_isp_tuning_t41_ae_scence_parse(const void *in, unsigned int in_bytes,
				      u32 *comp_en, u32 *comp)
{
	return tx_isp_tuning_t41_ae_scence_parse_ex(in, in_bytes, 0, comp_en,
						    comp);
}

/* vendor_ae: the translated stock AE takes the whole block
 * (tisp_ae_api_set_scene_par), so HLC, BLC and the AE start point may come
 * back from a Get -> Set round trip in any mode (openimp #1259). */
int tx_isp_tuning_t41_ae_scence_parse_ex(const void *in, unsigned int in_bytes,
					 int vendor_ae, u32 *comp_en,
					 u32 *comp)
{
	const u8 *bytes = in;
	int off = !vendor_ae;
	u32 en;
	int ret;

	if (!in || !comp_en || !comp ||
	    in_bytes < TX_ISP_TUNING_T41_AE_SCENCE_BYTES)
		return -EINVAL;
	/* HLC, BLC and the AE start point have no open-AE implementation. */
	ret = t41_scence_mode_check(tx_isp_tuning_load_u32(bytes, 0), off);
	if (!ret)
		ret = t41_scence_mode_check(tx_isp_tuning_load_u32(bytes, 8), off);
	if (!ret)
		ret = t41_scence_mode_check(tx_isp_tuning_load_u32(bytes, 24), off);
	if (ret)
		return ret;
	en = tx_isp_tuning_load_u32(bytes, 16);
	ret = t41_scence_mode_check(en, 0);
	if (ret)
		return ret;
	*comp_en = en;
	*comp = TX_ISP_TUNING_T41_AE_COMP_NEUTRAL;
	/* Stock stores AeTargetComp for ROI and GLOBAL enable alike. */
	if (en >= TX_ISP_TUNING_T41_AE_SCENCE_ROI) {
		*comp = tx_isp_tuning_load_u32(bytes, 20);
		if (*comp > 255)
			return -EINVAL;
	}
	return 0;
}

int tx_isp_tuning_t41_ae_scence_pack(void *out, unsigned int out_bytes,
	const struct tx_isp_tuning_t41_ae_scence *values)
{
	u8 *bytes = out;

	if (!out || !values || out_bytes < TX_ISP_TUNING_T41_AE_SCENCE_BYTES)
		return -EINVAL;
	memset(bytes, 0, TX_ISP_TUNING_T41_AE_SCENCE_BYTES);
	/* HLC, BLC and AE start report DISABLE like stock before any set
	 * (tisp_ae_api_get_scene_par, md5 10534b89 0x2bc60 / 0x2bda8): an
	 * AUTO (0) start mode sent back by Get -> Set restarts the stock AE
	 * from start EV 0 (openimp #1259). */
	tx_isp_tuning_store_u32(bytes, 0, TX_ISP_TUNING_T41_AE_SCENCE_DISABLE);
	tx_isp_tuning_store_u32(bytes, 8, TX_ISP_TUNING_T41_AE_SCENCE_DISABLE);
	tx_isp_tuning_store_u32(bytes, 24, TX_ISP_TUNING_T41_AE_SCENCE_DISABLE);
	tx_isp_tuning_store_u32(bytes, 16, values->comp_en);
	tx_isp_tuning_store_u32(bytes, 20, values->comp);
	tx_isp_tuning_store_u32(bytes, 32, values->luma);
	tx_isp_tuning_store_u32(bytes, 36, values->luma);
	bytes[40] = values->stable ? 1 : 0;
	tx_isp_tuning_store_u32(bytes, 44, values->target);
	tx_isp_tuning_store_u32(bytes, 48, values->ae_mean);
	return 0;
}

/* AeTargetComp scales the AE target linearly, 128 = calibrated target,
 * clamped to the 8-bit luma range. */
u32 tx_isp_tuning_t41_ae_comp_target(u32 target_q8, u32 comp)
{
	u64 scaled;

	if (comp == TX_ISP_TUNING_T41_AE_COMP_NEUTRAL)
		return target_q8;
	scaled = ((u64)target_q8 * comp) >> 7;	/* / 128 */
	if (scaled < (1U << 8))
		scaled = 1U << 8;
	if (scaled > (255U << 8))
		scaled = 255U << 8;
	return (u32)scaled;
}

int tx_isp_tuning_t41_module_ratio_parse(const void *in, unsigned int in_bytes,
	struct tx_isp_tuning_t41_ratio_unit *units, unsigned int count)
{
	const u8 *bytes = in;
	unsigned int i;

	if (!in || !units || in_bytes < TX_ISP_TUNING_T41_MODULE_RATIO_BYTES ||
	    count > TX_ISP_TUNING_T41_MODULE_RATIO_UNITS)
		return -EINVAL;
	for (i = 0; i < count; i++) {
		units[i].en = tx_isp_tuning_load_u32(bytes, i * 8);
		if (units[i].en > 1)
			return -EINVAL;
		units[i].ratio = bytes[i * 8 + 4];
	}
	return 0;
}

int tx_isp_tuning_t41_module_ratio_pack(void *out, unsigned int out_bytes,
	const struct tx_isp_tuning_t41_ratio_unit *units, unsigned int count)
{
	u8 *bytes = out;
	unsigned int i;

	if (!out || !units || out_bytes < TX_ISP_TUNING_T41_MODULE_RATIO_BYTES ||
	    count > TX_ISP_TUNING_T41_MODULE_RATIO_UNITS)
		return -EINVAL;
	memset(bytes, 0, TX_ISP_TUNING_T41_MODULE_RATIO_BYTES);
	for (i = 0; i < count; i++) {
		tx_isp_tuning_store_u32(bytes, i * 8, units[i].en);
		bytes[i * 8 + 4] = (u8)units[i].ratio;
	}
	return 0;
}
