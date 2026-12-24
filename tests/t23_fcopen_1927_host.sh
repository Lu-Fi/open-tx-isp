#!/bin/sh
# t23_fcopen_1927_host.sh [--mutate]   (Lu-Fi/openimp #1927)
# T23 vendor frame path (frame_path=1): /dev/framechanN has one opener.  The vendor frame_channel_open
# (tx-isp-t23.ko nm 0xe57c) frees every buffer record of a live stream on a second open(); it stays bit-exact
# (t23_vfp_oracle) and the fops go through t23_vfc_open / t23_vfc_release.  Host model around the real wrapper
# text with a vendor-behaviour stub below it; wrapper mutants (and fops slots without the wrappers) must fail.
mut=0; [ "$1" = "--mutate" ] && mut=1
f=$(dirname "$0")/../driver/t23/tx_isp_t23_core.c
CC=${HOSTCC:-cc}
command -v "$CC" >/dev/null 2>&1 || { echo "t23_fcopen_1927_host: SKIP (no cc)"; exit 0; }
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
fo=$(awk '/^static int t23_vfc_open\(struct inode \*inode, struct file \*file\)$/{p=1} p{print} p&&/^}/{exit}' "$f")
fr=$(awk '/^static int32_t t23_vfc_release\(struct inode \*inode, struct file \*file\)$/{p=1} p{print} p&&/^}/{exit}' "$f")
[ -n "$fo" ] && [ -n "$fr" ] || { echo "t23_fcopen_1927_host: FAIL (function not found)"; exit 1; }
slots() { # the fops slots must point at the wrappers
	grep -qF '*(const void **)((char *)fs_channel_ops + 0x2c) = (const void *)&t23_vfc_open;' "$1" &&
	grep -qF '*(const void **)((char *)fs_channel_ops + 0x34) = (const void *)&t23_vfc_release;' "$1"
}
slots "$f" || { echo "t23_fcopen_1927_host: FAIL (fs_channel_ops open / release slots are not the wrappers)"; exit 1; }
run() { # $1 = sed expression (mutation)
	{
		cat <<'M'
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#define EBUSY 16
#define EINVAL 22
#define FC32(c, o)	(*(uint32_t *)((char *)(c) + (o)))
#define FC_BAD(p)	((p) == 0 || (uint32_t)(p) > 0xfffff000u)
#define DEFINE_MUTEX(n) struct mutex n
struct inode;
struct mutex { int held; };
struct file { void *private_data; };
struct chan { uint8_t pad[0x2c0]; uint32_t index; uint8_t pad2[0xc]; int32_t state; int nbufs, streaming, frees, opens, closes; };
static int locks, unlocks, adopt, bad_calls;
static struct mutex t23_vfc_own_lock;
static void mutex_lock(struct mutex *m) { if (m->held) { puts("double lock"); exit(9); } m->held = 1; locks++; }
static void mutex_unlock(struct mutex *m) { if (!m->held) { puts("unlock without lock"); exit(9); } m->held = 0; unlocks++; }
/* vendor behaviour (nm 0xe57c / 0xd89c): every state >= 2 is reset, release acts in state 4 only */
static int frame_channel_open(struct inode *inode, struct file *file)
{
	struct chan *c = file->private_data;
	if (t23_vfc_own_lock.held) { puts("vendor open under the owner lock"); exit(9); }
	if (FC_BAD((uintptr_t)c)) { bad_calls++; return -EINVAL; }
	c->opens++;
	if (adopt) return 0;		/* fast start: first user open of the primed channel */
	if (c->state < 2) return -1;
	c->frees += c->nbufs; c->nbufs = 0; c->state = 3;
	return 0;
}
static int32_t frame_channel_release(struct inode *inode, struct file *file)
{
	struct chan *c = file->private_data;
	if (FC_BAD((uintptr_t)c)) { bad_calls++; return -EINVAL; }
	c->closes++;
	if (c->state == 4) { c->streaming = 0; c->frees += c->nbufs; c->nbufs = 0; c->state = 2; }
	return 0;
}
M
		printf '%s\n%s\n%s\n' 'static struct { struct file *o[3]; struct file *canary; } own;' '#define t23_vfc_owner own.o' | cat; printf '%s\n%s\n' "$fo" "$fr" | sed "$1"
		cat <<'M'
#define CK(c, m) do { if (!(c)) { printf("%s (line %d)\n", m, __LINE__); bad++; } } while (0)
int main(void)
{
	static struct chan ch[4]; struct file a = { &ch[0] }, b = { &ch[0] }, c1 = { &ch[1] }, x = { &ch[3] }, x2 = { &ch[3] }, nul = { 0 };
	int bad = 0, r, i;
	for (i = 0; i < 4; i++) { ch[i].index = i; ch[i].state = 2; }
	r = t23_vfc_open(0, &nul); CK(r == -EINVAL && bad_calls == 1, "bad channel is not passed to the vendor open");
	r = t23_vfc_release(0, &nul); CK(r == -EINVAL && bad_calls == 2, "bad channel is not passed to the vendor release");
	ch[0].state = 1; r = t23_vfc_open(0, &a); CK(r == -1, "slake channel: open is not the vendor -1");
	ch[0].state = 2; r = t23_vfc_open(0, &b); CK(r == 0 && ch[0].state == 3, "a failed open leaves the channel busy");
	t23_vfc_release(0, &b);
	r = t23_vfc_open(0, &a); CK(r == 0 && ch[0].state == 3 && ch[0].opens == 3, "first open fails");
	/* open, no stream: the second open is busy and never reaches the vendor open */
	ch[0].nbufs = 2; r = t23_vfc_open(0, &b);
	CK(r == -EBUSY && ch[0].opens == 3 && ch[0].nbufs == 2 && !ch[0].frees, "second open of an open channel is not -EBUSY / reaches the vendor open");
	/* streaming: the vendor open would free both buffer records */
	ch[0].state = 4; ch[0].streaming = 1; r = t23_vfc_open(0, &b);
	CK(r == -EBUSY, "second open of a streaming channel is not -EBUSY");
	CK(ch[0].opens == 3 && ch[0].nbufs == 2 && !ch[0].frees && ch[0].state == 4 && ch[0].streaming, "second open frees the buffers of the live stream");
	r = t23_vfc_open(0, &c1); CK(r == 0 && ch[1].state == 3, "another channel is busy too");
	r = t23_vfc_release(0, &a);
	CK(r == 0 && ch[0].closes == 2 && !ch[0].streaming && ch[0].frees == 2 && ch[0].state == 2, "owner close does not run the vendor release");
	r = t23_vfc_open(0, &c1); CK(r == -EBUSY, "close of channel 0 frees channel 1");
	r = t23_vfc_open(0, &b); CK(r == 0, "re-open after the owner's close fails");
	/* open + close without a stream (vendor leaves state 3): the next open works */
	r = t23_vfc_release(0, &b); CK(r == 0 && ch[0].state == 3, "vendor release changed");
	r = t23_vfc_open(0, &a); CK(r == 0, "open + close without a stream leaves the channel busy");
	t23_vfc_release(0, &a);
	/* fast start: the first user open adopts the kernel-primed stream, a second one is busy */
	ch[0].state = 4; ch[0].streaming = 1; ch[0].nbufs = 2; ch[0].frees = 0; adopt = 1; r = t23_vfc_open(0, &a); adopt = 0;
	CK(r == 0 && ch[0].state == 4 && ch[0].streaming && !ch[0].frees, "primed channel: first user open does not adopt the stream");
	r = t23_vfc_open(0, &b); CK(r == -EBUSY && !ch[0].frees && ch[0].state == 4, "primed channel: second user open is not -EBUSY");
	/* channel index outside the owner table: vendor behaviour, no table access */
	r = t23_vfc_open(0, &x); CK(r == 0 && t23_vfc_open(0, &x2) == 0 && t23_vfc_release(0, &x) == 0, "index 3 is not passed through");
	CK(!own.canary, "owner table written past its end");
	CK(locks == unlocks && !t23_vfc_own_lock.held, "owner lock not balanced");
	return bad;
}
M
	} > $t/a.c
	$CC -w -o $t/a $t/a.c 2>$t/cc.err && $t/a
}
run 's/^$//' >$t/out 2>&1 || { cat $t/out $t/cc.err | head; echo "t23_fcopen_1927_host: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	n=0
	for m in 's/if (t23_vfc_owner\[idx\]) {/if (0) {/' 's/return -EBUSY;/return 0;/' \
		's/^	t23_vfc_owner\[idx\] = file;//' 's/^	if (ret) {/	if (0) {/' 's/^	if (ret) {/	if (!ret) {/' \
		's/^		t23_vfc_owner\[FC32(chan, 0x2c0)\] = NULL;//' \
		's/if (t23_vfc_owner\[FC32(chan, 0x2c0)\] == file)/if (t23_vfc_owner[FC32(chan, 0x2c0)] != file)/' \
		's/int32_t ret = frame_channel_release(inode, file);/int32_t ret = 0;/' \
		's/^	ret = frame_channel_open(inode, file);/	ret = 0;/' \
		's/if (FC_BAD(chan) || FC32(chan, 0x2c0) >= 3)/if (FC_BAD(chan))/' \
		's/if (FC_BAD(chan) || FC32(chan, 0x2c0) >= 3)/if (FC32(chan, 0x2c0) >= 3)/' \
		's/^	idx = FC32(chan, 0x2c0);/	idx = 0;/'; do
		run "$m" >/dev/null 2>&1 && { echo "t23_fcopen_1927_host: mutant survived: $m"; exit 1; }
		grep -q . $t/cc.err && { echo "t23_fcopen_1927_host: mutant does not build: $m"; exit 1; }
		n=$((n + 1))
	done
	# the fops slots back on the vendor functions must be refused
	sed 's/(const void \*)&t23_vfc_open;/(const void *)\&frame_channel_open;/' "$f" > $t/m.c; slots $t/m.c && { echo "t23_fcopen_1927_host: slot mutant survived (open)"; exit 1; }
	sed 's/(const void \*)&t23_vfc_release;/(const void *)\&frame_channel_release;/' "$f" > $t/m.c; slots $t/m.c && { echo "t23_fcopen_1927_host: slot mutant survived (release)"; exit 1; }
	n=$((n + 2))
	echo "t23_fcopen_1927_host: PASS ($n/$n mutants fail)"; exit 0
fi
echo "t23_fcopen_1927_host: PASS"
