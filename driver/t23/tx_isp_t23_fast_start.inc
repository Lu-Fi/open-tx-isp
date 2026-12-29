/*
 * openimp #1173 stage 3: T23 kernel fast start (vendor Zeratul "K_MODE" prime of frame channel 0).
 *
 * Vendor reference (T23 Zeratul SDK 20250605, built-in ISP):
 *   - zeratul/single_camera/include/fast_start_common.h: Zeratul_Platform 1 (un-direct), TX_ISP_NRVBS 2,
 *     K_MODE 1, FRAME_CHANNEL_DEF_WIDTH/HEIGHT 1920x1080.
 *   - lib/isp-t23/tx-isp-fast.c: the start callback (tx_isp_riscv_hf_resize, called from the end of
 *     tx_isp_probe, libt23-firmware.o 0x15f2c/0x15f48) activates the modules, registers the sensor,
 *     set_input, get_buf/set_buf (NCU at ALIGN(rmem_base)), tx_isp_video_s_stream(1),
 *     tx_isp_video_link_setup(K_MODE), tx_isp_video_link_stream(1), then frame_channel0_fast_start(NCU end):
 *     kernel open, set_fmt NV12 w x h, reqbufs(nrvbs, USERPTR), set_channel_banks(nrvbs), QBUF nrvbs buffers
 *     at addr + i * w * align16(h) * 3 / 2, streamon - all with K_MODE (no user copies).
 *   - libt23-firmware.o: zbuffer_user_mask 0x114c4 (44 insns), zeratul_ignore_first_time 0x121e0
 *     (74 insns), called by frame_channel_open/set_fmt/reqbufs/set_channel_banks/qbuf/streamon: the first
 *     user call(s) of a primed channel return 0 and leave the running queue alone;
 *     tx_isp_video_s_stream 0x13ca0: the second call (the first one from user space) is skipped (.bss+1968).
 *     tx_isp_video_link_setup 0x1385c: a config equal to the active link returns 0.
 *
 * Lifted (bit-exact, tests/t23_zrt_oracle): zbuffer_user_mask, zeratul_ignore_first_time.
 * Glue (our modular driver; documented in driver/t23/README.md "Fast start"):
 *   - fast_start=1 module parameter (default 0 = unchanged), implies frame_path=1; not with direct_mode=1.
 *   - the vendor runs the sequence synchronously at the end of probe with a built-in sensor; our sensor is a
 *     separate module loaded after the ISP, so a kthread started at module init waits (<= 10 s) for the
 *     sensor subdev, then runs the vendor order through our own tx-isp / framechan ioctl handlers with
 *     KERNEL_DS (= K_MODE: the handlers' user copies take the kernel structures).
 *   - the kernel keeps its tx-isp session open (the vendor has no session count): a later library open is
 *     then the 2nd opener and does not re-initialise the running ISP; module exit closes it.
 *   - frame size: init_vw / init_vh / nrvbs module parameters, else the vendor kernel cmdline words
 *     init_vw= init_vh= nrvbs= (tx-isp-t23-device.c), else the sensor size (the vendor default 1920x1080
 *     assumes a 1080p sensor) and TX_ISP_NRVBS 2.
 *   - fs_chn0_paddr / fs_ncu_size (read-only parameters) report the primed layout to the library
 *     (OpenIMP RVBMPool0, stage 4): NCU at ALIGN(rmem base), ch0 buffers at NCU + ALIGN(NCU size).
 */
#define T23_FS_NRVBS		2	/* TX_ISP_NRVBS */
#define T23_FS_ALIGN(x)		(((x) + 0xfffU) & ~0xfffU)	/* ALIGN_ADDR / ALIGN_SIZE, 4 KiB */
#define T23_FS_MAX_DIM		4096	/* beyond vendor sanity bound (#1199 M3) */
#define T23_FS_MAX_NRVBS	8

static int t23_fast_start;
module_param_named(fast_start, t23_fast_start, int, 0444);
MODULE_PARM_DESC(fast_start, "kernel fast start of frame channel 0 like the vendor Zeratul SDK (implies frame_path=1), default 0 (openimp #1173)");
static int frame_channel_width;
module_param_named(init_vw, frame_channel_width, int, 0444);
MODULE_PARM_DESC(init_vw, "fast_start channel 0 width (else cmdline init_vw=, else sensor width)");
static int frame_channel_height;
module_param_named(init_vh, frame_channel_height, int, 0444);
MODULE_PARM_DESC(init_vh, "fast_start channel 0 height (else cmdline init_vh=, else sensor height)");
static int frame_channel_nrvbs;
module_param_named(nrvbs, frame_channel_nrvbs, int, 0444);
MODULE_PARM_DESC(nrvbs, "fast_start channel 0 buffers (else cmdline nrvbs=, else 2)");
static uint t23_fs_chn0_paddr;
module_param_named(fs_chn0_paddr, t23_fs_chn0_paddr, uint, 0444);
MODULE_PARM_DESC(fs_chn0_paddr, "fast_start: physical address of the primed channel 0 buffers (0 = not primed, or refused and no longer written)");
static uint t23_fs_ncu_size;
module_param_named(fs_ncu_size, t23_fs_ncu_size, uint, 0444);
MODULE_PARM_DESC(fs_ncu_size, "fast_start: size of the kernel NCU (MDNS) buffer at the rmem head");

/*
 * vendor globals of the Zeratul lib; channels 1/2 are never primed here (ZRT_BSC1/2_ENABLE 0).  Not static:
 * kept as real objects like the vendor's (the oracle reads them; static zero constants would be folded).
 */
int frame_channel1_width, frame_channel1_height, frame_channel1_nrvbs;
int frame_channel2_width, frame_channel2_height, frame_channel2_nrvbs;
int fs1_zbuffer_type, fs2_zbuffer_type;

static int t23_fs_primed;		/* ch0 queue owned by the kernel prime: ignore-first-time active */
static uint32_t t23_fs_refused_end;	/* end of refused primed buffers the MSCA may still write, 0 = none (#2548) */
static int t23_fs_kmode;		/* K_MODE: the kernel prime is calling the handlers */
static int t23_fs_sstream_armed;	/* vendor tx_isp_video_s_stream .bss+1968: the prime did s_stream (#1199 M1) */
static int t23_fs_abandon;		/* a user open gave up waiting: the prime must not start any more (#1199 L4) */
static DEFINE_MUTEX(t23_fs_lock);	/* prime steps vs. teardown (sensor going, last user close, exit) */
static int t23_fs_cnt[6][3];		/* per handler and channel (vendor .bss 1024.. counters) */
static struct task_struct *t23_fs_task;
static DECLARE_COMPLETION(t23_fs_done);	/* the prime thread finished (primed or given up) */
static struct file t23_fs_kf_isp, t23_fs_kf_ch0;
static int t23_fs_isp_open, t23_fs_ch0_open;

/*
 * Vendor zbuffer_user_mask(chn) (libt23-firmware.o 0x114c4), lifted.  Channel 0 is kernel-buffered in the
 * un-direct mode only; channels 1/2 when their zbuffer type is CACHE_INTO_RMEM (2).  As in the vendor, a
 * channel 1 that is not RMEM falls through to the channel 2 test.
 */
noinline int zbuffer_user_mask(int chn)
{
	if (t23_ivdc_direct_mode) {
		if (chn == 1)
			goto ch1;
		if (chn == 2)
			goto ch2;
		if (chn != 0)
			isp_printf(2, "not support this index %d\n", chn);
		return 0;
	}
	if (chn == 1)
		goto ch1;
	if (chn == 2)
		goto ch2;
	return (unsigned int)chn < 1;
ch1:
	if (fs1_zbuffer_type == 2)
		return 1;
ch2:
	return fs2_zbuffer_type == 2;
}

/*
 * Vendor zeratul_ignore_first_time(count, chn, kmode, limit) (libt23-firmware.o 0x121e0), lifted: a user
 * call (kmode 0) on a kernel-buffered channel counts and is ignored while the old count < limit.
 */
noinline int zeratul_ignore_first_time(int *count, int chn, int kmode, int limit)
{
	int n;

	if (chn == 1) {
		if (kmode || !frame_channel1_nrvbs || !frame_channel1_width || !frame_channel1_height)
			return 0;
		if (!zbuffer_user_mask(1))
			return 0;
	} else if (chn == 2) {
		if (kmode || !frame_channel2_nrvbs || !frame_channel2_width || !frame_channel2_height)
			return 0;
		if (!zbuffer_user_mask(2))
			return 0;
	} else if (chn != 0) {
		isp_printf(2, "not support this index %d\n", chn);
		return 0;
	} else {
		if (kmode)
			return 0;
		if (!zbuffer_user_mask(0))
			return 0;
	}
	n = *count;
	*count = n + 1;
	return n < limit;
}

/* glue: the vendor handlers' call sites (only while the kernel prime owns channel 0) */
static int t23_fs_ignore(int slot, uintptr_t chan, int limit)
{
	uint32_t idx;

	if (!t23_fs_primed || FC_BAD(chan))
		return 0;
	idx = FC32(chan, 0x2c0);
	if (idx >= 3)
		return 0;
	return zeratul_ignore_first_time(&t23_fs_cnt[slot][idx], idx, t23_fs_kmode, limit);
}

/*
 * glue: vendor tx_isp_video_s_stream counter - the 2nd call (the first from user space) is skipped.  The
 * vendor's 1st call is always the prime's own s_stream (built-in sensor, synchronous probe); ours may not
 * run (no sensor, no rmem=, failed step), so only a prime that really streamed arms the skip, and closing
 * the kernel session disarms it (#1199 M1).
 */
static int t23_fs_sstream_skip(void)
{
	if (!t23_fast_start || t23_fs_kmode || !t23_fs_sstream_armed)
		return 0;
	t23_fs_sstream_armed = 0;
	return 1;
}

/* the kernel prime's own files: no sensor pin, no prime wait */
static int t23_fs_kfile(struct file *file)
{
	return file && (file == &t23_fs_kf_isp || file == &t23_fs_kf_ch0);
}

/*
 * Close what the prime opened (caller holds t23_fs_lock, not K_MODE): channel 0 first, then the kernel
 * tx-isp session (its last close runs the normal teardown).  The reported layout is cleared so a later
 * library does not reserve the old fast-start head (#1199 L2).
 */
static void t23_fs_close_locked(void)
{
	t23_fs_primed = 0;
	t23_fs_sstream_armed = 0;
	t23_fs_chn0_paddr = 0;
	t23_fs_ncu_size = 0;
	if (t23_fs_ch0_open)
		frame_channel_release(NULL, &t23_fs_kf_ch0);
	t23_fs_ch0_open = 0;
	if (t23_fs_isp_open) {
		t23_fs_isp_open = 0;
		regtrace_tx_isp_release(NULL, &t23_fs_kf_isp);
	}
}

/*
 * The sensor module is going (i2c driver removal / subdev deinit, sensor still alive).  The prime session
 * holds no sensor pin (#1199 M2), so "rmmod sensor" without any streamer reaches here: stop the kernel
 * channel 0 and close the kernel session while the sensor can still be streamed off.  A user session pins
 * the sensor, so this only runs with the kernel session alone.
 */
static void t23_fs_sensor_going(void)
{
	if (!t23_fast_start)
		return;
	mutex_lock(&t23_fs_lock);
	if (t23_fs_isp_open && atomic_read(&regtrace_tx_isp_open_count) == 1) {
		printk(KERN_NOTICE "t23: fast_start: sensor going, kernel channel 0 stopped\n");
		t23_fs_close_locked();
	}
	mutex_unlock(&t23_fs_lock);
}

/*
 * openimp #1206: DESTROY_LINKS of a user session while the kernel prime still streams channel 0 (a session
 * without FrameSource, e.g. Open/AddSensor/EnableSensor/DisableSensor): stop channel 0 and close the kernel
 * session like on a sensor removal, so the user's DisableSensor unlinks free pads and stops the sensor, and
 * the next session starts on an un-primed ISP.  Not in K_MODE (the prime's own calls).
 */
static void t23_fs_user_unlink(void)
{
	if (!t23_fast_start || t23_fs_kmode)
		return;
	mutex_lock(&t23_fs_lock);
	if (t23_fs_primed && t23_fs_isp_open) {
		printk(KERN_NOTICE "t23: fast_start: links destroyed while the kernel channel 0 streams, kernel channel 0 stopped\n");
		t23_fs_close_locked();
	}
	mutex_unlock(&t23_fs_lock);
}

/*
 * openimp #2547 (beyond vendor): the vendor ignores the first user setup of the primed channel unread, so the
 * first client with another picture or buffer count kept the kernel's queue and got QBUF -EINVAL.  The setup
 * that would be ignored is looked at first; if it does not fit the prime, the kernel's channel 0 stops and the
 * user's call sets the channel up like any later client's.  The ISP and the kernel session keep running.
 */
static int t23_fs_first(int slot, uintptr_t chan)
{
	return t23_fs_primed && !t23_fs_kmode && !FC_BAD(chan) && FC32(chan, 0x2c0) == 0 && !t23_fs_cnt[slot][0];
}

/* struct frame_image_format words: does the user's format give the picture the kernel queue already holds? */
static int t23_fs_fmt_fits(const uint32_t *f)
{
	uint32_t w = frame_channel_width, h = frame_channel_height;

	if (f[1] != w || f[2] != h || f[3] != 0x3231564e)
		return 0;
	if ((f[18] & 0xff) ? f[19] != w || f[20] != h :		/* scaler off: the sensor size */
	    regtrace_t23_source_sensor_width != w || regtrace_t23_source_sensor_height != h)
		return 0;
	if ((f[13] & 0xff) && (f[14] || f[15] || f[16] != w || f[17] != h))
		return 0;
	return !(f[23] & 0xff);					/* front crop */
}

/*
 * openimp #2548: a refused prime leaves the MSCA output on (as stock), and with an empty address FIFO it goes on
 * writing the last primed buffer.  The FIFO keeps its order: the first finished channel 0 frame outside the primed
 * range shows that every primed address has been used up.  From then on fs_chn0_paddr reads 0 and the library may
 * give the range to somebody else.  Core interrupt, before the frame is handed out.
 */
static void t23_fs_ch0_frame(uint32_t y, uint32_t uv)
{
	uint32_t a = t23_fs_chn0_paddr, e = t23_fs_refused_end;

	if (!e || !y || (y >= a && y < e) || (uv >= a && uv < e))
		return;
	t23_fs_refused_end = 0;
	t23_fs_chn0_paddr = 0;
}

/* stop the kernel's channel 0 and open it again for the user (whose own open was ignored) */
static int t23_fs_drop(const char *why)
{
	int ret = 0;

	mutex_lock(&t23_fs_lock);
	if (t23_fs_primed) {
		printk(KERN_NOTICE "t23: fast_start: %s differs from the prime (%dx%d x%d), kernel channel 0 stopped\n",
		       why, frame_channel_width, frame_channel_height, frame_channel_nrvbs);
		t23_fs_primed = 0;
		frame_channel_release(NULL, &t23_fs_kf_ch0);
		t23_fs_ch0_open = 0;		/* the channel is the user's now */
		t23_fs_refused_end = t23_fs_chn0_paddr + frame_channel_nrvbs *
			(frame_channel_width * ((frame_channel_height + 0xf) & ~0xfU) * 3 / 2);
		ret = frame_channel_open(NULL, &t23_fs_kf_ch0);
	}
	mutex_unlock(&t23_fs_lock);
	return ret;
}

/* first user SET_FMT; a channel the user already closed once (not running) has nothing left to adopt */
static int t23_fs_check_fmt(uintptr_t chan, unsigned long arg)
{
	uint32_t f[28];

	if (!t23_fs_first(1, chan) || private_copy_from_user(f, (const void __user *)arg, sizeof(f)))
		return 0;
	if (FC32(chan, 0x2d0) == T23_MODULE_RUNNING && t23_fs_fmt_fits(f))
		return 0;
	return t23_fs_drop("channel 0 format");
}

/* first user REQBUFS: another buffer count; the ignored SET_FMT (it fitted) is made up for */
static int t23_fs_check_count(uintptr_t chan, unsigned long arg)
{
	uint32_t f[28], count;
	mm_segment_t old_fs;
	int ret;

	if (!t23_fs_first(2, chan) || private_copy_from_user(&count, (const void __user *)arg, sizeof(count)) ||
	    count == (uint32_t)frame_channel_nrvbs)
		return 0;
	memcpy(f, FCP(chan, 0x23c), sizeof(f));
	ret = t23_fs_drop("channel 0 buffer count");
	if (ret)
		return ret;
	old_fs = get_fs();
	set_fs(KERNEL_DS);
	ret = frame_channel_vidioc_set_fmt(chan, (uint32_t)(uintptr_t)f);
	set_fs(old_fs);
	return ret;
}

static void t23_fs_cmdline(void)
{
	struct file *file;
	char *buf, *p;
	ssize_t n;

	buf = kzalloc(2048, GFP_KERNEL);
	if (!buf)
		return;
	file = filp_open("/proc/cmdline", O_RDONLY, 0);
	if (!IS_ERR(file)) {
		n = kernel_read(file, 0, buf, 2047);
		filp_close(file, NULL);
		if (n > 0) {
			p = strstr(buf, "init_vw=");
			if (!frame_channel_width && p)
				frame_channel_width = simple_strtoul(p + 8, NULL, 0);
			p = strstr(buf, "init_vh=");
			if (!frame_channel_height && p)
				frame_channel_height = simple_strtoul(p + 8, NULL, 0);
			p = strstr(buf, "nrvbs=");
			if (!frame_channel_nrvbs && p && (p == buf || p[-1] == ' '))
				frame_channel_nrvbs = simple_strtoul(p + 6, NULL, 0);
		}
	}
	kfree(buf);
}

static long t23_fs_isp_ioctl(unsigned int cmd, void *arg)
{
	return regtrace_tx_isp_ioctl(&t23_fs_kf_isp, cmd, (unsigned long)arg);
}

static long t23_fs_ch0_ioctl(unsigned int cmd, void *arg)
{
	return frame_channel_unlocked_ioctl(&t23_fs_kf_ch0, cmd, (unsigned long)arg);
}

#define T23_FS_STEP(what, expr) do { ret = (expr); if (ret < 0) { \
	printk(KERN_ERR "t23: fast_start: %s failed (%ld)\n", what, ret); goto out; } } while (0)

/* the vendor start sequence (tx-isp-fast.c, Zeratul_Platform 1) through our handlers */
static int t23_fs_thread(void *unused)
{
	struct regtrace_isp_buf_info ncu = { 0 };
	uint32_t f[28], req[5], b[0x11], w, h, code, size, addr, i;
	u64 need, rend;
	int32_t word, link = 0;
	uintptr_t chan;
	unsigned long t0 = jiffies;
	mm_segment_t old_fs;
	long ret = 0;

	(void)unused;
	/*
	 * the sensor module registers after us: wait for its subdev AND its chip ident (vendor: built-in sensor,
	 * registered and identified before the fast-start sequence).  #1720: the subdev appears in the sensor
	 * probe, before modprobe's g_chip_ident (pwdn/reset sequence, ~100 ms); priming then ran a second
	 * g_chip_ident from s_stream concurrently, its pwdn/0x3004 writes hit the first one mid-reset and the
	 * sensor stopped answering (-EIO) until the sensor module was reloaded.
	 */
	while (regtrace_t23_sensor_mbus(&w, &h, &code) || !w || !h ||
	       !TX_ISP_READ_ONCE(regtrace_t23_sensor_identified)) {
		if (kthread_should_stop() || time_after(jiffies, t0 + 10 * HZ)) {
			printk(KERN_ERR "t23: fast_start: no identified sensor after 10 s, not primed\n");
			goto done;
		}
		msleep(5);
	}
	t23_fs_cmdline();
	if (!frame_channel_width || !frame_channel_height) {
		frame_channel_width = w;
		frame_channel_height = h;
	}
	if (!frame_channel_nrvbs)
		frame_channel_nrvbs = T23_FS_NRVBS;
	if (!TX_ISP_READ_ONCE(tx_isp_rmem_window.state))
		tx_isp_rmem_probe();
	if (TX_ISP_READ_ONCE(tx_isp_rmem_window.state) != 1) {
		printk(KERN_ERR "t23: fast_start: no rmem= on the cmdline, not primed\n");
		goto done;
	}
	/* beyond vendor (#1199 M3): sizes the ISP will DMA with; the rmem end is checked after get_buf */
	if (frame_channel_width < 1 || frame_channel_width > T23_FS_MAX_DIM ||
	    frame_channel_height < 1 || frame_channel_height > T23_FS_MAX_DIM ||
	    frame_channel_nrvbs < 1 || frame_channel_nrvbs > T23_FS_MAX_NRVBS) {
		printk(KERN_ERR "t23: fast_start: ch0 %dx%d x%d out of range, not primed\n",
		       frame_channel_width, frame_channel_height, frame_channel_nrvbs);
		goto done;
	}

	mutex_lock(&t23_fs_lock);
	/* a user session that gave up waiting (or opened anyway) owns the ISP: never prime under it (#1199 L4) */
	if (t23_fs_abandon || atomic_read(&regtrace_tx_isp_open_count)) {
		mutex_unlock(&t23_fs_lock);
		printk(KERN_ERR "t23: fast_start: /dev/tx-isp already in use, not primed\n");
		goto done;
	}
	old_fs = get_fs();
	set_fs(KERNEL_DS);		/* K_MODE */
	t23_fs_kmode = 1;
	regtrace_tx_isp_open(NULL, &t23_fs_kf_isp);	/* modules activated like the vendor loop */
	t23_fs_isp_open = 1;
	memset(f, 0, 0x50);
	T23_FS_STEP("register sensor", t23_fs_isp_ioctl(REGTRACE_T23_REGISTER_SENSOR, f));
	T23_FS_STEP("get_buf", t23_fs_isp_ioctl(REGTRACE_TX_ISP_GET_BUF, &ncu));
	ncu.paddr = T23_FS_ALIGN(tx_isp_rmem_window.base);
	size = frame_channel_width * ((frame_channel_height + 0xf) & ~0xfU) * 3 / 2;
	/* beyond vendor (#1199 M3): NCU + all ch0 buffers must end inside rmem before the ISP DMAs there */
	need = (u64)ncu.paddr + T23_FS_ALIGN(ncu.size) + (u64)size * frame_channel_nrvbs;
	rend = (u64)tx_isp_rmem_window.base + tx_isp_rmem_window.size;
	if (need > rend) {
		ret = -ENOMEM;
		printk(KERN_ERR "t23: fast_start: NCU 0x%x + ch0 %dx%d x%d end at 0x%llx, past rmem end 0x%llx, not primed\n",
		       ncu.size, frame_channel_width, frame_channel_height, frame_channel_nrvbs,
		       (unsigned long long)need, (unsigned long long)rend);
		goto out;
	}
	T23_FS_STEP("set_buf", t23_fs_isp_ioctl(REGTRACE_TX_ISP_SET_BUF, &ncu));
	T23_FS_STEP("s_stream", t23_fs_isp_ioctl(REGTRACE_T23_VIDIOC_STREAMON, NULL));
	t23_fs_sstream_armed = 1;		/* the next (first user) s_stream call is the vendor's skipped one */
	T23_FS_STEP("link_setup", t23_fs_isp_ioctl(0x800456d0U, &link));
	T23_FS_STEP("link_stream", t23_fs_isp_ioctl(0x800456d2U, NULL));

	/* frame_channel0_fast_start(NCU end) */
	addr = ncu.paddr + T23_FS_ALIGN(ncu.size);
	chan = t23_vfp_fs_sd ? FC32(t23_vfp_fs_sd, 0xdc) : 0;
	if (FC_BAD(chan)) {
		ret = -ENODEV;
		printk(KERN_ERR "t23: fast_start: no frame channel 0\n");
		goto out;
	}
	t23_fs_kf_ch0.private_data = (void *)chan;
	T23_FS_STEP("frame_channel_open", frame_channel_open(NULL, &t23_fs_kf_ch0));
	t23_fs_ch0_open = 1;
	memset(f, 0, sizeof(f));
	f[0] = 1;				/* V4L2_BUF_TYPE_VIDEO_CAPTURE */
	f[1] = f[16] = f[19] = frame_channel_width;	/* pix.width, crop_width, scaler_out_width */
	f[2] = f[17] = f[20] = frame_channel_height;
	f[3] = 0x3231564e;			/* V4L2_PIX_FMT_NV12 */
	f[4] = 0;				/* V4L2_FIELD_ANY */
	f[7] = 8;				/* V4L2_COLORSPACE_SRGB */
	f[18] = 1;				/* scaler_enable */
	f[21] = 0;				/* rate_bits */
	f[22] = 1;				/* rate_mask */
	T23_FS_STEP("set_fmt", t23_fs_ch0_ioctl(0xc07056c3U, f));
	memset(req, 0, sizeof(req));
	req[0] = frame_channel_nrvbs;
	req[1] = 1;
	req[2] = 2;				/* V4L2_MEMORY_USERPTR */
	T23_FS_STEP("reqbufs", t23_fs_ch0_ioctl(0xc0145608U, req));
	word = frame_channel_nrvbs;
	T23_FS_STEP("set_channel_banks", t23_fs_ch0_ioctl(0x800456c5U, &word));
	for (i = 0; i < (uint32_t)frame_channel_nrvbs; i++) {
		memset(b, 0, sizeof(b));
		b[0] = i;			/* index */
		b[1] = 1;			/* type */
		b[12] = 2;			/* memory USERPTR */
		b[13] = addr + i * size;	/* m.userptr */
		b[14] = size;			/* length */
		T23_FS_STEP("qbuf", t23_fs_ch0_ioctl(0xc044560fU, b));
	}
	word = 1;
	T23_FS_STEP("streamon", t23_fs_ch0_ioctl(0x80045612U, &word));
	t23_fs_ncu_size = ncu.size;
	t23_fs_chn0_paddr = addr;
	t23_fs_primed = 1;
	printk(KERN_NOTICE "t23: fast_start: ch0 %dx%d x%d primed at 0x%08x (NCU 0x%08x+0x%x), %u ms after load\n",
	       frame_channel_width, frame_channel_height, frame_channel_nrvbs, addr, ncu.paddr, ncu.size,
	       jiffies_to_msecs(jiffies - t0));
out:
	t23_fs_kmode = 0;
	set_fs(old_fs);
	if (!t23_fs_primed) {
		/* a failed prime closes its session: no half-set-up ISP for the user (#1199 L3), sensor free (M2) */
		t23_fs_close_locked();
		printk(KERN_ERR "t23: fast_start: prime failed (%ld), kernel session closed\n", ret);
	}
	mutex_unlock(&t23_fs_lock);
	complete_all(&t23_fs_done);
	if (t23_fs_primed) {
		/* first done frame of the primed queue (frame_chan_event counts +0x224) */
		while (t23_fs_primed && !FC32(chan, 0x224) && !kthread_should_stop() && time_before(jiffies, t0 + 15 * HZ))
			msleep(1);
		if (FC32(chan, 0x224))
			printk(KERN_NOTICE "t23: fast_start: first ch0 frame %u ms after load\n",
			       jiffies_to_msecs(jiffies - t0));
	}
done:
	complete_all(&t23_fs_done);
	while (!kthread_should_stop())
		msleep(50);
	return 0;
}
#undef T23_FS_STEP

static void t23_fs_start(void)
{
	struct task_struct *t;

	t = kthread_run(t23_fs_thread, NULL, "t23_fast_start");
	if (IS_ERR(t)) {
		printk(KERN_ERR "t23: fast_start: kthread failed (%ld)\n", PTR_ERR(t));
		complete_all(&t23_fs_done);	/* nothing to wait for */
		return;
	}
	t23_fs_task = t;
}

/*
 * glue: the vendor has no tx-isp session count, so a streamer's close of /dev/tx-isp runs the full vendor
 * release on the primed ISP.  Ours: when the last user session closes and only the kernel's prime session is
 * left, close that one too (last-close teardown, sensor unpinned), so the state after the first streamer is
 * the same as without fast start and the modules can be unloaded.
 */
static void t23_fs_after_release(struct file *file)
{
	if (!t23_fs_isp_open || t23_fs_kfile(file) ||
	    atomic_read(&regtrace_tx_isp_open_count) != 1)
		return;
	mutex_lock(&t23_fs_lock);
	if (t23_fs_isp_open && atomic_read(&regtrace_tx_isp_open_count) == 1) {
		/* channel 0 stays with the user's last close; the kernel ch0 file goes at module exit */
		t23_fs_primed = 0;
		t23_fs_sstream_armed = 0;
		t23_fs_chn0_paddr = 0;		/* #1199 L2: a later library must not reserve the old head */
		t23_fs_ncu_size = 0;
		t23_fs_isp_open = 0;
		regtrace_tx_isp_release(NULL, &t23_fs_kf_isp);
	}
	mutex_unlock(&t23_fs_lock);
}

/*
 * glue: the vendor runs the prime inside probe, before /dev/tx-isp exists.  Ours runs in a thread after the
 * sensor module loaded, so a streamer started right away would race it (its first library allocation would
 * miss the reported layout).  A user open of /dev/tx-isp or /dev/framechan* waits for the prime (bounded by
 * the thread's 10 s sensor wait).  The completion exists from module load, so an open between the device
 * registration and the thread start waits too (#1199 L4); a user that times out stops the prime for good.
 */
static void t23_fs_wait_prime(struct file *file)
{
	if (!t23_fast_start || t23_fs_kfile(file))
		return;
	if (wait_for_completion_timeout(&t23_fs_done, 12 * HZ))
		return;
	mutex_lock(&t23_fs_lock);
	t23_fs_abandon = 1;
	mutex_unlock(&t23_fs_lock);
}

/* module exit: stop the prime thread, stop channel 0 if still the kernel's, close the kernel session */
static void t23_fs_stop(void)
{
	if (!t23_fs_task)
		return;
	kthread_stop(t23_fs_task);
	t23_fs_task = NULL;
	mutex_lock(&t23_fs_lock);
	t23_fs_close_locked();
	mutex_unlock(&t23_fs_lock);
}
