/* openimp #1951: T10/T20 release_tx_isp_core_device (real text, FN_FILE) stops the firmware thread when the
 * core is not in STOP (failed core stream-off before the last close), before anything is freed. */
#include <stdio.h>
#include <stdlib.h>

#define TX_ISP_STATE_STOP 0
#define TX_ISP_STATE_START 1
#define TX_ISP_STATE_RUN 2
typedef struct { int v; } atomic_t;
#define atomic_read(a) ((a)->v)
#define atomic_set(a, n) ((a)->v = (n))
#define IS_ERR_OR_NULL(p) (!(p) || (unsigned long)(p) >= (unsigned long)-4095)
struct work_struct { int x; };
struct v4l2_subdev { void *data; int entity; };
struct resource { unsigned long start, end; };
struct tx_isp_core_device { atomic_t state; void *process_thread; void *proc; struct work_struct daynight_work;
	int isp_daynight_switch; void *tun; void *vbm; void *base; struct resource *res; };
static char order[64]; static int n;
static int thread_alive, stops, freed, used_after_stop_missing;
static void ev(char c) { if (n < 63) order[n++] = c; if (c != 'T' && c != 'W' && c != 'I' && thread_alive) used_after_stop_missing = 1; }
static void *v4l2_get_subdevdata(struct v4l2_subdev *sd) { return sd->data; }
static void proc_remove(void *p) { (void)p; ev('p'); }
static int cancel_work_sync(struct work_struct *w) { (void)w; ev('W'); return 0; }
static int kthread_stop(void *t) { (void)t; ev('T'); stops++; thread_alive = 0; return 0; }
static void isp_clear_irq_source(void) { ev('I'); }
static void tx_isp_image_tuning_device_release(void *t) { (void)t; ev('t'); }
static void isp_core_frame_channel_deinit(struct tx_isp_core_device *c) { (void)c; ev('c'); }
static void frame_buffer_manager_cleanup(void *v) { (void)v; ev('v'); }
static void free_tx_isp_priv_param_manage(void) { ev('m'); }
static void isp_core_release_clk(struct tx_isp_core_device *c) { (void)c; ev('k'); }
static void v4l2_device_unregister_subdev(struct v4l2_subdev *sd) { (void)sd; ev('u'); }
static void media_entity_cleanup(int *e) { (void)e; ev('e'); }
static void iounmap(void *b) { (void)b; ev('i'); }
static void release_mem_region(unsigned long a, unsigned long l) { (void)a; (void)l; ev('r'); }
static void kfree(void *p) { (void)p; ev('f'); freed = 1; }

#include FN_FILE

static int one(int state, void *thread, int want_stops)
{
	static struct resource res;
	struct tx_isp_core_device core = { { state }, thread, (void *)1, { 0 }, 1, 0, 0, 0, &res };
	struct v4l2_subdev sd = { &core, 0 };
	int bad = 0;

	n = 0; stops = 0; freed = 0; used_after_stop_missing = 0; thread_alive = (state != TX_ISP_STATE_STOP) && thread;
	release_tx_isp_core_device(&sd);
	order[n] = 0;
	if (stops != want_stops) { printf("FAIL: state %d: kthread_stop %d times, want %d (%s)\n", state, stops, want_stops, order); bad = 1; }
	if (used_after_stop_missing) { printf("FAIL: state %d: teardown with the firmware thread alive (%s)\n", state, order); bad = 1; }
	if (thread_alive) { printf("FAIL: state %d: firmware thread survives the release\n", state); bad = 1; }
	if (!freed) { printf("FAIL: core not freed\n"); bad = 1; }
	if (want_stops && core.isp_daynight_switch) { printf("FAIL: day/night switch still pending\n"); bad = 1; }
	return bad;
}

int main(void)
{
	int bad = 0;

	bad |= one(TX_ISP_STATE_RUN, (void *)0x1000, 1);	/* stream-off failed, close could not deinit */
	bad |= one(TX_ISP_STATE_START, (void *)0x1000, 1);
	bad |= one(TX_ISP_STATE_STOP, (void *)0x1000, 0);	/* normal: init(0) stopped it, stale pointer */
	bad |= one(TX_ISP_STATE_STOP, NULL, 0);
	if (!bad) printf("t20_release_thread_1951: ok\n");
	return bad;
}
