#!/bin/sh
# t40_fcopen_1927_host.sh [--mutate]   (Lu-Fi/openimp #1927)
# T40: a second open() of /dev/framechanN must not touch a channel another opener uses.  The stock open body
# (frame_channel_open, tx-isp-t40.ko 0xe30c) clears the format, re-inits the DQBUF completion, frees the queue and
# sets state 3 for every opener; our node handler regtrace_framechan_open called it for every opener.  It now skips
# that reset while another file owns the stream or the buffers, or the queue streams (the second opener still gets
# the node: diagnostic tools read it while a client streams).  Host model around the real text of
# regtrace_framechan_busy_for / regtrace_framechan_open; the stock behaviour and wrong owner tests are mutants that
# must fail.
mut=0; [ "$1" = "--mutate" ] && mut=1
f=$(dirname "$0")/../driver/t40/tx_isp_t40_recovered.c
CC=${HOSTCC:-cc}
command -v "$CC" >/dev/null 2>&1 || { echo "t40_fcopen_1927_host: SKIP (no cc)"; exit 0; }
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
fb=$(awk '/^static int regtrace_framechan_busy_for\(/{p=1} p{print} p&&/^}/{exit}' "$f")
fo=$(awk '/^static int regtrace_framechan_open\(struct inode \*inode, struct file \*file\)$/{p=1} p{print} p&&/^}/{exit}' "$f")
[ -n "$fb" ] && [ -n "$fo" ] || { echo "t40_fcopen_1927_host: FAIL (function not found)"; exit 1; }
run() { # $1 = sed expression (mutation)
	{
		cat <<'M'
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#define KERN_INFO ""
#define REGTRACE_FRAMECHAN_STREAMING_FLAG_OFFSET 0x244
#define REGTRACE_FRAMECHAN_REMOTE_OFFSET 0x2c8
#define REGTRACE_FRAMECHAN_STATE_OFFSET 0x2e4
struct inode;
struct file { void *private_data; int chan; };
static struct { int pid; const char *comm; } cur = { 1, "t" }, *current = &cur;
static int printk(const char *f, ...) { return 0; }
static unsigned char real_ctx[4][0x400], fake_ctx[4][0x400];
static unsigned char *regtrace_framechan_context[4] = { fake_ctx[0], fake_ctx[1], fake_ctx[2], fake_ctx[3] };
static unsigned char regtrace_framechan_file_shadow[4][0x100];
static struct file *regtrace_framechan_stream_owner[4], *regtrace_framechan_buf_owner[4];
static int bound = 1, oem_opens, oem_ret;
static int regtrace_framechan_index(struct file *file) { return file ? file->chan : -1; }
static unsigned char *regtrace_real_framechan_context(int ch) { return ch >= 0 && ch < 4 ? real_ctx[ch] : NULL; }
static unsigned char *regtrace_bind_framechan_context(int ch) { return bound && ch >= 0 && ch < 4 ? real_ctx[ch] : NULL; }
/* the stock open body as far as the live stream sees it: format cleared, state 3, queue freed */
static int frame_channel_open(void *inode, struct file *shadow)
{
	int ch = (int)(((unsigned char *)shadow - regtrace_framechan_file_shadow[0]) / 0x100);
	oem_opens++;
	if (oem_ret) return oem_ret;
	memset(real_ctx[ch] + 0x248, 0, 0x70); *(uint32_t *)(real_ctx[ch] + REGTRACE_FRAMECHAN_STATE_OFFSET) = 3;
	*(uint32_t *)(real_ctx[ch] + 0x218) = 0;
	return 0;
}
M
		printf '%s\n%s\n' "$fb" "$fo" | sed "$1"
		cat <<'M'
#define CK(c, m) do { if (!(c)) { printf("%s (line %d)\n", m, __LINE__); bad++; } } while (0)
static void live(int ch, int streaming)
{
	memset(real_ctx[ch] + 0x248, 0x66, 0x70); *(uint32_t *)(real_ctx[ch] + REGTRACE_FRAMECHAN_STATE_OFFSET) = streaming ? 4 : 3;
	*(uint32_t *)(real_ctx[ch] + 0x218) = 4; real_ctx[ch][REGTRACE_FRAMECHAN_STREAMING_FLAG_OFFSET] = streaming ? 0x81 : 0x80;
}
static int untouched(int ch, int streaming)
{
	return real_ctx[ch][0x248] == 0x66 && real_ctx[ch][0x248 + 0x6f] == 0x66 && *(uint32_t *)(real_ctx[ch] + 0x218) == 4 &&
	       *(uint32_t *)(real_ctx[ch] + REGTRACE_FRAMECHAN_STATE_OFFSET) == (streaming ? 4u : 3u);
}
int main(void)
{
	struct file a = { 0, 1 }, b = { 0, 1 }, c = { 0, 2 }, bad_ch = { 0, 7 };
	int bad = 0, r;
	/* first opener of a free channel: the stock open runs */
	r = regtrace_framechan_open(NULL, &a);
	CK(r == 0 && oem_opens == 1 && a.private_data == real_ctx[1], "first open does not run the stock open");
	CK(*(uint32_t *)(real_ctx[1] + REGTRACE_FRAMECHAN_STATE_OFFSET) == 3, "first open leaves the state");
	/* the stock open result is handed on */
	oem_ret = -1; r = regtrace_framechan_open(NULL, &c); CK(r == -1 && oem_opens == 2, "stock open result is not returned"); oem_ret = 0;
	/* a owns the buffers (REQBUFS), no stream yet: second opener must not reset */
	live(1, 0); regtrace_framechan_buf_owner[1] = &a; oem_opens = 0;
	r = regtrace_framechan_open(NULL, &b);
	CK(r == 0 && b.private_data == real_ctx[1], "second opener does not get the node");
	CK(oem_opens == 0 && untouched(1, 0), "second open resets a channel whose buffers another file owns");
	/* a streams: the stock body resets format / state 4 -> 3 and frees the queue here */
	live(1, 1); regtrace_framechan_stream_owner[1] = &a; oem_opens = 0;
	r = regtrace_framechan_open(NULL, &b);
	CK(r == 0 && oem_opens == 0 && untouched(1, 1), "second open resets the live stream");
	/* stream owner only (buffers handed over): still busy */
	regtrace_framechan_buf_owner[1] = NULL; oem_opens = 0; regtrace_framechan_open(NULL, &b);
	CK(oem_opens == 0 && untouched(1, 1), "second open resets a stream another file owns");
	/* stream owner recorded, streaming flag not (yet / any more) set: still the other file's channel */
	live(1, 0); oem_opens = 0; regtrace_framechan_open(NULL, &b);
	CK(oem_opens == 0 && untouched(1, 0), "second open resets a channel whose stream another file owns");
	live(1, 1);
	/* streaming flag set without a recorded owner: no reset either */
	regtrace_framechan_stream_owner[1] = NULL; oem_opens = 0; regtrace_framechan_open(NULL, &b);
	CK(oem_opens == 0 && untouched(1, 1), "open resets a streaming queue");
	/* other channels are independent: a busy channel 1 does not block channel 2 */
	regtrace_framechan_stream_owner[1] = &a; oem_opens = 0; r = regtrace_framechan_open(NULL, &c);
	CK(r == 0 && oem_opens == 1, "a busy channel blocks another channel");
	/* after the owner is gone and the stream is off the next opener resets as before */
	regtrace_framechan_stream_owner[1] = NULL; live(1, 0); oem_opens = 0; r = regtrace_framechan_open(NULL, &b);
	CK(r == 0 && oem_opens == 1 && !untouched(1, 0), "open of a free channel does not run the stock open");
	/* the same file is never its own second opener */
	live(1, 0); regtrace_framechan_buf_owner[1] = &a; oem_opens = 0; regtrace_framechan_open(NULL, &a);
	CK(oem_opens == 1, "the owner itself is treated as a second opener");
	/* no real context / bad index: no stock open, no owner table access */
	regtrace_framechan_buf_owner[1] = NULL; bound = 0; oem_opens = 0; r = regtrace_framechan_open(NULL, &b);
	CK(r == 0 && oem_opens == 0 && b.private_data == fake_ctx[1], "unbound channel runs the stock open"); bound = 1;
	oem_opens = 0; r = regtrace_framechan_open(NULL, &bad_ch); CK(r == 0 && oem_opens == 0, "bad channel index runs the stock open");
	return bad;
}
M
	} > $t/a.c
	$CC -w -o $t/a $t/a.c 2>$t/cc.err && $t/a
}
run 's/^$//' >$t/out 2>&1 || { cat $t/out $t/cc.err | head; echo "t40_fcopen_1927_host: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	n=0
	for m in 's/^            shared = 1;$/            open_ret = frame_channel_open(NULL, (struct file *)(void *)regtrace_framechan_file_shadow[channel]);/' \
		's/if (stream_owner \&\& stream_owner != file)/if (0)/' \
		's/if (buf_owner \&\& buf_owner != file)/if (0)/' \
		's/return streaming != 0;/return 0;/' \
		's/stream_owner != file)/stream_owner == file)/' \
		's/buf_owner != file)/buf_owner == file)/' \
		's/if (buf_owner \&\& buf_owner != file)/if (buf_owner)/' \
		's/return streaming != 0;/return 1;/' \
		's/REGTRACE_FRAMECHAN_STREAMING_FLAG_OFFSET) \& 1U))/REGTRACE_FRAMECHAN_STREAMING_FLAG_OFFSET) \& 0x80U))/' \
		's/regtrace_framechan_buf_owner\[channel\], file,/regtrace_framechan_buf_owner[0], file,/' \
		's/^        else$/        if (1)/' \
		's/^    return open_ret;$/    return shared ? -16 : open_ret;/' \
		's/^    return open_ret;$/    return 0;/'; do
		run "$m" >/dev/null 2>&1 && { echo "t40_fcopen_1927_host: mutant survived: $m"; exit 1; }
		grep -q . $t/cc.err && { echo "t40_fcopen_1927_host: mutant does not build: $m"; exit 1; }
		n=$((n + 1))
	done
	echo "t40_fcopen_1927_host: $n/$n source mutations killed"
fi
echo "t40_fcopen_1927_host: PASS"
