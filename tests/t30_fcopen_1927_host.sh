#!/bin/sh
# t30_fcopen_1927_host.sh [--mutate]   (Lu-Fi/openimp #1927)
# A second open() of /dev/framechanN must not touch a channel that is open (state 3) or streaming (state 4):
# the vendor body (tx-isp-t30.ko 0x27cac) freed every buffer struct of the live stream. Host model around the
# real frame_channel_open / frame_channel_release text; the vendor forms are mutants that must fail.
mut=0; [ "$1" = "--mutate" ] && mut=1
f=$(dirname "$0")/../driver/t30/tx_isp_t30_recovered.c
CC=${HOSTCC:-cc}
command -v "$CC" >/dev/null 2>&1 || { echo "t30_fcopen_1927_host: SKIP (no cc)"; exit 0; }
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
fo=$(awk '/^int frame_channel_open\(int fd, void \*file\)$/{p=1} p{print} p&&/^}/{exit}' "$f")
fr=$(awk '/^int frame_channel_release\(/{p=1; n=0; b=""} p{b=b $0 "\n"; n++} p&&n==2&&/\);$/{p=0} p&&/^}/{printf "%s", b; exit}' "$f")
[ -n "$fo" ] && [ -n "$fr" ] || { echo "t30_fcopen_1927_host: FAIL (function not found)"; exit 1; }
run() { # $1 = sed expression (mutation)
	{
		cat <<'M'
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define EBUSY 16
#define EINVAL 22
#define IS_ERR_OR_NULL(p) (!(p) || (unsigned long)(p) >= (unsigned long)-4095)
enum { TX_ISP_T30_MODULE_SLAKE = 1, TX_ISP_T30_MODULE_ACTIVATE, TX_ISP_T30_MODULE_INIT, TX_ISP_T30_MODULE_RUNNING };
struct inode;
struct mutex { int held; };
struct completion { int inits; };
struct vb { int magic; };
struct queue { int type; unsigned int num_buffers; int streaming; struct vb *bufs[4]; };
struct tx_isp_t30_frame_channel {
	struct queue queue; unsigned char fmt[0x4c]; int index; struct mutex mlock; int state;
	struct completion comp; int out_frames; int lost_frames; int owned; struct mutex qlock;
};
struct file { void *private_data; };
static int locks, unlocks, frees, offs, unlocked_state_write;
static struct tx_isp_t30_frame_channel *the;
static int last_state;
static void private_mutex_lock(struct mutex *m) { if (m->held) { puts("double lock"); exit(9); } m->held = 1; if (m == &the->mlock) locks++; last_state = the->state; }
static void private_mutex_unlock(struct mutex *m) { if (!m->held) { puts("unlock without lock"); exit(9); } m->held = 0; if (m == &the->mlock) unlocks++; last_state = the->state; }
static void private_init_completion(struct completion *c) { c->inits++; }
static int isp_printf(int l, const char *f, ...) { return 0; }
static void *__vb2_queue_free(void *q_, int n)
{
	struct queue *q = q_; unsigned int i;
	for (i = q->num_buffers - n; i < q->num_buffers; i++) { if (q->bufs[i]) { q->bufs[i]->magic = 0xdead; frees++; } q->bufs[i] = NULL; }
	q->num_buffers -= n; return q;
}
static int __frame_channel_vb2_streamoff(void *c_, int type, int log)
{
	struct tx_isp_t30_frame_channel *c = c_;
	offs++;
	if (c->queue.type != type || !c->queue.streaming) return -EINVAL;
	c->queue.streaming = 0; c->state = TX_ISP_T30_MODULE_INIT; return 0;
}
M
		printf '%s\n%s\n' "$fo" "$fr" | sed "$1"
		cat <<'M'
static struct vb pool[2];
static void reqbufs(struct tx_isp_t30_frame_channel *c) { pool[0].magic = pool[1].magic = 0x600d; c->queue.bufs[0] = &pool[0]; c->queue.bufs[1] = &pool[1]; c->queue.num_buffers = 2; }
static void streamon(struct tx_isp_t30_frame_channel *c) { c->queue.streaming = 1; c->state = TX_ISP_T30_MODULE_RUNNING; }
#define CK(c, m) do { if (!(c)) { printf("%s (line %d)\n", m, __LINE__); bad++; } } while (0)
int main(void)
{
	static struct tx_isp_t30_frame_channel ch; struct file fl = { &ch }, nul = { 0 }, err = { (void *)-12L };
	int bad = 0, r, inits;
	the = &ch; ch.queue.type = 1;
	CK(frame_channel_open(0, &nul) == -22 && frame_channel_open(0, &err) == -22, "bad channel pointer is not -EINVAL");
	CK(frame_channel_release(0, &nul, 0) == -22, "release without a channel is not -EINVAL");
	ch.state = 1; r = frame_channel_open(0, &fl);
	CK(r == -1 && ch.state == 1, "slake channel: open is not -1");
	ch.state = 2; memset(ch.fmt, 0x55, sizeof(ch.fmt)); ch.out_frames = 7; ch.lost_frames = 3; reqbufs(&ch);
	r = frame_channel_open(0, &fl);
	CK(r == 0 && ch.state == 3, "first open fails or leaves the state");
	CK(frees == 2 && !ch.queue.num_buffers, "first open keeps stale buffers");
	CK(ch.fmt[0] == 0 && ch.fmt[0x4b] == 0 && !ch.out_frames && !ch.lost_frames && ch.comp.inits == 1, "first open does not reset the channel");
	/* open channel, no stream: a second open is busy and changes nothing */
	reqbufs(&ch); memset(ch.fmt, 0x66, sizeof(ch.fmt)); ch.out_frames = 5; inits = ch.comp.inits; frees = 0;
	r = frame_channel_open(0, &fl);
	CK(r == -EBUSY, "second open of an open channel is not -EBUSY");
	CK(ch.state == 3 && !frees && ch.queue.num_buffers == 2 && ch.fmt[0] == 0x66 && ch.out_frames == 5 && ch.comp.inits == inits, "second open of an open channel changes it");
	/* streaming: the vendor body frees both buffer structs here */
	streamon(&ch);
	r = frame_channel_open(0, &fl);
	CK(r == -EBUSY, "second open of a streaming channel is not -EBUSY");
	CK(pool[0].magic == 0x600d && pool[1].magic == 0x600d && !frees, "second open frees the buffers of the live stream");
	CK(ch.state == 4 && ch.queue.streaming == 1 && ch.queue.num_buffers == 2 && ch.fmt[0x4b] == 0x66 && ch.out_frames == 5 && ch.comp.inits == inits, "second open changes the live stream");
	/* owner close: stream off, buffers freed, channel free again */
	offs = 0; r = frame_channel_release(0, &fl, 0);
	CK(r == 0 && offs == 1 && !ch.queue.streaming && frees == 2 && ch.state == 2, "close of a streaming channel does not stop and free it");
	CK(last_state == 2, "release writes the state outside mlock");
	r = frame_channel_open(0, &fl);
	CK(r == 0 && ch.state == 3 && last_state == 3, "re-open after close fails / claim outside mlock");
	/* open + close without a stream must not leave the channel busy */
	reqbufs(&ch); frees = 0; offs = 0; r = frame_channel_release(0, &fl, 0);
	CK(r == 0 && ch.state == 2 && frees == 2 && !offs, "close of an open channel leaves it busy");
	frees = 0; r = frame_channel_release(0, &fl, 0);
	CK(r == 0 && ch.state == 2 && !frees && !offs, "close of a free channel changes it");
	ch.state = 1; frame_channel_release(0, &fl, 0); CK(ch.state == 1, "close of a slake channel changes the state");
	/* state 4 with a failing stream-off still ends free (vendor order) */
	ch.state = 4; ch.queue.streaming = 0; frame_channel_release(0, &fl, 0); CK(ch.state == 2, "close with a failed stream-off leaves the channel busy");
	/* defensive: state 3 / 4 without the owner word is still busy */
	for (r = 3; r <= 4; r++) { int st = r; ch.state = st; ch.owned = 0; frees = 0;
		CK(frame_channel_open(0, &fl) == -EBUSY && ch.state == st && !frees && !ch.owned, "unowned open / streaming channel is not busy"); }
	ch.state = 2;
	/* openimp #2227: fs_slake_module (state -> 1) + fs_activate_module (-> 2) while an fd holds the channel */
	r = frame_channel_open(0, &fl); CK(r == 0 && ch.owned == 1, "open does not take ownership");
	reqbufs(&ch); streamon(&ch); frees = 0;
	ch.state = 1; ch.queue.streaming = 0; /* slake: stream off, state 1 (its queue free is modelled by the owner close below) */
	ch.state = 2; /* activate */
	r = frame_channel_open(0, &fl);
	CK(r == -EBUSY, "second open after slake + activate is not -EBUSY (the old fd still owns the channel)");
	CK(pool[0].magic == 0x600d && pool[1].magic == 0x600d && !frees && ch.queue.num_buffers == 2, "second open after slake frees the owner's queue");
	r = frame_channel_release(0, &fl, 0);
	CK(r == 0 && frees == 2 && ch.state == 2 && !ch.owned && last_state == 2, "owner close after slake does not free / give the channel back");
	r = frame_channel_open(0, &fl); CK(r == 0 && ch.state == 3 && ch.owned, "open after the owner's close fails");
	/* owner close while slaked: queue freed, state stays 1, ownership dropped under mlock */
	reqbufs(&ch); frees = 0; ch.state = 1; locks = unlocks = 0;
	r = frame_channel_release(0, &fl, 0);
	CK(r == 0 && frees == 2 && ch.state == 1 && !ch.owned, "owner close of a slaked channel keeps the queue / state / owner");
	CK(locks == 2, "release does not read the state under mlock");
	CK(locks == unlocks && !ch.mlock.held && !ch.qlock.held, "mlock not balanced");
	return bad;
}
M
	} > $t/a.c
	$CC -w -o $t/a $t/a.c 2>$t/cc.err && $t/a
}
run 's/^$//' >$t/out 2>&1 || { cat $t/out $t/cc.err | head; echo "t30_fcopen_1927_host: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	n=0
	for m in 's/ch->state != TX_ISP_T30_MODULE_ACTIVATE/0/' \
		's/ch->state != TX_ISP_T30_MODULE_ACTIVATE/ch->state == TX_ISP_T30_MODULE_RUNNING/' \
		's/ch->state != TX_ISP_T30_MODULE_ACTIVATE/ch->state == TX_ISP_T30_MODULE_INIT/' \
		's/return -EBUSY;/return 0;/' 's/ch->state = TX_ISP_T30_MODULE_INIT;//' \
		's/ch->state = TX_ISP_T30_MODULE_INIT;/ch->state = TX_ISP_T30_MODULE_RUNNING;/' \
		's/ch->state < 2/ch->state < 1/' 's/return -1;/return -EBUSY;/' \
		's/^	if (owner || state == TX_ISP_T30_MODULE_RUNNING) {/	if (owner) {/' \
		's/ch->owned || //' 's/ch->owned = 1;//' 's/chan->owned = 0;//' 's/^	if (owner || /	if (/' \
		's/^	state = chan->state;/	state = chan->state; private_mutex_unlock(\&chan->mlock); private_mutex_lock(\&chan->mlock);/' \
		's/chan->state = TX_ISP_T30_MODULE_ACTIVATE;/chan->state = TX_ISP_T30_MODULE_INIT;/' \
		's/^		__frame_channel_vb2_streamoff(chan, chan->queue.type, log_arg);/		;/' \
		's/^		__vb2_queue_free(&chan->queue, chan->queue.num_buffers);//' \
		's/^	__vb2_queue_free(&ch->queue, ch->queue.num_buffers);//' \
		's/private_init_completion(&ch->comp);//' 's/memset(&ch->fmt, 0, 0x4c);//'; do
		run "$m" >/dev/null 2>&1 && { echo "t30_fcopen_1927_host: mutant survived: $m"; exit 1; }
		grep -q . $t/cc.err && { echo "t30_fcopen_1927_host: mutant does not build: $m"; exit 1; }
		n=$((n + 1))
	done
	echo "t30_fcopen_1927_host: PASS ($n/$n mutants fail)"; exit 0
fi
echo "t30_fcopen_1927_host: PASS"
