/* Host model for check_t32_sdlife_2175.sh (openimp #2175): sensor object lifetime of the T32 / T33 core. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <errno.h>
#include <pthread.h>
#include <sched.h>
#include <unistd.h>
typedef unsigned int u32; typedef int s32; typedef unsigned char u8; typedef unsigned short u16;
#define ACCESS_ONCE(x) (*(volatile __typeof__(x) *)&(x))
#define DEFINE_SPINLOCK(n) pthread_mutex_t n = PTHREAD_MUTEX_INITIALIZER
#define DEFINE_MUTEX(n) pthread_mutex_t n = PTHREAD_MUTEX_INITIALIZER
#define DECLARE_WAIT_QUEUE_HEAD(n) int n
#define spin_lock_irqsave(l, f) ((void)(f = 0), pthread_mutex_lock(l))
#define spin_unlock_irqrestore(l, f) ((void)f, pthread_mutex_unlock(l))
#define mutex_lock pthread_mutex_lock
#define mutex_unlock pthread_mutex_unlock
#define wake_up(q) ((void)q)
#define wait_event(q, c) do { while (!(c)) sched_yield(); } while (0)
#define T32_AT(p, off, type) (*(type *)((char *)(p) + (off)))
#define T32_MAX_VI 1
#define T32_SENSOR_VIDEO 0
#define T32_VIDEO_FPS 16
#define T32_VIDEO_ATTR 24
struct i2c_driver { int driver; };
struct i2c_client { struct { void *driver; } dev; };
struct module; struct inode; struct file;
struct t32_vi { struct i2c_client *client; void *sd; struct module *owner; int registered, input_on, streaming, sensor_off_due; };
static struct { pthread_mutex_t lock; struct t32_vi vi[T32_MAX_VI]; u32 ldc_mode; } core = { PTHREAD_MUTEX_INITIALIZER };
static int fails;
#define CHECK(c, m) do { if (!(c)) { fails++; printf("FAIL: %s\n", m); } } while (0)
/* what runs, and the order it ends in */
static char ev[64]; static int evn, chans, clocks_off_running, clk_users_max;
static void E(char c) { if (evn < 60) ev[evn++] = c; ev[evn] = 0; }
static u8 obj[64]; static volatile int freed;
static void tx_isp_sinfo_sensor_unbind(void *sd, void *o) { E('u'); }
static void i2c_unregister_device(struct i2c_client *c) { E('f'); freed = 1; memset(obj, 0x5a, sizeof(obj)); }
static void t32_fs_stop_streaming(void) { E('c'); chans = 0; }
static void t32_fs_stop_all(void) { usleep(200); __sync_lock_test_and_set(&chans, 0); }
static int t32_sensor_stream(struct t32_vi *vi, int on) { E('s'); vi->streaming = 0; vi->sensor_off_due = 0; return 0; }
static void t32_ldc_input_off(void) { E('l'); }
static void t32_ivdc_unlive(void) { E('i'); }
#include "bodies.h"
/* open / close on the model: users, clocks */
static u32 t32_clk_users; static int t32_tun_state; enum { T32_TUN_IDLE = 1, T32_TUN_CLOSED };
static void t32_srbc_dump(const char *t) { }
static int t32_clks_activate(void) { return 0; }
static void t32_isp_soft_reset(void) { }
static void t32_hw_csi_slake(void) { }
static void t32_clks_deactivate(void) { if (chans) clocks_off_running++; }
static void t33_calgo_release(struct file *f) { }
static void t32_ldc_online_reset(void) { }
static void t33_hw_flip_stop(void) { }
static void t32_free_all(void) { }
/* widen the window between the decision and the decrement */
#undef mutex_unlock
#define mutex_unlock(l) (pthread_mutex_unlock(l), usleep(100))
#include "close.h"
static volatile int stop;
static void *reader(void *a)
{
	while (!stop) {
		u32 v = t32_core_sensor_fps();

		if (v && v != 0x190001)
			__sync_fetch_and_add(&fails, 1);
	}
	return a;
}
static pthread_barrier_t bar;
static void *closer(void *a) { pthread_barrier_wait(&bar); t32_isp_release(NULL, NULL); return a; }
int main(void)
{
	static struct i2c_driver drv, other; static struct i2c_client cl;
	struct t32_vi *vi = &core.vi[0];
	pthread_t t[3]; int i, k, n;

	cl.dev.driver = &drv.driver;
	/* another module goes: nothing happens */
	*vi = (struct t32_vi){ &cl, obj, NULL, 1, 1, 1, 0 }; chans = 1;
	t32_core_sensor_driver_gone(&other);
	CHECK(!evn && vi->sd && chans, "a foreign driver touched the sensor");
	/* the streaming sensor's module goes: channels, stream, unbind, then the object */
	t32_core_sensor_driver_gone(&drv);
	CHECK(!strcmp(ev, "cslufi"), "sensor rmmod while streaming: order");
	CHECK(!vi->sd && !vi->registered && !vi->streaming && !vi->input_on && !vi->client, "sensor rmmod: state left");
	if (fails) printf("  events %s\n", ev);
	/* a failed stream off is tried once more; an idle sensor gets no stream off */
	evn = 0; *vi = (struct t32_vi){ &cl, obj, NULL, 1, 0, 0, 1 }; t32_core_sensor_driver_gone(&drv);
	CHECK(!strcmp(ev, "csufi"), "sensor rmmod with a stream off due");
	evn = 0; *vi = (struct t32_vi){ &cl, obj, NULL, 1, 0, 0, 0 }; t32_core_sensor_driver_gone(&drv);
	CHECK(!strcmp(ev, "cufi"), "sensor rmmod, idle");
	/* a held reference keeps the object; readers never see the freed one */
	for (k = 0; k < 3000 && !fails; k++) {
		memset(obj, 0, sizeof(obj)); T32_AT(obj, T32_VIDEO_FPS, u32) = 0x190001; freed = 0; evn = 0;
		*vi = (struct t32_vi){ &cl, obj, NULL, 1, 0, 0, 0 }; stop = 0;
		for (i = 0; i < 3; i++) pthread_create(&t[i], NULL, reader, NULL);
		if (!(k & 3)) usleep(50);
		pthread_mutex_lock(&core.lock); t32_vi_release(vi); pthread_mutex_unlock(&core.lock);
		stop = 1;
		for (i = 0; i < 3; i++) pthread_join(t[i], NULL);
	}
	CHECK(!t32_core_sensor_fps(), "rate without a sensor");
	CHECK(!fails, "a reader saw the freed sensor object");
	/* two racing closes with a running channel: the clocks never stop before the channel does */
	pthread_barrier_init(&bar, NULL, 2);
	for (k = n = 0; k < 400; k++) {
		t32_isp_open(NULL, NULL); t32_isp_open(NULL, NULL); chans = 1; evn = 0;
		for (i = 0; i < 2; i++) pthread_create(&t[i], NULL, closer, NULL);
		for (i = 0; i < 2; i++) pthread_join(t[i], NULL);
		n += t32_clk_users != 0;
	}
	CHECK(!n, "users left after two closes");
	CHECK(!clocks_off_running, "clocks stopped with a running channel");
	printf("%s: %d fails\n", fails ? "FAIL" : "ok", fails);
	return !!fails;
}
