#!/bin/sh
# t23_fcopen_1927_host.sh [--mutate]   (Lu-Fi/openimp #1927)
# A second open() of /dev/framechanN must not touch a channel that is open (state 3) or streaming (state 4):
# the vendor body (tx-isp-t23.ko nm 0xe57c) freed every buffer struct of the live stream. Host model around the
# real frame_channel_open / frame_channel_release text; the vendor forms are mutants that must fail.
mut=0; [ "$1" = "--mutate" ] && mut=1
f=$(dirname "$0")/../driver/t23/tx_isp_t23_core.c
CC=${HOSTCC:-cc}
command -v "$CC" >/dev/null 2>&1 || { echo "t23_fcopen_1927_host: SKIP (no cc)"; exit 0; }
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
fo=$(awk '/^static int frame_channel_open\(struct inode \*inode, struct file \*file\)$/{p=1} p{print} p&&/^}/{exit}' "$f")
fr=$(awk '/^static int32_t frame_channel_release\(struct inode \*inode, struct file \*file\)$/{p=1} p{print} p&&/^}/{exit}' "$f")
[ -n "$fo" ] && [ -n "$fr" ] || { echo "t23_fcopen_1927_host: FAIL (function not found)"; exit 1; }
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
typedef uint8_t u8; typedef uint32_t u32;
#define FC32(c, o)	(*(uint32_t *)((char *)(c) + (o)))
#define FC_BAD(p)	((p) == 0 || (uint32_t)(p) > 0xfffff000u)
enum { T23_MODULE_SLAKE = 1, T23_MODULE_ACTIVATE, T23_MODULE_INIT, T23_MODULE_RUNNING };
struct inode;
struct mutex { int held; };
struct completion { int inits; };
struct vb { int magic; };
struct t23_vb2_streamoff_channel;
struct t23_frame_channel_abi {	/* driver layout; the remote pad pointer is 4 bytes on the target */
	u8 misc[0x24];
	union { u8 vbq[0x1e8]; struct { u32 type; u8 rest[0x1e4]; } queue; };
	u32 num_buffers; u8 vbq_tail[0x2c]; u8 fmt[0x70]; u8 name[0x10]; u32 pad; u32 index;
	u8 mlock[0x0c]; int state; u8 completion[0x0c]; u32 out_frames; u32 losed_frames; u32 priv;
};
typedef char t23_off_state[offsetof(struct t23_frame_channel_abi, state) == 0x2d0 ? 1 : -1];
typedef char t23_off_nbuf[offsetof(struct t23_frame_channel_abi, num_buffers) == 0x20c ? 1 : -1];
struct file { void *private_data; };
static int locks, unlocks, frees, offs, ign, waits, streaming;
static struct vb *bufs[4];
static struct t23_frame_channel_abi *the;
static int last_state;
static void private_mutex_lock(struct mutex *m) { if (m->held) { puts("double lock"); exit(9); } m->held = 1; locks++; last_state = the->state; }
static void private_mutex_unlock(struct mutex *m) { if (!m->held) { puts("unlock without lock"); exit(9); } m->held = 0; unlocks++; last_state = the->state; }
static void private_init_completion(struct completion *c) { c->inits++; }
static int isp_printf(int l, const char *f, ...) { return 0; }
static void t23_fs_wait_prime(struct file *file) { waits++; }
static int t23_fs_ignore(int slot, uintptr_t chan, int limit) { return ign; }
static uintptr_t __vb2_queue_free(uintptr_t q_, int n)
{
	struct t23_frame_channel_abi *q = (void *)(q_ - 0x24); unsigned int i;
	for (i = q->num_buffers - n; i < q->num_buffers; i++) { if (bufs[i]) { bufs[i]->magic = 0xdead; frees++; } bufs[i] = NULL; }
	q->num_buffers -= n; return q_;
}
static int __frame_channel_vb2_streamoff(struct t23_vb2_streamoff_channel *c_, int type, int log)
{
	struct t23_frame_channel_abi *c = (void *)c_;
	offs++;
	if (c->queue.type != type || !streaming) return -EINVAL;
	streaming = 0; c->state = T23_MODULE_INIT; return 0;
}
M
		printf '%s\n%s\n' "$fo" "$fr" | sed "$1"
		cat <<'M'
static struct vb pool[2];
static void reqbufs(struct t23_frame_channel_abi *c) { pool[0].magic = pool[1].magic = 0x600d; bufs[0] = &pool[0]; bufs[1] = &pool[1]; c->num_buffers = 2; }
static void streamon(struct t23_frame_channel_abi *c) { streaming = 1; c->state = 4; }
#define CK(c, m) do { if (!(c)) { printf("%s (line %d)\n", m, __LINE__); bad++; } } while (0)
int main(void)
{
	static struct t23_frame_channel_abi ch; struct file fl = { &ch }, nul = { 0 }, err = { (void *)(uintptr_t)0xfffff800u };
	int bad = 0, r, inits;
	the = &ch; ch.queue.type = 1;
	CK(frame_channel_open(0, &nul) == -22 && frame_channel_open(0, &err) == -22, "bad channel pointer is not -EINVAL");
	CK(frame_channel_release(0, &nul) == -22, "release without a channel is not -EINVAL");
	ch.state = 1; r = frame_channel_open(0, &fl);
	CK(r == -1 && ch.state == 1, "slake channel: open is not -1");
	ch.state = 2; memset(ch.fmt, 0x55, sizeof(ch.fmt)); ch.out_frames = 7; ch.losed_frames = 3; reqbufs(&ch);
	r = frame_channel_open(0, &fl);
	CK(r == 0 && ch.state == 3, "first open fails or leaves the state");
	CK(frees == 2 && !ch.num_buffers, "first open keeps stale buffers");
	CK(ch.fmt[0] == 0 && ch.fmt[0x4b] == 0 && !ch.out_frames && !ch.losed_frames && ((struct completion *)ch.completion)->inits == 1, "first open does not reset the channel");
	/* open channel, no stream: a second open is busy and changes nothing */
	reqbufs(&ch); memset(ch.fmt, 0x66, sizeof(ch.fmt)); ch.out_frames = 5; inits = ((struct completion *)ch.completion)->inits; frees = 0;
	r = frame_channel_open(0, &fl);
	CK(r == -EBUSY, "second open of an open channel is not -EBUSY");
	CK(ch.state == 3 && !frees && ch.num_buffers == 2 && ch.fmt[0] == 0x66 && ch.out_frames == 5 && ((struct completion *)ch.completion)->inits == inits, "second open of an open channel changes it");
	/* streaming: the vendor body frees both buffer structs here */
	streamon(&ch);
	r = frame_channel_open(0, &fl);
	CK(r == -EBUSY, "second open of a streaming channel is not -EBUSY");
	CK(pool[0].magic == 0x600d && pool[1].magic == 0x600d && !frees, "second open frees the buffers of the live stream");
	CK(ch.state == 4 && streaming == 1 && ch.num_buffers == 2 && ch.fmt[0x4b] == 0x66 && ch.out_frames == 5 && ((struct completion *)ch.completion)->inits == inits, "second open changes the live stream");
	/* owner close: stream off, buffers freed, channel free again */
	offs = 0; r = frame_channel_release(0, &fl);
	CK(r == 0 && offs == 1 && !streaming && frees == 2 && ch.state == 2, "close of a streaming channel does not stop and free it");
	r = frame_channel_open(0, &fl);
	CK(r == 0 && ch.state == 3 && last_state == 3, "re-open after close fails / claim outside mlock");
	/* open + close without a stream must not leave the channel busy */
	reqbufs(&ch); frees = 0; offs = 0; r = frame_channel_release(0, &fl);
	CK(r == 0 && ch.state == 2 && frees == 2 && !offs, "close of an open channel leaves it busy");
	frees = 0; r = frame_channel_release(0, &fl);
	CK(r == 0 && ch.state == 2 && !frees && !offs, "close of a free channel changes it");
	ch.state = 1; frame_channel_release(0, &fl); CK(ch.state == 1, "close of a slake channel changes the state");
	/* state 4 with a failing stream-off still ends free (vendor order) */
	ch.state = 4; streaming = 0; frame_channel_release(0, &fl); CK(ch.state == 2, "close with a failed stream-off leaves the channel busy");
	/* fast start: the first user open of a primed (kernel-streamed) channel adopts it untouched */
	ch.state = 4; streaming = 1; reqbufs(&ch); frees = 0; ign = 1; r = frame_channel_open(0, &fl); ign = 0;
	CK(r == 0 && ch.state == 4 && !frees && streaming && waits, "primed channel: first user open does not adopt the stream");
	CK(frame_channel_open(0, &fl) == -EBUSY && !frees, "primed channel: second user open is not -EBUSY");
	CK(locks == unlocks && !((struct mutex *)ch.mlock)->held, "mlock not balanced");
	return bad;
}
M
	} > $t/a.c
	$CC -w -o $t/a $t/a.c 2>$t/cc.err && $t/a
}
run 's/^$//' >$t/out 2>&1 || { cat $t/out $t/cc.err | head; echo "t23_fcopen_1927_host: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	n=0
	for m in 's/channel->state != T23_MODULE_ACTIVATE/0/' 's/channel->state != T23_MODULE_ACTIVATE/channel->state == T23_MODULE_RUNNING/' \
		's/channel->state != T23_MODULE_ACTIVATE/channel->state == T23_MODULE_INIT/' \
		's/return -EBUSY;/return 0;/' 's/^	channel->state = T23_MODULE_INIT;//' \
		's/^	channel->state = T23_MODULE_INIT;/	channel->state = T23_MODULE_RUNNING;/' \
		's/channel->state < T23_MODULE_ACTIVATE/channel->state < T23_MODULE_SLAKE/' 's/return -1;/return -EBUSY;/' \
		's/ && FC32(chan, 0x2d0) != T23_MODULE_INIT//' \
		's/FC32(chan, 0x2d0) = T23_MODULE_ACTIVATE;/FC32(chan, 0x2d0) = T23_MODULE_INIT;/' \
		's/^	if (FC32(chan, 0x2d0) == T23_MODULE_RUNNING)$/	if (0)/' \
		's/^	__vb2_queue_free(chan + 0x24, FC32(chan, 0x20c));//' \
		's/^	__vb2_queue_free((uintptr_t)channel->vbq, channel->num_buffers);//' \
		's/private_init_completion((struct completion \*)channel->completion);//' 's/memset(&channel->fmt, 0, sizeof(channel->fmt));//' \
		's/if (t23_fs_ignore(0, chan, 1))/if (0)/'; do
		run "$m" >/dev/null 2>&1 && { echo "t23_fcopen_1927_host: mutant survived: $m"; exit 1; }
		grep -q . $t/cc.err && { echo "t23_fcopen_1927_host: mutant does not build: $m"; exit 1; }
		n=$((n + 1))
	done
	echo "t23_fcopen_1927_host: PASS ($n/$n mutants fail)"; exit 0
fi
echo "t23_fcopen_1927_host: PASS"
