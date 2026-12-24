#!/bin/sh
# t32_fcopen_1927_host.sh [--mutate]   (Lu-Fi/openimp #1927)
# T32 / T33 /dev/framechanN has one opener: the close of a second fd stopped the owner's stream and dropped its
# buffers (the vendor open, tx-isp-t32.ko 0x22398, even frees the buffer records of the live stream).  Host model
# around the real t32_fs_open / t32_fs_release text; the old forms are mutants that must fail.
mut=0; [ "$1" = "--mutate" ] && mut=1
f=$(dirname "$0")/../driver/t32/tx_isp_t32_fs.c
CC=${HOSTCC:-cc}
command -v "$CC" >/dev/null 2>&1 || { echo "t32_fcopen_1927_host: SKIP (no cc)"; exit 0; }
t=$(mktemp -d); trap 'rm -rf "$t"' EXIT
fo=$(awk '/^static int t32_fs_open\(struct inode \*inode, struct file \*file\)$/{p=1} p{print} p&&/^}/{exit}' "$f")
fr=$(awk '/^static int t32_fs_release\(struct inode \*inode, struct file \*file\)$/{p=1} p{print} p&&/^}/{exit}' "$f")
[ -n "$fo" ] && [ -n "$fr" ] || { echo "t32_fcopen_1927_host: FAIL (function not found)"; exit 1; }
run() { # $1 = sed expression (mutation)
	{
		cat <<'M'
#include <stdio.h>
#include <stdlib.h>
#include <stddef.h>
#define EBUSY 16
#define container_of(p, t, m) ((t *)((char *)(p) - offsetof(t, m)))
struct inode;
struct mutex { int held; };
typedef int spinlock_t;
struct miscdevice { int minor; };
struct t32_fchan { int ch; spinlock_t lock; struct mutex op; int nbufs; int streaming; int opened; int direct; struct miscdevice misc; };
struct file { void *private_data; };
static int locks, unlocks, offs, unlocked_write;
static struct t32_fchan *the;
static int seen_opened;
static void mutex_lock(struct mutex *m) { if (m->held) { puts("double lock"); exit(9); } m->held = 1; locks++; seen_opened = the->opened; }
static void mutex_unlock(struct mutex *m) { if (!m->held) { puts("unlock without lock"); exit(9); } m->held = 0; unlocks++; seen_opened = the->opened; }
#define spin_lock_irqsave(l, fl) do { (void)(l); fl = 0; } while (0)
#define spin_unlock_irqrestore(l, fl) do { (void)(l); (void)(fl); } while (0)
static void t32_fs_streamoff_locked(struct t32_fchan *f) { if (!f->op.held) { puts("stream-off without op"); exit(9); } offs++; f->streaming = 0; }
M
		printf '%s\n%s\n' "$fo" "$fr" | sed "$1"
		cat <<'M'
#define CK(c, m) do { if (!(c)) { printf("%s (line %d)\n", m, __LINE__); bad++; } } while (0)
int main(void)
{
	static struct t32_fchan ch[2]; struct file a = { &ch[0].misc }, b = { &ch[0].misc }, c = { &ch[1].misc };
	int bad = 0, r;
	the = &ch[0];
	r = t32_fs_open(0, &a); CK(r == 0 && ch[0].opened == 1 && seen_opened == 1, "first open fails / claim outside op");
	ch[0].nbufs = 3; ch[0].streaming = 1; ch[0].direct = 1;
	r = t32_fs_open(0, &b);
	CK(r == -EBUSY, "second open of a streaming channel is not -EBUSY");
	CK(ch[0].nbufs == 3 && ch[0].streaming == 1 && ch[0].direct == 1 && ch[0].opened == 1 && !offs, "second open changes the live stream");
	the = &ch[1]; r = t32_fs_open(0, &c); CK(r == 0 && ch[1].opened == 1, "another channel is busy too"); the = &ch[0];
	r = t32_fs_release(0, &a);
	CK(r == 0 && offs == 1 && !ch[0].streaming && !ch[0].nbufs && !ch[0].direct, "owner close does not stop the stream");
	CK(!ch[0].opened && seen_opened == 0, "owner close leaves the channel busy / clears it outside op");
	CK(ch[1].opened == 1, "close of channel 0 frees channel 1");
	r = t32_fs_open(0, &b); CK(r == 0 && ch[0].opened == 1, "re-open after close fails");
	t32_fs_release(0, &b); r = t32_fs_open(0, &a); CK(r == 0, "open + close without a stream leaves the channel busy");
	CK(locks == unlocks && !ch[0].op.held && !ch[1].op.held, "op not balanced");
	return bad;
}
M
	} > $t/a.c
	$CC -w -o $t/a $t/a.c 2>$t/cc.err && $t/a
}
run 's/^$//' >$t/out 2>&1 || { cat $t/out $t/cc.err | head; echo "t32_fcopen_1927_host: FAIL"; exit 1; }
if [ $mut = 1 ]; then
	n=0
	for m in 's/if (f->opened)/if (0)/' 's/ret = -EBUSY;/ret = 0;/' 's/f->opened = 1;/f->opened = 0;/' \
		's/^	f->opened = 0;//' 's/^	f->opened = 0;/	f->opened = 1;/' 's/return ret;/return 0;/' \
		's/if (f->opened)/if (!f->opened)/' 's/t32_fs_streamoff_locked(f);//' 's/f->nbufs = 0;//'; do
		run "$m" >/dev/null 2>&1 && { echo "t32_fcopen_1927_host: mutant survived: $m"; exit 1; }
		grep -q . $t/cc.err && { echo "t32_fcopen_1927_host: mutant does not build: $m"; exit 1; }
		n=$((n + 1))
	done
	echo "t32_fcopen_1927_host: PASS ($n/$n mutants fail)"; exit 0
fi
echo "t32_fcopen_1927_host: PASS"
