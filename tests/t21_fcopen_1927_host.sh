#!/bin/sh
# t21_fcopen_1927_host.sh [--mutate]   (Lu-Fi/openimp #1927)
# A second open() of /dev/framechanN must not touch a channel that is open (state 3) or streaming (state 4):
# the vendor body (tx-isp-t21.ko 0x17700) freed every buffer struct of the live stream. Host model around the
# real frame_channel_open / frame_channel_release text; the vendor forms are mutants that must fail.
mut=0; [ "$1" = "--mutate" ] && mut=1
f=$(dirname "$0")/../driver/t21/tx_isp_t21_recovered.c
CC=${HOSTCC:-cc}
command -v "$CC" >/dev/null 2>&1 || { echo "t21_fcopen_1927_host: SKIP (no cc)"; exit 0; }
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
fo=$(awk '/^int32_t frame_channel_open\(struct inode \*inode, struct file \*file\)$/{p=1} p{print} p&&/^}/{exit}' "$f")
fr=$(awk '/^int32_t frame_channel_release\(/{p=1; n=0; b=""} p{b=b $0 "\n"; n++} p&&n==2&&/\);$/{p=0} p&&/^}/{printf "%s", b; exit}' "$f")
[ -n "$fo" ] && [ -n "$fr" ] || { echo "t21_fcopen_1927_host: FAIL (function not found)"; exit 1; }
run() { # $1 = sed expression (mutation)
	{
		cat <<'M'
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#define EBUSY 16
#define EINVAL 22
#define T21_STOP_TRACE(fmt, ...) do { } while (0)
struct inode;
struct mutex { int held; };
struct completion { int inits; };
struct vb { int magic; };
struct t21_frame_channel_abi {
	int type; unsigned int num_buffers; int streaming; struct vb *bufs[4];
	unsigned char format[0x4c]; int index; unsigned char state_lock[0xc]; int state;
	unsigned char completion[8]; int last_sequence; int error_count;
};
struct file { void *private_data; };
static int locks, unlocks, frees, offs;
static struct t21_frame_channel_abi *the;
static int last_state;
static void private_mutex_lock(struct mutex *m) { if (m->held) { puts("double lock"); exit(9); } m->held = 1; locks++; last_state = the->state; }
static void private_mutex_unlock(struct mutex *m) { if (!m->held) { puts("unlock without lock"); exit(9); } m->held = 0; unlocks++; last_state = the->state; }
static void private_init_completion(struct completion *c) { c->inits++; }
static int isp_printf(int l, const char *f, ...) { return 0; }
static uintptr_t __vb2_queue_free(uintptr_t q_, int n)
{
	struct t21_frame_channel_abi *q = (void *)q_; unsigned int i;
	for (i = q->num_buffers - n; i < q->num_buffers; i++) { if (q->bufs[i]) { q->bufs[i]->magic = 0xdead; frees++; } q->bufs[i] = NULL; }
	q->num_buffers -= n; return q_;
}
static int __frame_channel_vb2_streamoff(struct t21_frame_channel_abi *c, int type, int log)
{
	offs++;
	if (c->type != type || !c->streaming) return -EINVAL;
	c->streaming = 0; c->state = 3; return 0;
}
M
		printf '%s\n%s\n' "$fo" "$fr" | sed "$1"
		cat <<'M'
static struct vb pool[2];
static void reqbufs(struct t21_frame_channel_abi *c) { pool[0].magic = pool[1].magic = 0x600d; c->bufs[0] = &pool[0]; c->bufs[1] = &pool[1]; c->num_buffers = 2; }
static void streamon(struct t21_frame_channel_abi *c) { c->streaming = 1; c->state = 4; }
#define CK(c, m) do { if (!(c)) { printf("%s (line %d)\n", m, __LINE__); bad++; } } while (0)
int main(void)
{
	static struct t21_frame_channel_abi ch; struct file fl = { &ch }, nul = { 0 }, err = { (void *)-12L };
	int bad = 0, r, inits;
	the = &ch; ch.type = 1;
	CK(frame_channel_open(0, &nul) == -22 && frame_channel_open(0, &err) == -22, "bad channel pointer is not -EINVAL");
	CK(frame_channel_release(0, &nul, 0) == -22, "release without a channel is not -EINVAL");
	ch.state = 1; r = frame_channel_open(0, &fl);
	CK(r == -1 && ch.state == 1, "slake channel: open is not -1");
	ch.state = 2; memset(ch.format, 0x55, sizeof(ch.format)); ch.last_sequence = 7; ch.error_count = 3; reqbufs(&ch);
	r = frame_channel_open(0, &fl);
	CK(r == 0 && ch.state == 3, "first open fails or leaves the state");
	CK(frees == 2 && !ch.num_buffers, "first open keeps stale buffers");
	CK(ch.format[0] == 0 && ch.format[0x4b] == 0 && !ch.last_sequence && !ch.error_count && ((struct completion *)ch.completion)->inits == 1, "first open does not reset the channel");
	/* open channel, no stream: a second open is busy and changes nothing */
	reqbufs(&ch); memset(ch.format, 0x66, sizeof(ch.format)); ch.last_sequence = 5; inits = ((struct completion *)ch.completion)->inits; frees = 0;
	r = frame_channel_open(0, &fl);
	CK(r == -EBUSY, "second open of an open channel is not -EBUSY");
	CK(ch.state == 3 && !frees && ch.num_buffers == 2 && ch.format[0] == 0x66 && ch.last_sequence == 5 && ((struct completion *)ch.completion)->inits == inits, "second open of an open channel changes it");
	/* streaming: the vendor body frees both buffer structs here */
	streamon(&ch);
	r = frame_channel_open(0, &fl);
	CK(r == -EBUSY, "second open of a streaming channel is not -EBUSY");
	CK(pool[0].magic == 0x600d && pool[1].magic == 0x600d && !frees, "second open frees the buffers of the live stream");
	CK(ch.state == 4 && ch.streaming == 1 && ch.num_buffers == 2 && ch.format[0x4b] == 0x66 && ch.last_sequence == 5 && ((struct completion *)ch.completion)->inits == inits, "second open changes the live stream");
	/* owner close: stream off, buffers freed, channel free again */
	offs = 0; r = frame_channel_release(0, &fl, 0);
	CK(r == 0 && offs == 1 && !ch.streaming && frees == 2 && ch.state == 2, "close of a streaming channel does not stop and free it");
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
	ch.state = 4; ch.streaming = 0; frame_channel_release(0, &fl, 0); CK(ch.state == 2, "close with a failed stream-off leaves the channel busy");
	CK(locks == unlocks && !((struct mutex *)ch.state_lock)->held, "mlock not balanced");
	return bad;
}
M
	} > $t/a.c
	$CC -w -o $t/a $t/a.c 2>$t/cc.err && $t/a
}
run 's/^$//' >$t/out 2>&1 || { cat $t/out $t/cc.err | head; echo "t21_fcopen_1927_host: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	n=0
	for m in 's/ch->state != 2/0/' 's/ch->state != 2/ch->state == 4/' 's/ch->state != 2/ch->state == 3/' \
		's/return -EBUSY;/return 0;/' 's/^    ch->state = 3;//' 's/^    ch->state = 3;/    ch->state = 4;/' \
		's/ch->state < 2/ch->state < 1/' 's/return -1;/return -EBUSY;/' \
		's/channel->state == 4 || channel->state == 3/channel->state == 4/' \
		's/channel->state = 2;/channel->state = 3;/' \
		's/^            __frame_channel_vb2_streamoff(channel, \*(int32_t \*)type_addr,/            (void)(0,/' \
		's/^            __vb2_queue_free(type_addr, channel->num_buffers);//' \
		's/^    __vb2_queue_free((uintptr_t)&ch->type, ch->num_buffers);//' \
		's/private_init_completion((struct completion \*)ch->completion);//' 's/memset(&ch->format, 0, sizeof(ch->format));//'; do
		run "$m" >/dev/null 2>&1 && { echo "t21_fcopen_1927_host: mutant survived: $m"; exit 1; }
		grep -q . $t/cc.err && { echo "t21_fcopen_1927_host: mutant does not build: $m"; exit 1; }
		n=$((n + 1))
	done
	echo "t21_fcopen_1927_host: PASS ($n/$n mutants fail)"; exit 0
fi
echo "t21_fcopen_1927_host: PASS"
