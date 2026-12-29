/* Host model for check_t32_streamoff_2478.sh (openimp #2478): STREAMON / STREAMOFF with a failing sensor. */
#include <stdio.h>
#include <string.h>
#include <errno.h>
typedef int s32;
typedef int (*t32_sd_fn)(void *sd, void *arg);
#define T32_OPS_CORE 0
#define T32_CORE_INIT 0
#define T32_OPS_VIDEO 1
#define T32_VIDEO_S_STREAM 1
#define T32_SSTREAM_LINE 0
#define isp_printf(l, ...) ((void)0)
struct t32_vi { void *sd; int registered, input_on, streaming, sensor_off_due; unsigned int width, height; };
static int isp, ivdc, sensor;			/* running? */
static int fail, on_calls, off_calls, hw_off, bad;
static int s_stream(void *sd, void *arg)
{
	int on = *(s32 *)arg;

	if (on) on_calls++; else off_calls++;
	if (fail) return -EIO;
	sensor = on;
	return 0;
}
static int s_init(void *sd, void *arg) { return 0; }
static t32_sd_fn t32_sd_op(void *sd, int ops, int op) { return ops == T32_OPS_VIDEO ? s_stream : s_init; }
static int t32_ivdc_stream(int on) { ivdc = on; return 0; }
/* #2591: the first exposure goes to a streaming sensor, the ISP does not run yet; the pause starts before the stream off */
static void t32_ae_session_expo(unsigned int w, unsigned int h) { (void)w; (void)h; if (!sensor || isp) bad++; }
static void t32_ae_session_off(void) { if (!isp) bad++; }
static void t32_hw_stream_on(void) { if (!sensor || !ivdc) bad++; isp = 1; }
static void t32_hw_stream_off(void) { hw_off++; if (!isp) bad++; isp = 0; }
#include "bodies.h"
static int fails;
#define CHECK(c, m) do { if (!(c)) { fails++; printf("FAIL: %s (isp %d ivdc %d sensor %d streaming %d due %d on %d off %d)\n", m, isp, ivdc, sensor, \
	v.streaming, v.sensor_off_due, on_calls, off_calls); } } while (0)
int main(void)
{
	static struct t32_vi v = { &v, 1, 1 };

	CHECK(!t32_ioc_streamon(&v) && isp && sensor && v.streaming, "stream on");
	CHECK(!t32_ioc_streamon(&v) && on_calls == 1, "second stream on is a no-op");
	/* the stream off fails in the sensor: error returned, not streaming, the next stream on starts everything */
	fail = 1;
	CHECK(t32_ioc_streamoff(&v) == -EIO && !isp && !ivdc && !v.streaming, "failed stream off");
	fail = 0;
	CHECK(!t32_ioc_streamon(&v) && on_calls == 2 && isp && ivdc && sensor && v.streaming && !v.sensor_off_due, "stream on after it");
	/* fails again: the second stream off reaches the sensor only, the third does nothing */
	fail = 1; t32_ioc_streamoff(&v); fail = 0; hw_off = 0; off_calls = 0;
	CHECK(!t32_ioc_streamoff(&v) && off_calls == 1 && !sensor && !hw_off && !v.sensor_off_due, "second stream off stops the sensor");
	CHECK(!t32_ioc_streamoff(&v) && off_calls == 1, "third stream off is a no-op");
	/* a failed stream on: nothing streams, nothing is due */
	fail = 1;
	CHECK(t32_ioc_streamon(&v) == -EIO && !isp && !ivdc && !v.streaming && !v.sensor_off_due, "failed stream on");
	fail = 0;
	CHECK(!t32_ioc_streamon(&v) && isp && sensor, "stream on again");
	/* failed off, failed on: the sensor still has to be stopped */
	fail = 1; t32_ioc_streamoff(&v); t32_ioc_streamon(&v); fail = 0;
	CHECK(!v.streaming && v.sensor_off_due && !t32_ioc_streamoff(&v) && !sensor && !v.sensor_off_due, "off due over a failed stream on");
	CHECK(!bad, "ISP on without a sensor / off twice");
	printf("%s: %d fails\n", fails ? "FAIL" : "ok", fails);
	return !!fails;
}
