#!/usr/bin/env python3
# t30_open_count_2064_host.py   (Lu-Fi/openimp #2064, beyond vendor)
# /dev/tx-isp of the T30: the first open activates the sub-devices once, a second opener keeps the pipeline when the first one
# closes, the last close slakes in reverse order and drops the link; a failed open leaves nothing active.  OEM 0x197e8 / 0x19e64.
from t30_host_model import KSTUB, fn, main

SRC = KSTUB + r"""
struct inode; struct file { void *private_data; }; struct miscdevice { int minor; }; struct mutex { int held; };
#define DEFINE_MUTEX(m) struct mutex m
static struct mutex tx_isp_t30_open_lock;
static void mutex_lock(struct mutex *m) { if (m->held++) { puts("double lock"); exit(9); } }
static void mutex_unlock(struct mutex *m) { if (--m->held) { puts("unlock without lock"); exit(9); } }
struct tx_isp_t30_module { struct miscdevice miscdev; struct tx_isp_t30_module *submods[4]; };
struct tx_isp_t30_subdev; struct tx_isp_t30_subdev_internal_ops { int (*activate_module)(void *), (*slake_module)(void *); };
struct tx_isp_t30_subdev_ops { struct tx_isp_t30_subdev_internal_ops *internal; };
struct tx_isp_t30_subdev { struct tx_isp_t30_module module; struct tx_isp_t30_subdev_ops *ops; int on; };
struct tx_isp_t30_device { struct tx_isp_t30_module module; int refcnt, active_link; };
static struct tx_isp_t30_device dev; static struct tx_isp_t30_subdev sd[3]; static int acts, slakes, links, fail = -1, last = 9;
static int act(void *v) { struct tx_isp_t30_subdev *s = v; if (s - sd == fail) return -22; if (!s->on) acts++; s->on = 1; return 0; }
static int slk(void *v) { struct tx_isp_t30_subdev *s = v; if (s->on) { slakes++; if (s - sd > last) bad++; last = s - sd; } s->on = 0; return 0; }
static int tx_isp_video_link_destroy_isra_0(void *m) { links++; dev.active_link = -1; return 0; }
@@
int main(void)
{
	static struct tx_isp_t30_subdev_internal_ops in = { act, slk }; static struct tx_isp_t30_subdev_ops ops = { &in }, none; struct file a = { &dev.module.miscdev }, b = a; int r;
	for (r = 0; r < 3; r++) { sd[r].ops = r == 1 ? &none : &ops; dev.module.submods[r + (r == 2)] = &sd[r].module; }	/* one without ops, one empty slot */
	r = tx_isp_open(0, &a); CK(r == 0 && acts == 2 && dev.active_link == -1, "first open: r %d, %d activated", r, acts);
	dev.active_link = 1;
	r = tx_isp_open(0, &b); CK(r == 0 && acts == 2 && dev.active_link == 1, "second open: r %d, link %d", r, dev.active_link);
	r = tx_isp_release(0, &a); CK(r == 0 && !slakes && !links && sd[0].on, "first close stops the pipeline of the second opener (%d slaked)", slakes);
	r = tx_isp_release(0, &b); CK(r == 0 && slakes == 2 && links == 1 && dev.active_link == -1, "last close: %d slaked, %d links", slakes, links);
	last = 9; r = tx_isp_open(0, &a); CK(r == 0 && acts == 4, "open after the last close: r %d, %d activated", r, acts);
	tx_isp_release(0, &a); CK(slakes == 4, "second round close");
	last = 9; fail = 2; r = tx_isp_open(0, &a); CK(r == -22 && !sd[0].on && !dev.refcnt, "failed open: r %d, sub-device left on %d", r, sd[0].on);
	fail = -1; last = 9; r = tx_isp_open(0, &a); CK(r == 0 && sd[2].on, "open after a failed one: r %d", r);
	tx_isp_release(0, &a); CK(!sd[0].on && !sd[2].on && !tx_isp_t30_open_lock.held, "close after a failed open");
	return !!bad;
}
"""
main("t30_open_count_2064_host", lambda t: SRC.replace("@@", t), "\n".join(fn(x) for x in ("tx_isp_t30_slake_submods", "tx_isp_open", "tx_isp_release")), [
	("count never started (OEM)", "ispdev->refcnt = 1;", ";"),
	("close slakes at count 2", "if (ispdev->refcnt > 1) {", "if (ispdev->refcnt > 2) {"),
	("never slaked", "if (ispdev->refcnt > 1) {", "if (ispdev->refcnt) {"),
	("count kept after the last close", "ispdev->refcnt = 0;", ""),
	("failed open leaves sub-devices on", "tx_isp_t30_slake_submods(ispdev);\t/*", ";\t/*"),
	("slake order", "for (index = ARRAY_SIZE(ispdev->module.submods) - 1; index >= 0; index--)", "for (index = 0; index < ARRAY_SIZE(ispdev->module.submods); index++)"),
	("link kept", "tx_isp_video_link_destroy_isra_0(module);", ";"),
	("lock not released", "ispdev->refcnt++;\n\t\tmutex_unlock(&tx_isp_t30_open_lock);", "ispdev->refcnt++;"),
])
