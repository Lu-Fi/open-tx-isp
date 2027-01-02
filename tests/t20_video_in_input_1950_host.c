/* openimp #1950: T10/T20 video-in input handling on the real function text (FN_FILE, cut from
 * tx_isp_t20_input_sensor.c): G_INPUT without an active sensor, ENUMINPUT / S_INPUT for an index that is not
 * registered.  The memory in front of the list head is prepared so that the old "sensor->index" read after
 * a walk without a hit (container_of on the list head) sees the wanted index. */
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include <signal.h>
#include <unistd.h>

#define ISP_SUCCESS 0
#define ISP_ERROR 1
#define TX_ISP_STATE_RUN 2
#define TX_ISP_NOTIFY_SYNC_VIDEO_IN 1
#define T20_TRACE(...) do { } while (0)
#define v4l2_err(...) do { } while (0)
#define v4l2_warn(...) do { } while (0)
struct list_head { struct list_head *next, *prev; };
#define container_of(p, t, m) ((t *)((char *)(p) - offsetof(t, m)))
#define list_for_each_entry(pos, head, member) \
	for (pos = container_of((head)->next, __typeof__(*pos), member); &pos->member != (head); \
	     pos = container_of(pos->member.next, __typeof__(*pos), member))
typedef struct { int v; } atomic_t;
typedef struct { int held; } spinlock_t;
#define spin_lock(l) ((l)->held++)
#define spin_unlock(l) ((l)->held--)
#define atomic_read(a) ((a)->v)
struct v4l2_subdev;
struct v4l2_device { void (*notify)(struct v4l2_subdev *sd, unsigned int n, void *arg); };
struct v4l2_subdev { struct v4l2_device *v4l2_dev; unsigned int grp_id; char name[32]; };
struct v4l2_input { unsigned int index; char name[32]; unsigned int type; };
struct tx_isp_notify_argument { int value; int ret; };
struct tx_isp_pipeline { struct v4l2_subdev *subdevs[5]; void *ops; };
struct tx_isp_sensor { struct v4l2_subdev sd; int index; unsigned int type; struct list_head list;
	struct { char name[32]; } info; struct { const char *name; } attr; int video; };
struct tx_isp_video_in_device { struct v4l2_subdev sd; spinlock_t slock; int ghost_room[4]; struct list_head sensors;
	struct tx_isp_sensor *active; struct tx_isp_pipeline *p; atomic_t state; };
static int pipeline_calls, unprepares;
static const char *fail_op;			/* #1950 A-08: pipeline op that fails */
static int pcall(const char *op)
{
	pipeline_calls++;
	if (!strcmp(op, "unprepare"))
		unprepares++;
	return fail_op && !strcmp(op, fail_op) ? -22 : ISP_SUCCESS;
}
#define tx_isp_pipeline_call(p, f, ...) pcall(#f)
#define strscpy(d, s, n) strncpy(d, s, n)

#include FN_FILE

static int notify_fail, notify_clear, clear_fail;
static void notify(struct v4l2_subdev *sd, unsigned int n, void *arg)
{
	struct tx_isp_notify_argument *a = arg;

	(void)sd; (void)n;
	if (!a->value)
		notify_clear++;
	a->ret = (a->value ? notify_fail : clear_fail) ? -5 : ISP_SUCCESS;
}
static void segv(int s) { (void)s; write(1, "FAIL: NULL dereference (SIGSEGV)\n", 33); _exit(1); }

int main(void)
{
	static struct { char before[512]; struct tx_isp_video_in_device vi; char after[512]; } m;
	static struct v4l2_device vdev = { notify };
	static struct tx_isp_pipeline pipe;
	struct tx_isp_video_in_device *vi = &m.vi;
	struct tx_isp_sensor *ghost = container_of(&vi->sensors, struct tx_isp_sensor, list);
	struct v4l2_input in;
	int idx, bad = 0;
	long r;

	signal(SIGSEGV, segv);
	vi->sd.v4l2_dev = &vdev; vi->p = &pipe;
	vi->sensors.next = vi->sensors.prev = &vi->sensors;		/* no sensor registered */

	idx = 77;
	r = subdev_core_ops_get_input(vi, &idx);			/* G_INPUT, no active sensor */
	if (r == ISP_SUCCESS || idx != 77) { printf("FAIL: G_INPUT without a sensor returned %ld index %d\n", r, idx); bad = 1; }

	ghost->index = 5;						/* what the old code read after the walk */
	memset(&in, 0, sizeof(in)); in.index = 5;
	r = subdev_core_ops_enum_input(vi, &in);
	if (r == 0) { printf("FAIL: ENUMINPUT(5) succeeds with an empty sensor list\n"); bad = 1; }

	idx = 5;
	r = subdev_core_ops_set_input(vi, &idx);
	if (r == ISP_SUCCESS || vi->active || pipe.subdevs[0] || pipeline_calls) {
		printf("FAIL: S_INPUT(5) with an empty sensor list: ret %ld active %p calls %d\n", r, (void *)vi->active, pipeline_calls); bad = 1; }

	/* one real sensor: the normal path still works */
	{
		static struct tx_isp_sensor s;
		s.sd.v4l2_dev = &vdev; s.type = 9; strcpy(s.info.name, "jxf23"); s.attr.name = "jxf23";
		s.list.next = s.list.prev = &vi->sensors; vi->sensors.next = vi->sensors.prev = &s.list;
		memset(&in, 0, sizeof(in)); in.index = 0;
		r = subdev_core_ops_enum_input(vi, &in);
		if (r != 0 || in.type != 9 || strcmp(in.name, "jxf23")) { printf("FAIL: ENUMINPUT(0) with one sensor: %ld\n", r); bad = 1; }
		in.index = 1;
		if (subdev_core_ops_enum_input(vi, &in) == 0) { printf("FAIL: ENUMINPUT(1) with one sensor succeeds\n"); bad = 1; }
		idx = 0;
		r = subdev_core_ops_set_input(vi, &idx);
		if (r != ISP_SUCCESS || vi->active != &s || pipeline_calls != 2) { printf("FAIL: S_INPUT(0): %ld calls %d\n", r, pipeline_calls); bad = 1; }
		idx = -5;
		r = subdev_core_ops_get_input(vi, &idx);
		if (r != ISP_SUCCESS || idx != 0) { printf("FAIL: G_INPUT with a sensor: %ld index %d\n", r, idx); bad = 1; }
	}
	/* A-08: a failed S_INPUT leaves no active sensor; prepare / init undo their own work, init failure unprepares once */
	{
		static struct tx_isp_sensor s2;
		static const char *ops[3] = { "prepare", "init", NULL };
		int k;

		s2.sd.v4l2_dev = &vdev; s2.index = 3; s2.attr.name = "s2";
		s2.list.next = s2.list.prev = &vi->sensors; vi->sensors.next = vi->sensors.prev = &s2.list;
		for (k = 0; k < 3; k++) {
			vi->active = NULL; pipe.subdevs[0] = NULL;
			fail_op = ops[k]; notify_fail = k == 2; pipeline_calls = unprepares = notify_clear = 0;
			idx = 3;
			r = subdev_core_ops_set_input(vi, &idx);
			if (r == ISP_SUCCESS || vi->active || pipe.subdevs[0] || unprepares != (k == 1) || notify_clear != 1) {
				printf("FAIL: S_INPUT with %s failing: ret %ld active %p slot %p unprepare %d clear %d\n",
				       k == 2 ? "sync" : ops[k], r, (void *)vi->active, (void *)pipe.subdevs[0], unprepares, notify_clear);
				bad = 1;
			}
		}
		fail_op = NULL; notify_fail = 0;
		r = subdev_core_ops_set_input(vi, &idx);
		if (r != ISP_SUCCESS || vi->active != &s2) { printf("FAIL: S_INPUT after the failures: %ld\n", r); bad = 1; }
		/* deselect with a failing clear sync reports the error (the old code returned 0) */
		clear_fail = 1; idx = -1;
		r = subdev_core_ops_set_input(vi, &idx);
		if (r == ISP_SUCCESS) { printf("FAIL: S_INPUT(-1) with a failing sync returns 0\n"); bad = 1; }
		clear_fail = 0;
	}
	if (vi->slock.held) { printf("FAIL: slock held\n"); bad = 1; }
	if (!bad) printf("t20_video_in_input_1950: ok\n");
	return bad;
}
