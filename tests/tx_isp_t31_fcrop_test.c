/* Host test of driver/t31/tx_isp_t31_fcrop.h (T31 front crop decisions). */
#include <assert.h>
#include <stdio.h>

#include "../driver/t31/tx_isp_t31_fcrop.h"

int main(void)
{
	u32 w, h;

	assert(t31_fcrop_axis_ok(1280, 1280, 0));
	assert(!t31_fcrop_axis_ok(1279, 1280, 0));
	assert(t31_fcrop_axis_ok(1000, 1100, 10));
	assert(!t31_fcrop_axis_ok(1000, 1101, 10));
	/* 2.0x allowed at 100; anything above is clamped to 100 (2.5x hung) */
	assert(t31_fcrop_axis_ok(960, 1920, 100));
	assert(!t31_fcrop_axis_ok(768, 1920, 150));
	assert(!t31_fcrop_axis_ok(959, 1920, 1000));
	assert(t31_fcrop_axis_ok(960, 1920, 0xffffffffu));

	/* default parameter value = the safe maximum (vendor enlarges) */
	assert(T31_FCROP_UPSCALE_DEFAULT_PCT == 100);
	/* 1920x1080 main + 640x360 sub under a 960x540 window: both fit at 2.0x */
	assert(t31_fcrop_chan_fits(3, 0, (1920u << 16) | 1080, 1920, 1080,
				   960, 540, T31_FCROP_UPSCALE_DEFAULT_PCT, 0, 0));
	assert(t31_fcrop_chan_fits(3, 1, (640u << 16) | 360, 640, 360,
				   960, 540, T31_FCROP_UPSCALE_DEFAULT_PCT, 0, 0));
	/* 768x432 (2.5x, hung the SoC) is still refused with the default */
	assert(!t31_fcrop_chan_fits(1, 0, (1920u << 16) | 1080, 1920, 1080,
				    768, 432, T31_FCROP_UPSCALE_DEFAULT_PCT, 0, 0));
	/* set-format of a 1920x1080 scaler channel under a 960x540 window */
	assert(!t31_fcrop_format_misfit(1, 960, 540, 2560, 1440, 1920, 1080,
					T31_FCROP_UPSCALE_DEFAULT_PCT));
	assert(t31_fcrop_format_misfit(1, 960, 540, 2560, 1440, 1920, 1080, 0));

	/* openimp #2707: 2.0x also needs the time.  Clocks per sensor line: */
	assert(t31_fcrop_line_clocks(200000000, 30u << 16 | 1, 1500) == 4444);
	assert(t31_fcrop_line_clocks(200000000, 25u << 16 | 1, 1350) == 5925);
	assert(t31_fcrop_line_clocks(200000000, 0, 1500) == 0);
	assert(t31_fcrop_line_clocks(200000000, 30u << 16 | 1, 0) == 0);
	{
		const u32 w4[3] = { 2560, 640, 0 }, h4[3] = { 1440, 360, 0 };
		const u32 w2[3] = { 1920, 640, 0 }, h2[3] = { 1080, 360, 0 };

		/* 4 MP main + sub from 1280x720 at 30 fps: 5440 of 4444 clocks */
		assert(!t31_fcrop_clock_ok(w4, h4, 1280, 720, 4444));
		/* 1080p + sub from 960x540: 4266 of 5925 clocks (ran clean), not with 100 MHz */
		assert(t31_fcrop_clock_ok(w2, h2, 960, 540, 5925));
		assert(!t31_fcrop_clock_ok(w2, h2, 960, 540, 2962));
		/* making smaller always fits, and an unknown clock refuses nothing */
		assert(t31_fcrop_clock_ok(w2, h2, 2560, 1440, 1));
		assert(t31_fcrop_clock_ok(w4, h4, 1280, 720, 0));
	}

	/* running ch0 main 1920x1080 scaled from 2560x1440 */
	assert(t31_fcrop_chan_fits(1, 0, (1920u << 16) | 1080, 1920, 1080,
				   1920, 1080, 0, &w, &h) && w == 1920 && h == 1080);
	assert(!t31_fcrop_chan_fits(1, 0, (1920u << 16) | 1080, 0, 0,
				    320, 180, 0, &w, &h));
	/* unscaled main = sensor size: any real window is refused (S2) */
	assert(!t31_fcrop_chan_fits(1, 0, (2560u << 16) | 1440, 2560, 1440,
				    1920, 1080, 0, 0, 0));
	/* stopped channel with a stale large size does not veto */
	assert(t31_fcrop_chan_fits(1, 1, (2560u << 16) | 1440, 2560, 1440,
				   320, 180, 0, 0, 0));
	/* running channel without a known size does not veto */
	assert(t31_fcrop_chan_fits(2, 1, 0, 0, 0, 320, 180, 0, 0, 0));
	/* cache larger than the register wins */
	assert(!t31_fcrop_chan_fits(1, 0, (640u << 16) | 360, 1920, 1080,
				    1280, 720, 0, &w, &h) && w == 1920);

	/* set-format under a 1280x720 window on a 2560x1440 sensor */
	assert(!t31_fcrop_format_misfit(1, 1280, 720, 2560, 1440, 640, 360, 0));
	assert(t31_fcrop_format_misfit(1, 1280, 720, 2560, 1440, 1920, 1080, 0));
	/* no scaler: output = window 1:1, only the sensor size is misfit */
	assert(!t31_fcrop_format_misfit(0, 1280, 720, 1280, 720, 0, 0, 0));
	assert(t31_fcrop_format_misfit(0, 1280, 720, 2560, 1440, 0, 0, 0));
	assert(t31_fcrop_format_misfit(0, 2560, 700, 2560, 1440, 0, 0, 0));

	/* last close drops any trace of a window */
	assert(!t31_fcrop_release_needed(0, 0, 0));
	assert(t31_fcrop_release_needed(1, 0, 0));
	assert(t31_fcrop_release_needed(0, 1, 0));
	assert(t31_fcrop_release_needed(0, 0, 1));

	printf("tx_isp_t31_fcrop_test: PASS\n");
	return 0;
}
