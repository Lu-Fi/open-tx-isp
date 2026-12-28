/* t40_msca_off_image_2576_host.c: T40 scaler programmer on a register model, see check_t40_msca_off_image_2576.sh (openimp #2576).
 * For every on / off mask and zoom window: window, ratio, size and scale bits of all three outputs belong together, in the
 * registers and in the command list. */
#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define KERN_INFO ""
#define printk(...) ((void)0)
#define spin_lock_irqsave(l, f) ((void)(l), (f) = 1)
#define spin_unlock_irqrestore(l, f) ((void)(l), (void)(f))
#define REGTRACE_T40_MSCA_CFG_LOAD_REG 0x16010U
#define REGTRACE_T40_MSCA_WORK_CFG_REG 0x16028U
#define REGTRACE_T40_MSCA_CH_BANK_STRIDE 0x100U
#define REGTRACE_T40_MSCA_SHADOW_CMD_REG 0x50320U
#define REGTRACE_T40_MSCA_SHADOW_FIFO_REG 0x50324U
#define REGTRACE_T40_MSCA_SHADOW_STATUS_REG 0x50420U
#define REGTRACE_T40_MSCA_SHADOW_CMD_BEGIN 0x101U
#define REGTRACE_T40_MSCA_SHADOW_CMD_MASK_COMMIT 0x250102U

struct regtrace_frame_image_format {
	struct { uint32_t width, height; } pix;
	bool fcrop_enable;
	uint32_t fcrop_top, fcrop_left, fcrop_width, fcrop_height;
};
static bool regtrace_enable_t40_msca_cfg_program = true, regtrace_enable_t40_msca_shadow_fifo_program = true;
static bool regtrace_enable_t40_msca_scaler_level_control, regtrace_enable_t40_msca_oem_cfg_load, regtrace_t40_msca_cfg_direct;
static bool regtrace_t40_msca_clear_load_after_program, regtrace_t40_msca_oem_1602c;
static bool regtrace_t40_msca_scale_active_only = true;		/* the old source names it */
static bool regtrace_t40_msca_rewrite_full_size_late = true, regtrace_t40_msca_rewrite_coeffs_late = true;
static uint32_t regtrace_msca_ch_en, regtrace_t40_msca_cfg_1602c_value = 0x7400, regtrace_t40_msca_coeff_override = 0x40080;
static uint32_t regtrace_t40_msca_work_cfg_override = 0xffffffffU;
static uint32_t regtrace_t40_msca_cfg_last_full_width, regtrace_t40_msca_cfg_last_full_height;
static uint32_t regtrace_t40_msca_cfg_last_ratio[3], regtrace_t40_msca_cfg_last_source_height[3], regtrace_t40_msca_cfg_last_source_pos[3];
static uint32_t regtrace_t40_msca_cfg_last_source_width[3], regtrace_t40_msca_cfg_last_target_height[3], regtrace_t40_msca_cfg_last_target_width[3];
static uint32_t regtrace_t40_msca_cfg_read_after_write_ratio[3], regtrace_t40_msca_cfg_read_before_ratio[3];
static uint32_t regtrace_t40_msca_cfg_read_finish_ratio[3], regtrace_t40_msca_cfg_read_finish_size[3], regtrace_t40_msca_cfg_read_finish_window[3];
static uint32_t regtrace_t40_msca_cfg_read_finish_cfg_1602c, regtrace_t40_msca_cfg_read_finish_load_mask, regtrace_t40_msca_cfg_read_finish_work_cfg;
static uint32_t regtrace_t40_msca_cfg_program_count, regtrace_t40_msca_cfg_program_last_cfg, regtrace_t40_msca_cfg_program_last_work;
static uint32_t regtrace_t40_msca_oem_cfg_load_count, regtrace_t40_msca_oem_cfg_load_last_channel, regtrace_t40_msca_cfg_direct_count;
static uint32_t regtrace_t40_msca_shadow_fifo_count, regtrace_t40_msca_shadow_fifo_last_cmd, regtrace_t40_msca_shadow_fifo_last_pairs;
static uint32_t regtrace_t40_msca_shadow_fifo_last_status_after, regtrace_t40_msca_shadow_fifo_last_status_before;
static int regtrace_t40_msca_cfg_direct_last_ret;
static long regtrace_t40_msca_cfg_program_last_ret, regtrace_t40_msca_oem_cfg_load_last_ret, regtrace_t40_msca_shadow_fifo_last_ret;
static uint32_t mscaler_s0[465];

static uint32_t direct[0x1000], list[0x1000], pending;	/* 0x16000..0x19fff by word */
static int have;
static const uint32_t size_w[3] = { 1920, 640, 320 }, size_h[3] = { 1080, 360, 180 };
static uint32_t zw, zh, zx, zy;

static void put(uint32_t *m, uint32_t a, uint32_t v) { if (a >= 0x16000U && a < 0x1a000U) m[(a - 0x16000U) / 4] = v; }
static uint32_t get(const uint32_t *m, uint32_t a) { return m[(a - 0x16000U) / 4]; }
static int regtrace_core_write(uint32_t a, uint32_t v)
{
	if (a == REGTRACE_T40_MSCA_SHADOW_CMD_REG) {
		have = 0;
	} else if (a == REGTRACE_T40_MSCA_SHADOW_FIFO_REG) {
		if (have)
			put(list, v, pending);
		pending = v;
		have = !have;
	} else {
		put(direct, a, v);
	}
	return 0;
}
static int regtrace_core_read(uint32_t a, uint32_t *v) { *v = a >= 0x16000U && a < 0x1a000U ? get(direct, a) : 0; return 0; }
static void *t40_msca_lock(unsigned int s) { return &mscaler_s0[s]; }
static void regtrace_sensor_dimensions(int c, uint32_t *w, uint32_t *h) { *w = 3840; *h = 2160; }
static void regtrace_get_framechan_format(int c, struct regtrace_frame_image_format *f)
{
	memset(f, 0, sizeof(*f));
	f->pix.width = size_w[c];
	f->pix.height = size_h[c];
}
static void t40_az_override(int c, uint32_t fw, uint32_t fh, uint32_t *l, uint32_t *t, uint32_t *w, uint32_t *h)
{
	if (zw) { *l = zx; *t = zy; *w = zw; *h = zh; }
}
static void regtrace_t40_msca_target(const struct regtrace_frame_image_format *f, uint32_t sw, uint32_t sh, uint32_t *w, uint32_t *h)
{
	*w = f->pix.width; *h = f->pix.height;
}
static int regtrace_t40_msca_state_update_channel(int c, const struct regtrace_frame_image_format *f, const char *r) { return 0; }
static void regtrace_t40_msca_out_crop(uint32_t c, int a, uint32_t w, uint32_t h, uint32_t *pos, uint32_t *size, uint32_t *sw)
{
	*pos = 0; *size = w << 16 | h; *sw = w;
}
static uint32_t regtrace_t40_msca_oem_aux68(unsigned int c) { return 0; }
static uint32_t regtrace_t40_msca_oem_stride_s6(uint32_t g, const unsigned char *st, unsigned int k, uint32_t w, int *p, bool warn) { *p = -1; return w; }
static uint32_t regtrace_t40_msca_oem_stride_reg(const unsigned char *st, unsigned int k, uint32_t s) { return s; }
static uint32_t regtrace_t40_msca_partner_reg(int p, uint32_t o) { return 0; }
static int regtrace_t40_msca_scaler_level_control(uint32_t c) { return 0; }
static int regtrace_t40_msca_shadow_commit(const char *r) { return 0; }
static int regtrace_t40_msca_shadow_kick_834(const char *r) { return 0; }
static uint32_t regtrace_t40_msca_work_en_hw_value(uint32_t m) { return m; }
static int32_t Tzn_Msca_cfg_load(uint32_t s, uintptr_t st) { return 0; }

#include FN_FILE

static int check(const uint32_t *m, const char *name, uint32_t mask)
{
	uint32_t c, pos, win, size, ratio, w, h, bits = get(m, 0x16028), want = 0;
	int bad = 0;

	for (c = 0; c < 3; c++) {
		pos = get(m, 0x160a0 + 8 * c); win = get(m, 0x160a4 + 8 * c);
		size = get(m, 0x16100 + 0x100 * c); ratio = get(m, 0x16104 + 0x100 * c);
		w = win >> 16; h = win & 0xffff;
		if (ratio != (regtrace_msca_ratio(w, size >> 16) << 16 | regtrace_msca_ratio(h, size & 0xffff)) ||
		    (pos >> 16) + w > 3840 || (pos & 0xffff) + h > 2160 || pos != (zw ? zx << 16 | zy : 0) || w != (zw ? zw : 3840)) {
			printf("%s: on 0x%x output %u: window %ux%u at 0x%x with ratio 0x%x for size 0x%x\n", name, mask, c, w, h, pos, ratio, size);
			bad = 1;
		}
		want |= (w > (size >> 16)) << c | (h > (size & 0xffff)) << (c + 3);
	}
	if (bits != want) {
		printf("%s: on 0x%x scale bits 0x%x, windows need 0x%x\n", name, mask, bits, want);
		bad = 1;
	}
	return bad;
}
int main(void)
{
	static const uint32_t z[][4] = { { 0 }, { 1920, 1080, 64, 36 }, { 2560, 1440, 640, 360 }, { 3840, 2160, 0, 0 } };
	uint32_t mask, i;
	int bad = 0;

	for (i = 0; i < 4; i++)
		for (mask = 0; mask < 8; mask++) {
			zw = z[i][0]; zh = z[i][1]; zx = z[i][2]; zy = z[i][3];
			regtrace_msca_ch_en = mask;
			memset(direct, 0xff, sizeof(direct)); memset(list, 0xff, sizeof(list));
			if (regtrace_t40_msca_cfg_program(-1, "test"))
				bad = 1;
			bad |= check(direct, "registers", mask) | check(list, "list", mask);
		}
	if (!bad)
		printf("32 programs, window, ratio, size and scale bits of every output fit\n");
	return bad;
}
