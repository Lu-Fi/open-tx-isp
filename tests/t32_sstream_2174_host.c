/*
 * Host model of the T32/T33 /dev/tx-isp STREAMON / STREAMOFF state gates (openimp #2174).  check_t32_sstream_2174.sh
 * pastes t32_ioc_streamon / t32_ioc_streamoff / t32_ioc_stop_channels (core.c) and t32_fs_stop_streaming (fs.c)
 * (SS_BODIES).  Reference: the vendor ispcore_video_s_stream (tx-isp-t32.ko 0xb9880, tx-isp-t33.ko 0x100920,
 * transcribed in v_*): VI state < 3 -> -1; on: state 3 -> 4 + lib_tisp_stream_on once; off: state 4 -> every
 * channel in state 4 off, state 3.  Random op sequences; compared per op: rc, ISP stream on / off, channels.
 */
#include <stdio.h>
#include <string.h>
typedef unsigned int u32;
#define T32_MSCA_CHANNELS 3
#define T32_IOC_STREAMOFF 0x80085408U
#define T32_IOC_RELEASE_SENSOR 0x8
#define T32_IOC_OTHER 0x9
#define mutex_lock(m) ((void)(m))
#define mutex_unlock(m) ((void)(m))
#define isp_printf(l, ...) (prints++)
struct t32_vi { int input_on, streaming, sensor_off_due; };
struct t32_fchan { int op, streaming; };
static struct { int lock; struct t32_vi vi[1]; } core;
static struct t32_fchan fchan[T32_MSCA_CHANNELS];
static int bad_ptr;
struct t32_initarg { int w[2]; };
#define T32_GET(a, v) ((void)(v), bad_ptr ? -14 : 0)
static int prints, n_on, n_off, n_chstop, fail_next;
static int t32_sensor_stream(struct t32_vi *vi, int on)
{
	if (fail_next) { fail_next = 0; return -5; }
	if (on) n_on++; else n_off++;
	vi->streaming = on;
	return 0;
}
static void t32_fs_streamoff_locked(struct t32_fchan *f) { n_chstop++; f->streaming = 0; }
static void t32_fs_stop_streaming(void);
SS_BODIES
/* vendor transcription */
static int v_state, v_ch[T32_MSCA_CHANNELS], v_on, v_off, v_chstop;
static int v_streamon(void)
{
	if (v_state < 3) return -1;			/* 0xb98c4: "the device hasn't been inited!" */
	if (v_state == 3) { v_state = 4; v_on++; }	/* +300 = 4, lib_tisp_stream_on when +0xfac == 0 */
	return 0;
}
static int v_streamoff(void)
{
	int c;

	if (v_state < 3) return -1;
	if (v_state == 4) {
		for (c = 0; c < T32_MSCA_CHANNELS; c++)
			if (v_ch[c]) { v_ch[c] = 0; v_chstop++; }	/* ispcore_frame_channel_streamoff */
		v_state = 3; v_off++;
	}
	return 0;
}
static u32 rs = 2174;
static u32 rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
int main(void)
{
	struct t32_vi *vi = &core.vi[0];
	int fails = 0, seq, i, c, op, ro, rv;

	for (seq = 0; seq < 4000; seq++) {
		memset(&core, 0, sizeof(core)); memset(fchan, 0, sizeof(fchan)); memset(v_ch, 0, sizeof(v_ch));
		v_state = 2; v_on = v_off = v_chstop = n_on = n_off = n_chstop = 0;
		for (i = 0; i < 12; i++) {
			op = rnd() % 6;
			ro = rv = 0;
			if (op == 0) {			/* S_INPUT on: ISP core init -> state 3 */
				vi->input_on = 1;
				if (v_state < 3) v_state = 3;
			} else if (op == 1) {		/* S_INPUT off, only while stopped */
				if (vi->streaming) continue;
				vi->input_on = 0; v_state = 2;
			} else if (op == 2) {		/* a frame channel stream on (needs a streaming ISP for frames, not for the state) */
				c = rnd() % T32_MSCA_CHANNELS; fchan[c].streaming = 1; v_ch[c] = 1;
			} else if (op == 3 || op == 4) {
				ro = t32_ioc_streamon(vi); rv = v_streamon();
				if (op == 4 && vi->streaming) {	/* stop: ioctl prologue then the gate */
					t32_ioc_stop_channels(vi, T32_IOC_STREAMOFF, 0);
					ro = t32_ioc_streamoff(vi); rv = v_streamoff();
				}
			} else {
				t32_ioc_stop_channels(vi, T32_IOC_STREAMOFF, 0);
				ro = t32_ioc_streamoff(vi); rv = v_streamoff();
			}
			for (c = 0; c < T32_MSCA_CHANNELS; c++)
				if (fchan[c].streaming != v_ch[c]) break;
			if (ro != rv || n_on != v_on || n_off != v_off || n_chstop != v_chstop || c != T32_MSCA_CHANNELS ||
			    (vi->streaming != 0) != (v_state == 4)) {
				if (fails++ < 5)
					printf("FAIL: seq %d op %d: rc %d/%d on %d/%d off %d/%d ch %d/%d st %d/%d\n", seq, op, ro, rv,
					       n_on, v_on, n_off, v_off, n_chstop, v_chstop, vi->streaming, v_state);
				break;
			}
		}
	}
	/* openimp #2485: a STREAMOFF with a bad pointer answers -EFAULT later and stops nothing; RELEASE_SENSOR takes no block */
	memset(&core, 0, sizeof(core)); vi->input_on = vi->streaming = 1; fchan[0].streaming = fchan[2].streaming = 1; fchan[1].streaming = 0;
	bad_ptr = 1; n_chstop = 0;
	t32_ioc_stop_channels(vi, T32_IOC_STREAMOFF, 0);
	if (n_chstop || !fchan[0].streaming) { printf("FAIL: STREAMOFF with a bad pointer stopped channels\n"); fails++; }
	t32_ioc_stop_channels(vi, T32_IOC_RELEASE_SENSOR, 0);
	if (n_chstop != 2) { printf("FAIL: RELEASE_SENSOR stops %d channels\n", n_chstop); fails++; }
	bad_ptr = 0;
	/* other ioctls do not stop channels; a failed sensor stream on keeps the state */
	memset(&core, 0, sizeof(core)); memset(fchan, 0, sizeof(fchan)); n_chstop = 0;
	vi->input_on = 1; vi->streaming = 1; fchan[1].streaming = 1;
	t32_ioc_stop_channels(vi, T32_IOC_OTHER, 0);
	if (n_chstop || !fchan[1].streaming) { printf("FAIL: other ioctl stopped a channel\n"); fails++; }
	t32_ioc_stop_channels(vi, T32_IOC_RELEASE_SENSOR, 0);
	if (n_chstop != 1 || fchan[1].streaming) { printf("FAIL: RELEASE_SENSOR keeps the channel\n"); fails++; }
	vi->streaming = 0; fail_next = 1;
	if (t32_ioc_streamon(vi) != -5 || vi->streaming) { printf("FAIL: failed stream on\n"); fails++; }
	/* beyond vendor: input switched off while streaming, STREAMOFF still stops */
	vi->streaming = 1; vi->input_on = 0; n_off = 0;
	if (t32_ioc_streamoff(vi) != 0 || n_off != 1) { printf("FAIL: stream without input not stopped\n"); fails++; }
	vi->input_on = 0; vi->streaming = 0; prints = 0;
	if (t32_ioc_streamon(vi) != -1 || t32_ioc_streamoff(vi) != -1 || prints != 2) { printf("FAIL: not-inited message\n"); fails++; }
	printf("%s: %d fails\n", fails ? "FAIL" : "ok", fails);
	return fails != 0;
}
